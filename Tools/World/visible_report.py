"""Cross-check desktop IoStore export, UE registry, six level surveys and isolated proof frames.
Run in the project root. Only read inputs and write reports after all checks passed.
"""
import argparse
import csv
import hashlib
from collections import Counter, defaultdict
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[2]
SAVED = ROOT / "Saved"
WORK = SAVED / "WorldSurvey"
MAPS = ["NorthRidge", "TidalBasin", "TigerMouth", "MainHall", "CoreLab", "Campus"]
FAMILIES = r"""
角色与动作|整备、受伤、奔跑与倒地|0.2–6|修整|检查颈肩、腋下、手腕和靴口连续性，侧身与趴下不露空|Trail06 PatrolBase CrewDeck CrewSmith PracticeDummy SilverH
贴身装备|整备与图鉴、手持和第三人称|0.3–2|修整|分辨不同档次，包带贴肩、面罩避开镜片；保留静放与穿戴两态|EarSet[123] Helmet[123] Rig[123] RoadPack[123] PatrolVest[123] Vault[123] Mask[123] ShorePlate[123] HaulHook HaulWeb BeltHanger38 BeltHolster
长枪与改装|整备、图鉴、训练与战斗|0.15–1|修整|核对外壳与拆装件尺度，消除开孔和枪托接缝；不沿用被否决造型|(?:TideStone|HillShade|LineLink)(?:Window|Far)?(?:Echo|Fog)? Gale[HL](?:Window|Far)? SailTail BayTail RopePalm DeckPalm MistTrim EchoTrim Visor(?:Window|Far|Open) GullGuard WheelGuard FieldLoan
短枪与工具|训练、腰侧与展示架|0.2–2|修整|静态整件与拉套、抓握件同形同色，切刀不穿手|(?:Pier|Bell)Short(?:32(?:_Base|_Slide|_Frame)?)? FieldSlide DockKnife
弹药与弹匣|压弹、换弹、改装台、物资格|0.15–1|修整|插口、握持与口径统一，远近状态下用轮廓区分弹种|(?:Magazine|LongCase|AmmoCarton)(?:Blue|Red)? GaleCase (?:Round|Spent)(?:Frost|Clay|Standard) SectionLong SectionClip HandSupply
弹痕与碎屑|训练靶、室内墙面和户外|0.5–12|修整|按混凝土、金属、木面区分命中，斜角贴面不闪烁|(?:Chip|Hit)(?:Concrete|Metal|Wood)(?:0[123]|Graze)
船舱与陈列|船舱、甲板、储物柜、展品|0.4–12|修整|门和抽屉可见开合，操作物与背景分层，避免柜角重复|Cabin(?:Door)?06 LivedIn06 Exhibit(?:Head|Prism|Tray)06 PullTab06 ArmsLockers06 ArmsSign06 CrewTools06
海岸与天空|甲板、舷窗、六区远景|15–350|保留|保持地平线、舰艇和远岸辨识度，修重复岸罐及烟柱穿帮|Cabin(?:Coast|Escort|Fire|Sea|Smoke|Tank)06 AlpineSky
训练设施|训练场靶位、整备台与后勤台|0.4–25|修整|拉手和可用物件分明，区分可开柜与台面背景|Apron FogDesk Depot Quay(?:Frame|LeafL|LeafR|TurnL|TurnR) ScanFrame Sighting(?:Deck|Plate)06
北岭街市|北岭转运站、东街与其他城市街口|2–90|试换|以钟楼定向，分开店铺入口和封闭橱窗，街边补层次|EastStreet ExchangeHalls NorthFreight NorthRail NorthTransit TransferGround StreetClock StreetRow
湾区工业|沉泵湾、泵房、码头|1–85|试换|管线有进出，工作面与装卸面可辨，主要泵体保留|Basin(?:Cargo|Control|Pumps|Quay|Sheet|Works)
后四区建筑|虎口、主楼、实验室、校园|0.5–65|试换|从空间用途配置门、扶手、灯、教室与检验设备，入口与背景分开|TigerMouth MainHall CoreLab Campus
植被与林缘|北岭和其余区外围|3–100|试换|变换树龄、树组与林下层次，保留出口视线和外圈碰撞|EastForest Forest
生活道具|候车厅、维修点、装备架|0.5–8|试换|分摊重复台架，增加真实使用痕迹和可搜层次，避开通路|RepairBench GearRack RepairShed WaitingBench
营地与地块|地契、营地内外、扩建|0.5–18|修整|帐门收起后能通过，地布贴地，工具和箱子在臂长内|Camp(?:Ground|Fly|Flap|Canvas) Reaches ReachPump
货场与搜寻|北岭、湾区、校园地面与货柜|0.4–15|修整|保留货柜开口、双门和净宽，按区域改箱型，散物看见即可取|Freight(?:Left|Right|Shell|Bundle) CacheMarks NorthCase NorthLid StopCase StockCarrier
接送与交通|行动区、接送点、换乘站|1–80|修整|接应载具到站有方向，门后有去处，吊装避开建筑|Hauler Winch Impeller Spreader LineClasp LineCradle Checkpoint Hold Pass ReturnCar RailLeaf NorthShuttle PostPack Stations
值班设备|船舱值班角、北调度与泵房|0.3–5|保留|保留手指、拨盘、翻页和灯光联系，补按钮与背景明度差|Watch(?:Cabin|Counter|Recorder|Set|Tuner|Float|Slip|Deck06|Range06|[EN][123]) NorthRecorder Service(?:Deck06|Fill|Shell|Needle06|Valve06|Witness06)
药品与补给|治疗、饮用、图鉴和战利品|0.15–1.5|修整|瓶盖与液位变化跟手，避免相似包装误认|AidRoll Ampoule FoldKit Gauze SplintRoll (?:Lozenge|NavyFlask|Spirits|VialSet)(?:Open|Part)? SeaRation WashFlask WaterBag
任务物资与工料|散物、交接、展台与图鉴|0.2–4|修整|重点物品有特征轮廓、落在真实支撑面，图鉴留比例参照|Coupler DawnQuartz DryCell FieldLiner PaperPack Porcelain PostSeal PrismCell WakeCast WaveProbe WaxedFlax WearBasin WearNorth WebPouch WhiteCast WindMeter Watch(?:Buckles|Fabric|Illum|Loom|Memo|Optics|Rack|Regulator|Seal|Ticket|Turn)
"""
ORIGINS = """
G02-LineLink|灰桥|BridgePlate|桥接原壳与可更换附件，三种涂装和瞄具组合|改装台选灰桥侧转，训练场贴腮|Tools/Finish/import_bridge.py|握持与托口在侧视要扎实，收回新口径装配时复验
H17-Clay|陶红弹|-|有拟合样件，当前 RoundClay 仍为 Rubber|压弹可见旧模型|Tools/Finish/candidates.py|不能把旧弹的同名文件当作换装
H17-Frost|霜蓝弹|-|有拟合样件，当前 RoundFrost 仍为 Rubber|压弹可见旧模型|Tools/Finish/candidates.py|同上
O03-Clock|街钟|StreetClock|校正塔基和檐缘，静态路标|北岭东街、虎口过街|Tools/transfer.py|保持远距导向，底座别挡通路
O03-Row|店铺|StreetRow|校正地脚与雨棚，临街合批|东街市场、校园外立面|Tools/transfer.py|并非所有门能开，先区分营业和封闭门
O08-Yard|开放货柜|FreightYard|箱身、左右门拆件，常开无开门操作|北岭或湾区走进货柜、校园|Tools/Freight/fit.py|保留双门净空，避免端面透视误判
O11-Silica|隔热材料|HarbourSilica|校平捆扎材料底面，整捆移动|拿到后在船舱展架陈列|FogCabinExhibits.cpp|支撑面与陈列尺度
O11-Tug|接送机|HarbourTug|机身与独立叶轮、吊具协同|空投接近时抬头|FogScene.cpp|旋转时不能穿插
O12-Escort|护航舰|CoastEscort|船体与灯区分开|甲板向外、舷窗远望|FogCoast.cpp|保远景轮廓，非玩家载具
O12-Tank|岸罐|CoastTank|远岸合批，破罐另做|甲板向岸、营地外围|FogCoast.cpp|相邻多罐避免尺寸与污迹重复
P08-Board|记录板|WatchBoard|板体合批，活动条带独立|东泵房写入、柜台|Tools/watch_mesh.py|提示和活动件位置对应
P08-Clip|夹子|WatchClip|校正厚度并入支架，无开夹动作|船舱值班角与泵房近看|Tools/watch_mesh.py|小件不当整台设备计数
P08-Flip|翻牌|WatchFlip|翻面组随录音机，留活动轴|北调度操作|Tools/watch_mesh.py|复位时无反穿
P08-Pump|泵|WatchPump|泵体静止、管线独立|沉泵湾泵站、营地泵|FogReach.cpp|壳体不等于运转部件
P08-Radio|收音机|WatchRadio|底座校平并留刻度灯|船舱值班角|Tools/watch_mesh.py|刻度亮度与状态相符
P08-Recorder|录音机|WatchRecorder|旋钮独立，按键可编辑不等于有玩法|北岭调度台|Tools/watch_mesh.py|手指与调谐轴同步
Patrol-Pack-01|巡行包|Trail_TrailPack06|包体、肩带、提手精修，静放与穿戴两态|装备二级巡行背包，转至侧后|Tools/Finish/pack.py|只有 RoadPack2，负重弯腰时复核
Q12-WallTent|帐篷|CampWallTent|帐面、地布、外篷与卷帘分开|取得地契扎营后，入口与室内|FogCampSite.cpp|空地界面没有免费帐篷，主箱与扩建箱过于相似
T0008-Helmet02|高切头盔|Trail_HighCut|帽壳与内衬校形，骨骼和陈列态|整备戴二级头盔并检查侧面|Tools/Trail/field_crown.py|仅 Helmet2，未替换全系列
T0008-Pouch|挂袋|Trail_RailPouch|袋体并入三档胸挂，静态与骨骼配对|图鉴选胸挂，装备后侧转|Tools/Trail/field_pocket.py|只改挂袋，整套胸挂不算新模型
T0008-Quay|后勤柜|QuayDesk|框与双门用柜材，手柄为独立辅件|基础训练台靠近，观察开合|Tools/Finish/quay.py|手柄不应与柜门脱节
"""

