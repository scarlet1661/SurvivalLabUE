"""Pair isolated editor metrics with actual packaged captures and track the TXT01 source census."""
import argparse
import csv
from collections import Counter, defaultdict
import hashlib
from pathlib import Path
import re
import runpy

from PIL import Image, ImageChops, ImageStat

index = runpy.run_path(str(Path(__file__).with_name("index.py")))
ROOT = index["ROOT"]
LOG = ROOT / "Saved/Logs"
PROOF = ROOT / "Saved/RidgeProof"
export = index["export"]
norm = index["norm"]


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.reader(stream))[1:]


def read_session(path):
    data = path.read_text("utf-8-sig", errors="replace")
    if not re.search(r"RIDGE_END checks=\d+ failed=0\b", data) or "RIDGE_CHECK FAIL" in data:
        raise ValueError(f"未通过 {path.name}")
    return data


def sessions(tags, exclude=()):
    out = {}
    for tag in tags:
        if not re.fullmatch(r"[a-zA-Z0-9]+", tag):
            raise ValueError(tag)
        for log in sorted(LOG.glob("*Copy_Text*" + tag + ".log")):
            if log.stem in exclude:
                print("旧样本排除", log.stem)
                continue
            name = log.stem.removesuffix(tag)
            if name in out:
                raise ValueError(f"同一场景重复 {name}")
            out[name] = log
    return out


def frame_rows(data):
    result = defaultdict(list)
    for line in data.splitlines():
        if "COPY_BOX " not in line:
            continue
        stem, layer, page, x, y, w, h, fit, size, label = line.split("COPY_BOX ", 1)[1].split(" ", 9)
        result[stem].append((index["order"][layer][int(page)], *map(float, (x, y, w, h, fit, size)), label.strip()))
    return result


def compare(a, b):
    # Same shot and dimensions are mandatory. A visual delta is a review cue,
    # never used to claim OCR, identical animation timing or human acceptance.
    with Image.open(a) as editor, Image.open(b) as package:
        if editor.size != package.size:
            raise ValueError(f"屏幕不符 {a} {b}")
        def thumb(img):
            return img.convert("L").resize((160, 90), Image.Resampling.BOX)
        delta = ImageStat.Stat(ImageChops.difference(thumb(editor), thumb(package))).mean[0]
        return *editor.size, round(delta, 2), hashlib.sha256(b.read_bytes()).hexdigest()


def collect(group, package, match_images=True):
    frames, drawings = {}, []
    for scene, log in group.items():
        raw = read_session(log)
        game = log.stem.replace("_Text", "_Pack")
        read_session(LOG / (game + ".log"))
        if "COPY_DRAW " in raw:
            drawings.append(log)
        by_shot = frame_rows(raw)
        shots = {p.stem: p for p in (package / game).glob("*.png")}
        if not shots or by_shot.keys() - shots.keys():
            raise ValueError(f"缺打包画面 {log.stem} {by_shot.keys() - shots.keys()}")
        for stem, path in sorted(shots.items()):
            data = by_shot.get(stem, [])
            if match_images:
                w, h, delta, digest = compare(PROOF / log.stem / path.name, path)
            else:
                with Image.open(path) as snap:
                    w, h = snap.size
                delta, digest = "", ""
            frames[scene, stem] = (game, data, w, h, delta, digest)
    return frames, drawings


def metric(lines):
    labels = [x[-1] for x in lines]
    chars = sum(len(re.sub(r"\s", "", x)) for x in labels)
    repeat = {s: n for s, n in Counter(map(norm, labels)).items() if n > 1 and len(s) >= 7 and index["HAN"].search(s)}
    return chars, repeat


def exception(label):
    if re.search(r"本局拾取|选择行动区|下场正式行动结束后到账", label):
        return "复查同屏提示"
    if re.search(r"可撤离|登乘|登车", label):
        return "核对班次和分开的地图行"
    if re.search(r"持有|需要|完成|委托|可领|可用", label):
        return "分卡条件或进度，各属一项"
    if re.search(r"耐久|保护|弹匣|弹|背包|装甲|面罩", label):
        return "逐件数值，勿把同型物品合并"
    if re.search(r"\d+号|\d+ 号", label):
        return "核对不同记录或回执的地点与编号"
    if label == "先结束暂存行动":
        return "基地与联机各自禁用，保留两处原因待首玩复核"
    if re.search(r"^还缺|^拆得|船上加工或拆解装备", label):
        return "核对各配方、材料卡与当前详情的缺口、产出和来源"
    return "上下文复核"

