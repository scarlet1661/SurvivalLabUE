"""Build the editorial index from tracked game inputs, commandlet inventory and opt-in UE draw logs."""
from pathlib import Path
import argparse
import ast
import bisect
import csv
import fnmatch
import json
import re
import subprocess
from collections import Counter, defaultdict

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "Source/SurvivalLab"
SAVED = ROOT / "Saved/CopyAudit"
HAN = re.compile(r'[\u3400-\u9fff]')
QUOTE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:[^"\\\n]|\\.)*"', re.S)
FORMAT = re.compile(r'%(?:[-0 +#]*\d*(?:\.\d+)?(?:ll|l|h)?[diouxXfsScg]|%)')
FILES = (("Fog", "FogRecord.h"), ("Cabin", "FogCabin.h"), ("Clinic", "ClinicControl.h"))
pages, order = {}, {}
for entry in Path(__file__).with_name("screens.txt").read_text("utf-8-sig").splitlines():
    key, title, route, hints = entry.strip().split("|")
    assert key not in pages
    pages[key] = (title, route, hints.split())
for family, header in FILES:
    enum = re.search(r'enum class E' + family + r'Page\b[^{]*\{([^}]+)\}', (SRC / header).read_text("utf-8-sig"))
    order[family] = [family + "." + name.strip() for name in enum[1].split(",") if name.strip()]
    assert order[family] == [k for k in pages if k.startswith(family + ".")], header


def tracked(folder):
    data = subprocess.check_output(["git", "ls-files", "-z", folder], cwd=ROOT)
    return [ROOT / s for s in data.decode().split("\0") if s]


def assign(stem, scope, line):
    direct = [key for key in pages if key.startswith(("Cabin.", "Fog.", "Clinic.")) and
              ("E" + key.replace(".", "Page::")) in line]
    if direct:
        return direct
    if stem == "FogDepot":
        if "退出" in line or "Dormant?" in line:
            return ["Fog.ExitGame", "Fog.Settings", "Fog.SellConfirm"]
        if "Sale?" in line or "Single?" in line:
            return ["Fog.SellConfirm"]
    scoped, generic = [], []
    for k, (_, _, patterns) in pages.items():
        for pattern in patterns:
            glob, _, func = pattern.partition(":")
            if fnmatch.fnmatchcase(stem, glob):
                if not func:
                    generic.append(k)
                elif scope.endswith("::" + func):
                    scoped.append(k)
    return list(dict.fromkeys(scoped or generic)) or ["Extra.Common"]


def norm(s):
    return "".join(s.split())


def edit(label, kind):
    simple = " ".join(label.split())
    if kind == "待核":
        return "保留", "先核对用途与可见性，避免误删"
    if kind == "场景":
        return "保留", "现场定位与编号，须和地图、口头称呼对读"
    if kind == "表格":
        return "保留", "跨页物品或部位名称，先核对同名异物"
    if re.fullmatch(r'[\s|/·•\-—]+', label):
        return "合并", "仅分隔相邻内容，随所在一行复核"
    if re.search("损失|不可撤|无法恢复|死亡|丢失|不会保留|不能撤离|确认|放弃", simple):
        return "保留", "风险或操作后果必须在行动前可见"
    if re.search("缺少|不足|已满|不能|尚未|失败|已锁|需先|请先|无法|未开放", simple):
        return ("缩写" if len(simple) > 22 else "保留"), "保留失败原因及可执行的下一步"
    if simple == "点击查看详情":
        return "删除", "优先检查同区详情入口，确认可发现后再删重复提示"
    if re.search("点击此处|欢迎来到|温馨提示|友情提示|您可以通过", simple):
        return "删除", "先验证同屏有等效入口，只移除无信息的引导前缀"
    if len(simple) >= 32 or simple.count(" / ") > 1 and len(simple) >= 27:
        return "移到详情", "首屏先交代动作或结果，展开再看完整条件"
    if simple.count("/") >= 3 and len(simple) > 15:
        return "合并", "复核并列分栏，去掉重复的上级名称"
    if len(simple) >= 21:
        return "缩写", "短句突出动作与对象，保留数量和关键限制"
    if FORMAT.search(label) or any(c.isdigit() for c in simple):
        return "保留", "数量、编号、状态或按键因当前对象而变"
    return "保留", "识别对象或操作用的短标签，需结合上下文判断重复"


def export(path, head, records):
    def safe(x):
        s = str(x)
        return "'" + s if s.lstrip().startswith(("=", "+", "-", "@")) else s
    with path.open("w", encoding="utf-8-sig", newline="") as stream:
        w = csv.writer(stream)
        w.writerow(head)
        for row in records:
            assert len(row) == len(head), (path, row)
            w.writerow(list(map(safe, row)))


def read_logs(files):
    drawn = []
    for p in files:
        text = p.read_text("utf-8-sig", errors="replace")
        if not re.search(r'RIDGE_END .*?failed=0\b', text):
            raise ValueError(f"缺少通过的 UE 结束标志 {p}")
        start = len(drawn)
        for n, line in enumerate(text.splitlines(), 1):
            if "COPY_DRAW " not in line:
                continue
            stage, layer, number, x, y, w, size, fit, shown = line.split("COPY_DRAW ", 1)[1].split(" ", 8)
            page = order[layer][int(number)]
            drawn.append((page, f"{p.name}:{n}", stage, f"{x},{y}", w, size, fit, shown))
        if len(drawn) == start:
            raise ValueError(f"没有有效绘制记录 {p}")
    return drawn


def statements(raw):
    # Physical lines are retained for replay even when multiple literals form one sentence.
    offsets = [0] + [m.end() for m in re.finditer("\n", raw)]
    lines, scopes, guards = raw.split("\n"), [], []
    scope = cond = ""
    for s in lines:
        func = re.match(r'^\s*(?:[\w:<>&*]+\s+)+(\w+::\w+)\s*\(', s)
        if func or s.startswith("}"):
            scope, cond = (func[1] if func else ""), ""
        branch = re.match(r'^\s*(?:else\s+)?(if\s*\(.*|case [^:]+::\w+:|switch\s*\(.*)', s)
        if branch:
            cond = branch[1].split("{")[0].split(";")[0][:125]
        scopes.append(scope)
        guards.append(cond)
    for match in QUOTE.finditer(raw):
        token = match[0]
        if not token.startswith('"') or len(token) <= 2:
            continue
        idx = bisect.bisect_right(offsets, match.start()) - 1
        prior, following = idx, idx
        while prior > 0 and idx - prior < 5 and lines[prior-1].rstrip().endswith(("(", ",", "?", ":", "+", "=")):
            prior -= 1
        while following + 1 < len(lines) and following - idx < 7 and lines[following].rstrip().endswith(("(", ",", "?", ":", "+", "=")):
            following += 1
        call = " ".join(line.strip() for line in lines[prior:following+1])
        col = match.start() - offsets[idx]
        yield idx+1, col+1, token[1:-1], lines[idx][:col], scopes[idx], guards[idx], call


def internal(stem, label, before, call):
    if 'Check' in stem or stem.endswith("Test") or stem in {"ClinicAudit", "FogExitSurvey", "FogCopyAudit"}:
        return "测试与审计"
    if re.search(r"UE_LOG\b|ensureMsgf|checkf\(|StaticLoadObject|LoadObject<|FParse::|FindObject<|TRACE_CPUPROFILER|^#include", call):
        return "日志、断言或资源引用"
    if not HAN.search(label) and (re.match(r'/(?:Game|Engine|Script)/|(?:SM_|MI_|T_|S_|BP_|M_|Ridge\w{4,})', label)
                                  or re.search(r'UPROPERTY|UFUNCTION|UCLASS|#include|DECLARE_|meta\s*=|FName\($', before)):
        return "内部标识或反射"
    return ""


def script_strings(p):
    raw = p.read_text("utf-8-sig")
    tree = ast.parse(raw)
    lines = raw.splitlines()
    for node in ast.walk(tree):
        if not isinstance(node, ast.Constant) or not isinstance(node.value, str):
            continue
        val = node.value
        line = lines[node.lineno-1].strip()
        if not val.strip():
            continue
        if not HAN.search(val) and not (re.fullmatch(r'[\dA-Z][A-Z0-9 /.·+\-]{0,42}', val)
                and (len(val) > 1 or re.search(r'\b(?:han|sign|letters|text|print|mark)\(', line))):
            continue
        yield node.lineno, node.col_offset + 1, val, line

# Findings from the matching exports, not an assertion that every glyph was legible.
PLATES = {
    "CampusCard": "06 救济点 RELIEF | 08 失物招领 | 01/02 校区 COURT",
    "LabCard": "06 档案走廊 ARCHIVE | 06 限制通行 06 ACCESS",
    "HallCard": "01 主楼值班厅 MAIN HALL | 01 值班厅 MAIN HALL",
    "TigerCard": "钟楼 | 北岭粮站",
}
AREAS = {"campus": "校区", "lab": "实验室", "reach": "衔接段", "tiger": "钟楼街", "main": "主楼",
         "market": "东街", "signals": "撤离标识", "tidal": "泵湾", "basin": "泵湾", "court": "训练场",
         "transfer": "转运站", "watch_mesh": "值班室", "yard": "堆场"}


def inspect(assets, snapshots, out, document=False):
    proof = read_logs(snapshots)
    by_text, by_page, counts, material = defaultdict(list), defaultdict(list), Counter(), defaultdict(Counter)
    rows, diagnostics, draws, manifest = [], [], [], []
    originals = {}
    for page, log, stage, xy, width, size, fit, label in proof:
        by_text[norm(label)].append(log)
        originals.setdefault(norm(label), label)
        by_page[page].append(label)
        action, why = edit(label, "绘制")
        draws.append([page, pages[page][0], log, stage, xy, width, size, fit, label, action, why])

    def record(keys, kind, ref, scope, cond, value, call, state=""):
        action, why = edit(value, kind)
        found = by_text.get(norm(value), [])
        example = ""
        if found:
            example = originals[norm(value)]
        elif FORMAT.search(value) and len(norm(FORMAT.sub("", value))) >= 2:
            pat = re.compile(".*?".join(map(re.escape, FORMAT.split(norm(value)))))
            example = next((s for k in keys for s in by_page[k] if pat.fullmatch(norm(s))), "")
            if example:
                found = by_text[norm(example)]
        status = state or ("同文绘制，调用点待核" if found else "待核触发或完整拼接")
        rows.append([" / ".join(keys), " / ".join(pages[k][0] for k in keys), kind, ref, scope,
                     cond or pages[keys[0]][1], value, example or value, call, action, why, status,
                     found[0] if found else ""])
        for k in keys:
            material[k][kind] += 1
        counts[kind] += 1

    for p in tracked("Source/SurvivalLab"):
        if p.suffix not in (".cpp", ".h", ".inl"):
            continue
        for n, col, value, before, scope, branch, call in statements(p.read_text("utf-8-sig")):
            loc = f"{p.relative_to(ROOT).as_posix()}:{n}:{col}"
            category = internal(p.stem, value, before, call)
            if category:
                diagnostics.append([category, loc, value, call])
                continue
            kind = "中文" if HAN.search(value) else "缩写与格式" if (
                norm(value) in by_text or FORMAT.search(value) or re.fullmatch(r'[A-Z\d /+→×%.·_:()\[\]<>-]{1,34}', value)
            ) else "待核"
            target = assign(p.stem, scope, call)
            condition = (pages[target[0]][1] + " · 邻近分支 " + branch) if branch else ""
            record(target, kind, loc, scope or p.stem, condition, value, call)
    for p in tracked("Content"):
        if p.suffix.lower() != ".csv":
            continue
        with p.open(encoding="utf-8-sig", newline="") as stream:
            records = csv.DictReader(stream)
            assert "Label" in records.fieldnames, p
            for row in records:
                label = row["Label"]
                record(["Extra.Clinic", "Extra.Index"], "表格", f"{p.relative_to(ROOT).as_posix()}:{records.line_num}",
                       p.stem, "载入数据行 " + row["Name"], label, str(row))
    for p in tracked("Tools"):
        if p.suffix != ".py" or p.parts[-2] in ("World", "Copy"):
            continue
        for n, col, val, line in script_strings(p):
            ref = f"{p.relative_to(ROOT).as_posix()}:{n}:{col}"
            if re.search("check|proof|audit|test|smoke|validate|verify", p.stem, re.I) or line.startswith(("assert ", "raise ", "print(")):
                diagnostics.append(["工具校验", ref, val, line])
                continue
            group = p.parent.name
            area = AREAS.get(p.stem, group)
            key = {"Cabin": "Cabin.Room", "RepairRoom": "Extra.Training", "WatchCabin": "Fog.Watch",
                   "DeckDress": "Cabin.Deck", "EastStreet": "Fog.Field", "District": "Fog.Field",
                   "Finish": "Fog.Field"}.get(group, "Fog.Field" if p.stem in AREAS else "Extra.Common")
            rendered = re.search(r"(?:han|letters|sign|enamel|mark|paint|text|station)\s*\(", line, re.I)
            record([key], "场景" if rendered else "待核", ref, area, "靠近标牌或模型 · " + area, val, line,
                   "待核贴图、字模及实际机位" if rendered else "待核脚本用途，可能为制图标识或说明")
    meta = json.loads(assets.read_bytes())
    names = {name: kind for name, kind in meta["assets"]}
    loaded = dict(meta['blueprints'])
    maps = dict(meta['maps'])
    assert names and maps and set(loaded).issubset(names)
    for name, cls in sorted(names.items()):
        tag = name.rsplit("/", 1)[1].removeprefix("T_")
        note = "登记类型，未核内部文字"
        if name in maps:
            note = f"已载入，TextRender 组件 {maps[name]}，不含材质与网格字"
        elif name in loaded:
            note = "已载入，图表、默认值与动态文案待核 · " + loaded[name]
        elif cls == "Texture2D":
            note = "待核贴图，含可能的材质通道"
            if tag in PLATES:
                note = "首轮截面已辨，细字待核 · " + PLATES[tag]
                for mark in PLATES[tag].split(" | "):
                    record(["Fog.Depot", "Fog.District"], "场景", name, tag, "查看关卡图卡", mark,
                           name, "首轮已辨，缩放与远景小字待核")
        manifest.append([name, cls, note])
    for world, actor, value in meta["signs"]:
        record(["Fog.Field"], "场景", world, actor, "经过实体招牌", value, actor, "待核实际视线")
    routes = []
    for k, (title, route, hints) in pages.items():
        ids = material[k]
        seen = by_page[k]
        sample = next((s for s in seen if HAN.search(s) and s not in ("训练医疗", "雾线撤离")), "")
        if not sample:
            sample = next((r[6] for r in rows if k in r[0].split(" / ") and HAN.search(r[6])), "")
        routes.append([k, title, route, " ".join(hints), ids["中文"], ids["表格"]+ids["场景"], len(seen),
                       sample, "已采底层页，叠层及分支待核" if seen else "待核入口与分支"])
    out.mkdir(exist_ok=True, parents=True)
    export(out / "入口.csv", ["键","入口","出现条件","源码范围","中文候选","表格与场景","绘制记录","样例或候选","核实程度"], routes)
    if document:
        (ROOT / "Docs/文字入口.csv").write_bytes((out / "入口.csv").read_bytes())
    export(out / "内容.csv", ["入口键","候选画面","来源","位置","函数或区域","入口与邻近条件","片段或原文","同文样例或原式",
                           "上下文","建议","理由","核实程度","同文或格式匹配位置"], rows)
    export(out / "画面.csv", ["底层页","入口","日志行号","回放阶段","位置","宽度","字号","适配比","完整文字","建议","理由"], draws)
    export(out / "非玩家.csv", ["用途","位置","字符串","语境"], diagnostics)
    export(out / "资产.csv", ["路径","类型","核实程度"], manifest)
    print("页面", len(routes), "采到底层页", sum(bool(v) for v in by_page.values()), "绘制", len(draws), "资产", len(manifest),
          "分类", dict(counts), "隔离", len(diagnostics), "动作", dict(Counter(row[9] for row in rows)))
    print("缺少中文候选", [k for k in pages if not material[k]["中文"]])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--assets", type=Path, default=SAVED / "assets.json")
    cli.add_argument("--out", type=Path, default=SAVED)
    cli.add_argument("--document", action="store_true", help="将画面入口表更新到 Docs")
    cli.add_argument("logs", type=Path, nargs="+")
    args = cli.parse_args()
    inspect(args.assets, args.logs, args.out, args.document)