SHOTS = """
Cabin|cabin-entry|船舱出生面|看 06 号门、左右储物柜|柜扇颜色近似，门把和可拉件要先于边沿刮痕被看见
Cabin|cabin-deck|甲板外望|栏杆、舷外与岸线|晴天远景发白，固定曝光下分清水线与舰体
Cabin|cabin-depot-equipped|整备正面|角色、枪身、颈肩和两侧界面|暗部融进衣料，对照角色转身和栏位变化
Cabin|cabin-depot-pack|整备背面|背带、挂点与持枪姿态|固定带要连到有承重点的位置，此处不单独判定包的等级
Display|ui-19-index-rig|图鉴胸挂|图鉴的胸挂分类|辨认挂袋和织带，高亮不能遮掉浅色带扣
Display|ui-19-index-ammo|图鉴弹药|图鉴的子弹分类|霜蓝弹与散装弹盒分清，核对实际压弹轮廓
Kit|kit09-pinned-helmet|局内穿戴|戴高切头盔并打开装备栏|缩略图的头盔太暗，需同时辨认壳体与内衬
Quay|tour-04-drawer|训练后勤台|基础训练沿台面开柜|手、把手与柜边叠在一起，测转动净空和互动提示
KitWeather|solar-dawn|北岭|清晨转运站招牌向内|主路同型箱抢视线，远近掩体与可搜容器要能分清
KitWeatherKitBasin|solar-dawn|沉泵湾|清晨朝 17 号站牌|管道与建筑同灰，泵房入口和管线走向需要一眼看明白
TigerA|street-02-entry|虎口|西侧沿主街朝东|同型小箱和通道矩形重复，需要分开生活物、掩体与道路
HallA|hall-03-lobby|主楼|一楼朝地下阶梯|两侧楼层牌重复，下一层的门和扶手边缘需要清楚
LabA|street-02-entry|实验室|西侧朝中心廊|顶管、长椅和中心线清楚，但用途不明，需医疗或检测设施
CampusA|campus-01-approach|校园|接近医疗点外墙|门廊、路障与海报层级不清，前景要给入口留位置
Camp|CampEntry|营地正面|选址并建帐后面对卷起的门帘|支持件与卷布贴合，远处的金属箱孤立在中间
Camp|CampClosed|营地内侧|扩建完成后回看地布与双箱|箱体同型同色且方向类似，主箱、备用箱应能看出差异
TigerA|street-06-receipt|虎口结算|行动成功后比较左右列|空栏占整列，回舰动作和本次收益要比底图清楚
LineWalk|walk-07-result|转运结算|完成带货撤离|佣金、保留物与带出物不能被地图层级掩盖
CallWalk|route-contact|北岭调度|操作调度台，手碰到旋钮时|录音机旋钮清楚，右侧翻牌易被截断
CallWalk|route-written|北岭翻牌|收手时看翻牌和纸条|举枪不要提前盖住已改变的读数
CallEast|route-contact|东泵房记录板|向记录板伸手|夹子、抄录区域与纸条位置符合手的位置
CallEast|route-station|泵站外景|进入值班间前回看泵体|与后方储罐区分，靠近时能分辨设备底座
Cabin|cabin-duty-empty|值班角|近距离检查收音机|机身和功能灯清楚，避免用大块说明遮挡
Cabin|cabin-sea|舷窗|窗内对比舰船和岸线|远近景保持尺度，护航舰与岸罐不可在天际线混成一团
"""