def check_frames(out, old, frames):
    summary, repeats, alerts, items = [], [], [], []
    samples, pages = defaultdict(list), defaultdict(set)
    for key, (name, entries, w, h, delta, digest) in frames.items():
        scene, stem = key
        link = f"{name}/{stem}"
        after, many = metric(entries)
        prior = old.get(key)
        before, prev = metric(prior[1]) if prior and prior[1] else ("", {})
        if prior and prior[2:4] != (w, h):
            raise ValueError("同名样本尺寸变化 " + link)
        scope = set()
        for page, x, y, dx, dy, fit, em, label in entries:
            if stem == "care-14-course" and label == "基地训练场":
                page = "Clinic.Closed"
            scope.add(page)
            pages[page].add(link)
            samples[norm(label)].append((page, link))
            details = [link, page, x, y, dx, dy, fit, em, label]
            items.append(details)
            reason = []
            if min(x, y) < -1 or x+dx > w+1 or y+dy > h+1:
                reason.append("越屏")
            if fit < .90:
                reason.append("缩排")
            if r"\n" in label or r"\r" in label:
                reason.append("显式换行")
            if "..." in label or "…" in label:
                reason.append("省略符")
            if reason:
                alerts.append(["、".join(reason), *details])
        for label, n in many.items():
            repeats.append([link, label, n, exception(label)])
        sample = "同场景编辑器量测，打包原图另核。动态值、光照可变化" if entries else "无界面字框，需看原图"
        summary.append([link, ",".join(sorted(scope)), w, h, before, after if entries else "",
                        len(entries), len(prev), len(many), delta, sample, digest])
    export(out / "同屏.csv", ["配对打包截图", "底页", "宽", "高", "原字符", "现字符", "绘制行",
                            "原长句重复种数", "现长句重复种数", "灰度缩图均差", "范围", "打包帧SHA256"], summary)
    head = ["配对打包截图", "底页", "左", "上", "宽", "高", "缩放", "字号px", "编辑器绘制文案"]
    export(out / "逐行.csv", head, items)
    export(out / "边界.csv", ["原因", *head], alerts)
    export(out / "重复.csv", ["配对打包截图", "编辑器完整行", "出现次数", "复核方向"], repeats)
    export(out / "分区.csv", ["入口", "名称", "底页样本", "首个样本", "限制"],
           [(k, title, len(pages[k]), min(pages[k], default=""),
             "共用叠层按出处表与截图逐一对读" if k.startswith("Extra.") else
             "未触发此底页" if not pages[k] else "不含未触发分支")
            for k, (title, *_) in index["pages"].items()])
    print("打包配对", len(summary), "同场景量测", sum(bool(x[6]) for x in summary),
          "文字行", len(items), "重复组", len(repeats), "待看", len(alerts))
    return samples



def check_essentials(out, frames):
    # Independent expectations for the standard offline fixtures. A matching word
    # in the wrong scene cannot satisfy a required hint on another screen.
    required = {
        ("Copy_TextMini", "ui-21-ready"): ["弹量/发", "U扩建", "1,600CR", "I保险仓", "2,500CR"],
        ("Copy_TextMini", "ui-13-visor"): ["弹量/发", "30"],
        ("Copy_TextMini", "ui-10-chart"): ["西门", "东门", "把本局拾取的物资装进背包", "选择一行可直接标记"],
        ("Copy_TextMini", "ui-20-empty-fit"): ["空位", "一键配装"],
        ("Copy_TextMini", "ui-23-weigh"): ["购买1,290CR"],
        ("Copy_TextMini", "bindings-chart"): ["行动地图", "选择一行可直接标记"],
        ("Copy_TextFault", "ui-24-missing-map"): ["回基地重试，仍无法进入请检查游戏文件", "返回行动基地"],
        ("Stores_Copy_TextCash", "receipt-sell"): ["立即到账·无法撤销", "下场正式行动结束后到账", "可用3格"],
        ("Cabin_Copy_TextOrigin", "register-full"): ["SHORE7QQQQQQ", "最多12位", "12/12"],
        ("Cabin_Copy_TextDoor", "itinerary"): ["行程图", "仅选择起点，回到整备后出击", "选为起点"],
        ("Cabin_Copy_TextConfirm", "escape-confirm"): ["取消", "确认退出", "已结算的物资和委托进度会保留"],
        ("Cabin_Copy_TextCabin", "deck-pause"): ["已完成的检查将保留", "先回舱", "留在甲板"],
        ("Fabrication_Copy_TextForge", "part-guard"): ["「巡行背包」仍需这批材料", "取消", "仍然回收"],
        ("Copy_TextCare", "care-course-items"): ["课程背包", "返回训练背包", "仅扣课程道具"],
        ("Copy_TextCare", "care-14-course"): ["基地训练场", "F6"],
    }
    rows, failures = [], []
    for key, labels in required.items():
        game, lines, width, height, *_ = frames[key]
        for word in labels:
            found = [x for x in lines if norm(x[-1]) == word]
            valid = any(x[1] >= -1 and x[2] >= -1 and x[1]+x[3] <= width+1 and
                        x[2]+x[4] <= height+1 and x[5] >= .84 for x in found)
            if word in {"下场正式行动结束后到账", "把本局拾取的物资装进背包"}:
                valid &= len(found) == 1
            rows.append([game, key[1], word, len(found), min((x[5] for x in found), default=""), "通过" if valid else "复查"])
            if not valid:
                failures.append((key, word))
    export(out / "关键信息.csv", ["场景", "画面", "应有提示", "出现", "最小缩放", "结果"], rows)
    if failures:
        raise ValueError(f"关键提示需要核对 {failures}")
    print("关键信息", len(rows), "对应画面", len(required))


def decision(r):
    kind, site, scope, label, context = r[2], r[3], r[4], r[6], r[8]
    if "FogItemIndex" in site and label == "点击查看详情":
        return "留入口", "兼容物图卡无独立详情键，此句说明卡面可点"
    if kind in {"场景", "表格"}:
        return "保留标识", "按现场用途及图鉴名核对，三维网格字另验" if kind == "场景" else "复用物品或部位名，避免跨表歧义"
    if re.search(r"GetSocket|SocketName|BoneName|GetBone|FName\(|LoadObject|FindObject|UE_LOG|ensure\(|GET_MEMBER|\.SetCollisionProfileName", context):
        return "不作界面改写", "绑定名、资源引用或诊断语境"
    if re.search(r"Digest|Hash|Fingerprint|Signature|SeedText|SaveSlot", scope) or label.startswith(("|duty/", "|transfer/")):
        return "保留格式", "存档或内部匹配字段"
    if "FogBulletin" in site and "news frame" in label:
        return "不作界面改写", "音画时序测试结果"
    # Context takes priority over the length heuristic from the first census.
    if re.search(r"\b(?:Check|Test|Require|Assert|Proof|Verify)\s*\(", context) and not index["HAN"].search(label):
        return "不作界面改写", "回放断言中的描述或测试参数"
    if re.fullmatch(r"Chest|Pelvis|Head|(?:Foot|Hand|Forearm|Thigh|Shin|Toe)_[LR]", label):
        return "保留绑定", "骨骼、挂点或导出名，不能按英文文案改写"
    if not index["HAN"].search(label) and ".py:" in site and re.fullmatch(r"[A-Z_]{3,}", label):
        return "保留键名", "美术工具的英文常量"
    if "FogRegister" in site and "QWERTY" in label:
        return "保留键名", "录入用键盘行布局"
    if re.search("Fog(?:Party|Visit)", site) and index["HAN"].search(label):
        return "分清组队与来访", "保留邀请类型、目标和可操作边界"
    if re.search(r"插板|背心|弹匣|标准弹|委托制弹|\d\.\d+×\d+", label):
        return "留在装备说明", "匹配部位、口径和装配限制影响实际操作"
    if re.search(r"清空|重置|保护存档|旧档|备份|丢失|永久|除名|归零", label):
        return "保留后果", "恢复和不可逆后果必须提前说明"
    if re.search(r"撤离|出击|核验|中转箱|转运|空运|抵达|已到|到达|信任|进入|转场", label):
        return "保留路径", "路线、收益或进度取决于条件和先后顺序"
    if re.search(r"按顺序|面向|选择|左右|单击|拖到|背包|上楼|下到|点击|切换", label):
        return "保留定位", "需要动词、对象和位置才能操作"
    if re.search(r"FogDuty|FogShore|FogOrigin|FogBrief", site) and index["HAN"].search(label):
        return "保留事件原文", "角色对白、笔记与确认结果，不在常驻画面删改"
    if re.search(r"Clinic|RidgeHUD", site) and index["HAN"].search(label):
        return "保留教学步骤", "练习动作、部位、计时或反馈依据"
    if "FogStreetMap" in site:
        return "保留方向", "具名地标和方向用于导航"
    if "FogWorkDesk" in site:
        return "保留用途", "材料去向与补给来源"
    if kind == "待核":
        return "保留原值", "英文或标识符，单凭源码无法判断其显示范围"
    if not re.search(r"[0-9A-Za-z一-龥]", label):
        return "随同整行", "仅有单位、连接符或视觉分隔"
    if re.search(r"丢失|确认|放弃|不可|覆盖|损失|失败|死亡|已封存|扣款|无法撤销|失联", label):
        return "保留后果", "确认、费用和风险必须在操作前可知"
    if re.search(r"不足|缺少|未开放|已满|尚未|不能|无法|需要|未装|请先|还需|未到|已锁", label):
        return "保留条件", "解释当前限制或下一步"
    if re.search(r"按键|恢复此项|Esc|Tab|Ctrl|点击|按住|键位|拖动|拖放|松开|双击|右键", label):
        return "保留操作", "存在不易从按钮推断的按键、手势或冲突行为"
    if index["FORMAT"].search(label) or re.search(r"\d|秒|分钟|发|kg|CR|米", label):
        return "保留数量", "可变对象、单位或编号，组合与窄屏单查"
    if "Watch" in site or "Night" in site or "Story" in site or "Bulletin" in site:
        return "保留原文", "叙事或播报仅在相应事件内显示"
    return "保留语义", "以原位对象、交互或状态为准，长句与近义句另对照" if r[9] != "保留" else "对象、动作或状态标签"