def fixed_views(frames):
    rows = [["场景","测试","帧名","X","Y","Z","俯仰","偏航","滚转","水平视角","观察点","应查缺陷与复验目标"]]
    for line in SHOTS.strip().splitlines():
        job, frame, scene, look, target = line.split("|")
        if (job,frame) not in frames:
            raise ValueError("漏拍 "+job+"/"+frame)
        rows.append([scene,job,frame,*frames[job,frame],look,target])
    return rows

def verify_originals(root):
    out = {}
    for path in sorted(root.glob("*/receipt.json")):
        name = path.parent.name
        data = json.loads(path.read_text(encoding="utf-8-sig"))
        file = path.parent / (name + ".glb")
        expected = data.get("glb_hash") or data["original"][2]
        with file.open("rb") as f:
            digest = hashlib.file_digest(f,"sha256").hexdigest()
        if digest != expected:
            raise ValueError("原模发生变化 " + name)
        out[name] = digest[:12]
    return out

def load_registry():
    reg = json.loads((WORK / "MeshRegistry.json").read_text(encoding="utf8"))
    with (WORK / "Package012.csv").open(encoding="utf-8-sig") as stream:
        rows = [r for r in csv.DictReader(stream,skipinitialspace=True)
                if r["Filename"].startswith("../../../SurvivalLab/Content/Ridge/")]
    names = ["/Game/"+r["Filename"].split("/Content/",1)[1].rsplit(".",1)[0]
             for r in rows if r["ChunkType"] == "ExportBundleData"]
    if not reg or set(names)!=set(reg) or len(names)!=len(reg):
        raise ValueError(("IoStore 与注册表不符", sorted(set(names)^set(reg))[:5]))
    print(Counter(v["kind"] for v in reg.values()),Counter(r["ChunkType"] for r in rows))
    return {k:v for k,v in reg.items() if v["kind"] in ("StaticMesh","SkeletalMesh")}