def census(out, baseline, current, samples):
    # Pair occurrences, not just strings. A label may legitimately exist on
    # several buttons. Never treat a text match as evidence for a call site.
    def source(row):
        return re.sub(r":\d+:\d+$", "", row[3])
    by_scope, by_file, by_site = defaultdict(list), defaultdict(list), defaultdict(list)
    for i, row in enumerate(current):
        key = (source(row), row[6])
        by_scope[key + (row[4],)].append(i)
        by_file[key].append(i)
        by_site[(source(row), row[4])].append(i)
    pairs, taken = {}, set()
    for strict in (True, False):
        for n, row in enumerate(baseline):
            if n in pairs:
                continue
            key = (source(row), row[6])
            choices = by_scope[key + (row[4],)] if strict else by_file[key]
            hit = next((i for i in choices if i not in taken), None)
            if hit is not None:
                pairs[n] = hit
                taken.add(hit)
    result, pending, changes = [], [], []
    def store(old, new):
        row = new or old
        action, reason = decision(row)
        if not new:
            action = "原位置已改写或移除"
            reason = "同一文件未再出现该项，按当前入口核对，不推断功能被删"
        entry, actual = row[6], ""
        evidence = "未触发或片段未复原"
        if new:
            for label in dict.fromkeys([row[6], row[7]]):
                found = samples.get(norm(label), [])
                if found:
                    keys = row[0].split(" / ")
                    page, shot = next((v for v in found if v[0] in keys), found[0])
                    actual = shot
                    evidence = ("同页" if page in keys else "异页或叠层") + ("同文" if label == entry else "格式样例")
                    break
        else:
            evidence = "旧文定位"
            alternates = by_site[source(row), row[4]]
            if alternates:
                actual = "现区域 " + current[alternates[0]][3]
        result.append([old[3] if old else "", new[3] if new else "", row[1], row[4], entry,
                       (old or row)[9], action, reason, evidence, actual, row[5]])
        if new and (not actual or not evidence.startswith("同页")):
            pending.append(result[-1])
        if not new or not old or (old or row)[9] != "保留":
            changes.append(result[-1])
    for n, item in enumerate(baseline):
        store(item, current[pairs[n]] if n in pairs else None)
    for n, item in enumerate(current):
        if n not in taken:
            store(None, item)
    header = ["旧出处", "当前出处", "入口", "区域", "文本", "初筛", "处置", "依据", "证据类型", "对照", "条件"]
    for path, records in [("全量", result), ("变动与初筛", changes), ("未证实调用点", pending)]:
        export(out / (path + ".csv"), header, records)
    print("原项", len(baseline), "同文", len(pairs), "当前", len(current),
          "新列", len(current)-len(taken), "待核调用点", len(pending))
    if sum(bool(r[0]) for r in result) != len(baseline) or sum(bool(r[1]) for r in result) != len(current):
        raise ValueError("清单数量不平")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, default=index["SAVED"])
    parser.add_argument("--essentials", action="store_true", help="复测标准样本的关键文案与尺寸")
    parser.add_argument("--out", type=Path, default=index["SAVED"] / "Review35")
    parser.add_argument("--before", nargs="+", required=True, help="通过的旧日志后缀")
    parser.add_argument("--exclude-before", nargs="*", default=[], help="仅排除失败的旧对照，不影响当前验证")
    parser.add_argument("--after", nargs="+", required=True, help="通过的新日志后缀")
    parser.add_argument("--old-package", type=Path, required=True)
    parser.add_argument("--package", type=Path, required=True)
    opt = parser.parse_args()
    if opt.out.resolve() == opt.baseline.resolve():
        parser.error("输出必须与旧清单分开")
    opt.out.mkdir(exist_ok=True, parents=True)
    old, _ = collect(sessions(opt.before, opt.exclude_before), opt.old_package, False)
    frames, log_files = collect(sessions(opt.after), opt.package)
    if not old or not frames or set(old) - set(frames):
        raise ValueError(f"缺审查样本 {set(old)-set(frames)}")
    found = check_frames(opt.out, old, frames)
    if opt.essentials:
        check_essentials(opt.out, frames)
    index["inspect"](opt.baseline / "assets.json", log_files, opt.out / "Current")
    census(opt.out, read(opt.baseline / "内容.csv"), read(opt.out / "Current/内容.csv"), found)