def survey(prefix):
    if not re.fullmatch("ArtSurvey[A-Za-z0-9]+",prefix):
        raise ValueError(prefix)
    frames, recent = {}, defaultdict(list)
    # Unreal preserves older attempts as *-backup-TIMESTAMP.log. Never mix their frames or counts.
    for job in sorted({s.split("|",1)[0] for s in SHOTS.strip().splitlines()}):
        log = SAVED / "Logs" / (prefix+job+".log")
        lines = log.read_text(encoding="utf8",errors="replace")
        if not re.search(r"RIDGE_END checks=[1-9]\d* failed=0 ",lines):
            raise ValueError("场景回执缺失或失败 " + log.stem)
        for line in lines.splitlines():
            if "ART_CAMERA " in line:
                frame,*values = line.split("ART_CAMERA ",1)[1].split()
                if len(values)!=7: raise ValueError(line)
                frames[job,frame]=values
            if "ART_RECENT " in line:
                frame,key,n,d = line.split("ART_RECENT ",1)[1].split()
                if (job,frame) not in frames: raise ValueError(frame)
                recent[key].append((float(d),job,frame,int(n)))
    if not frames: raise ValueError("无镜头")
    return frames,recent

def level_index():
    maps = defaultdict(set)
    for name in MAPS:
        for actor in json.loads((WORK / (name+".json")).read_text(encoding="utf8")):
            if actor.get("mesh"): maps[actor["mesh"]].add(name)
    return maps

def draw(record):
    if not record: return "本批未捕获"
    # One candidate per model, reproducible without privileging quantity over screen value.
    dist,job,frame,n = min(record, key=lambda e:(e[0]<=0,e[0],e[1],e[2]))
    return f"{job}/{frame} · {n}件 · {dist:g}cm"

def classify(meshes, recent, levels):
    table = [r.split("|",5) for r in FAMILIES.strip().splitlines()]
    rows = [["网格包","类型","本地包围盒 XYZ 厘米","资产族","调整","复验位置","建议观察距离 米",
             "交互和改善目标","关卡静态放置","近帧候选及相机到世界包围盒下界","绑定材质"]]
    for key,v in sorted(meshes.items()):
        name = key.rsplit("/",1)[1]
        hits = [group for group in table if re.fullmatch("|".join(group[-1].split()),name[3:])]
        if len(hits)!=1 or not all(x>0 for x in v["size"]): raise ValueError(key)
        family,spot,radius,choice,goal,_ = hits[0]
        rows.append([key,"骨骼" if v["kind"]=="SkeletalMesh" else "静态",
                     " × ".join(map(str,v["size"])),family,choice,spot,radius,goal,
                     "、".join(sorted(levels[name])) or "无静态记录",
                     draw(recent.get(key)), " ".join(sorted(set(m.rsplit("/",1)[1] for m in v["materials"])))])
    return rows

def origins(meshes,recent,ids):
    # Observations apply only to this named baseline. Never inherit a human verdict on a rerun.
    inspection = dict(row.split("|",1) for row in """G02-LineLink|枪架和手持能取到外壳，九种组合没有逐款复拍
O03-Clock|虎口主街有近帧信号，未独立认出钟面
O03-Row|虎口西侧卷帘和临街立面可辨
O08-Yard|北岭主路有货柜轮廓，双扇内壁需专门走近
O11-Silica|展柜记录到物体，远观难以确认具体捆材
O11-Tug|北岭起步抬头可见接送机，叶轮细节需近看
O12-Escort|舷窗可辨船身
O12-Tank|岸线和远火可辨，单个储罐较难分开
P08-Board|泵房抄录时看板背
P08-Clip|泵房记录板上沿黄铜夹可辨
P08-Flip|北岭操作前后翻牌改变，画面右侧被截
P08-Pump|东泵房外可见机身与底座
P08-Radio|船舱值班角机身正面可辨
P08-Recorder|调度台可见旋钮与手掌接触
Patrol-Pack-01|装备页可看包体和肩带，折返段需侧后复验
Q12-WallTent|营地卷帘、地布和内壁可辨
T0008-Helmet02|装备页二级头盔图案偏暗
T0008-Pouch|图鉴大图能看清前挂袋
T0008-Quay|训练台开门时柜体与门可辨，手柄面积小""".splitlines())
    rows = [["原模","核对 SHA256 前12位","名称","处理","精修或搁置依据","材质关联的包内网格","近帧渲染候选",
             "正常路径或限制","复核入口","待复验重点","0.12.0 对照镜头观察（仅历史）"]]
    groups = [r.split("|") for r in ORIGINS.strip().splitlines()]
    for i in range(1,5):
        groups.append([f"Shanying-Tripo-{i:02}","山影","-","原件保留，未采纳","原有游戏枪不算本件",
                       "Docs/模型制作与验收.md","不以细分或重新出图冒充接入"])
    if {g[0] for g in groups} != set(ids) or len(groups)!=len(ids):
        raise ValueError("原件清单已改变，请逐件复核")
    for code,label,tag,fit,spot,source,criterion in sorted(groups):
        links = [k for k,v in meshes.items() if any(m.endswith("/M_"+tag) for m in v["materials"])]
        if tag!="-" and not links: raise ValueError(tag)
        if not (ROOT / ("Source/SurvivalLab/" if source.endswith(".cpp") else "") / source).is_file():
            raise FileNotFoundError(source)
        sightings = [entry for k in links for entry in recent.get(k,())]
        state = ("搁置" if code.startswith("Shanying") else "样件未替换") if not links else "包内有对应件"
        rows.append([code,ids[code],label,state,fit," ".join(k.rsplit("/",1)[1] for k in sorted(links)) or "无",
                     draw(sightings),spot,source,criterion,inspection.get(code,"不归入游戏画面")])
    return rows

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("group")
    parser.add_argument("--art",type=Path,default=ROOT.parent/"FoglineArt")
    parser.add_argument("--output",type=Path,default=WORK)
    args = parser.parse_args()
    meshes = load_registry()
    frames,recent = survey(args.group)
    assets = classify(meshes,recent,level_index())
    art = origins(meshes,recent,verify_originals(args.art))
    cameras = [["测试","帧名","X","Y","Z","俯仰","偏航","滚转","水平视角"]]
    cameras.extend([[job,f,*v] for (job,f),v in frames.items()])
    views = fixed_views(frames)
    print("机位",len(frames),"近帧网格候选",len(set(meshes)&set(recent)),"原模",Counter(r[3] for r in art[1:]))
    for where,name,rows in [(WORK,"机位",cameras),(args.output,"美术机位",views),
                            (args.output,"可见资产",assets),(args.output,"生成模型去向",art)]:
        with (where/(name+".csv")).open("w",encoding="utf-8-sig",newline="") as out:
            csv.writer(out,lineterminator="\n").writerows(rows)
if __name__=="__main__":
    main()
