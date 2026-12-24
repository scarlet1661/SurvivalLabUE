"""Survey 0.12 field entrances. Centimetres, +X east, +Y south.
Run survey.py in the editor commandlet, then run this with stock Python.
Only the tracks in this file are specified by hand. All clearances are probed.
"""
import ast
from collections import Counter
import csv
import io
import hashlib
import json
from math import cos, radians, sin
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "Source/SurvivalLab"
SAVED = ROOT / "Saved/WorldSurvey"
TABLE = ROOT / "Docs/六区门表.csv"
N, B, T, M, L, C = "NorthRidge TidalBasin TigerMouth MainHall CoreLab Campus".split()
NAMES = {N: "北岭", B: "沉泵湾", T: "虎口", M: "主楼", L: "实验室", C: "校区"}
RADIUS, HALF = 34, 90


def inputs(name):
    """Refuse to stamp a stale trace after editing either shapes or maps."""
    files = [ROOT / f"Content/Ridge/Maps/{name}.umap", Path(__file__),
             ROOT / "Tools/World/survey.py", ROOT / "Tools/Finish/market.py",
             SRC / "RidgeTypes.h", SRC / "FogRoomLayout.inl", SRC / "FogYardLayout.inl",
             SRC / "FogLockup.inl", SRC / "FogFreight.inl", SRC / "FogDistrict.h", SRC / "FogLab.cpp"]
    return {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in files}


def source(name):
    return (SRC / name).read_text("utf-8-sig")


def local_boxes(name, key):
    block = source(name).split(" " + key + "[]={", 1)[1].split("};", 1)[0]
    for pos, half, tag in re.findall(r"FVector\(([^)]+)\), FVector\(([^)]+)\), (-?\d+)}", block):
        yield tuple(map(float, pos.split(","))), tuple(map(float, half.split(","))), int(tag)


def unit(angle):
    assert angle % 90 == 0
    return round(cos(radians(angle))), round(sin(radians(angle)))


def shifted(origin, yaw, x=0, y=0, z=0):
    u, v = unit(yaw)
    return (origin[0]+u*x-v*y, origin[1]+v*x+u*y, origin[2]+z)


def paths(name, rows):
    """Return inventory, temporary runtime shapes and floor-level probes."""
    items, boxes, probes = [], [], {}
    floor = "B1" if name == L else "1F"

    def record(code, place, point, kind, to, back, level=floor):
        items.append((name, NAMES[name], level, code, place, *point, kind, to, back))

    def box(pos, half, group="场景"):
        boxes.append((pos, half, group))

    def path(code, place, point, yaw, to, back, kind="常开", offsets=(0,), depth=115,
             level=floor, test="通"):
        record(code, place, point, kind, to, back, level)
        probes[code] = (test, [[shifted(point, yaw, d, off, HALF+2) for d in (-depth, depth)]
                               for off in offsets])

    repair = local_boxes("FogRoomLayout.inl", "Solids")
    walls = list(repair)
    assert sum(tag == 0 for p, h, tag in walls) == 66
    sheds = [(a["at"], a["yaw"]) for a in rows if a.get("mesh") == "SM_RepairShed"]
    assert len(sheds) == {T: 2, N: 1}.get(name, 0)
    for num, (at, yaw) in enumerate(sorted(sheds), 1):
        title = ("东街南棚" if name == N else ("南窗收货棚" if num == 1 else "货站装卸棚"))
        shed("S%d" % num, title, at, yaw, path)

    if name in (N, B):
        tidal = name == B
        sites = re.findall(r"\{FVector\(([-\d.,]+)\), (\d+)}", source("FogRoomLayout.inl").split("};", 1)[0])
        at, yaw = sites[int(tidal)]
        loc = tuple(map(int, at.split(",")))
        shed("R", "维修间", loc, int(yaw), path)
        for p, h, tag in walls:
            box(shifted(loc, int(yaw), *p), h)
        for p, h, tag in local_boxes("FogYardLayout.inl", "YardBasinSolids" if tidal else "YardNorthSolids"):
            box(p, h)
        loc, yaw = ((3180, 3200, 0), 0) if tidal else ((-2085, -3340, 0), 180)
        shed("A", "武器库", loc, yaw, path)
        for p, h, tag in walls:
            if tag in (0, 1):
                box(shifted(loc, yaw, *p), h)
        # Two solid cabinet backs, the projecting drawer included for walking.
        for x in (67, 167):
            box(shifted(loc, yaw, x, 244, 108), (49, 35, 108))
        loc, yaw = ((-4500, -2580, 0), 180) if tidal else ((2580, 1540, 0), 0)
        for p, h in [((0, 0, 7.5), (303, 122, 7.5)), ((0, 0, 253), (303, 122, 6)),
                     ((298, 0, 131), (5, 113, 116)), ((244, 0, 60), (38, 90, 45))]:
            box(shifted(loc, yaw, *p), h)
        for s in (1, -1):
            for p, h in [((0, 117*s, 131), (303, 5, 116)), ((-297, 108*s, 131), (6, 4, 116)),
                         ((-309.5, 174.3*s, 129.5), (4.4, 59.3, 122.5))]:
                box(shifted(loc, yaw, *p), h)
        path("F", "堆场货柜双扇", shifted(loc, yaw, -309, 0, 15), yaw, "工作台", "同口折返", "两扇外展固定")

    if name == N:
        for i, x in enumerate((-2550, 2550), 1):
            for s in (-1, 1):
                k = ("北" if s < 0 else "南") + str(i)
                for j, side in enumerate((-1, 1)):
                    path(k+"西东"[j], k+"候车棚端口", (x+side*860, s*2330, 0), 0, "候车区", "对侧端口或侧廊")
                    for d in (-1, 1):
                        path(k+"西东"[j]+("内" if d == -s else "外"), k+"候车棚侧廊",
                             (x+side*640, s*2330+444*d, 0), 90, "候车区", "相邻端口", offsets=(0, -96, 96))
        for s in (-1, 1):
            path("E%d" % (1 if s < 0 else 2), "东街连廊", (5390, 920*s, 0), 0, "钟楼街", "另一侧连廊")
    if name == B:
        for i, y in enumerate((-1330, 1340), 1):
            for j, (x, dy) in enumerate(((-645, 0), (645, 0), (0, -550), (0, 550))):
                path("P%d%s" % (i, "西东北南"[j]), f"{i} 号泵房"+"西东北南"[j]+"口",
                     (3480+x, y+dy, 0), 0 if x else 90, f"泵室 {i}", "另三侧通道",
                     offsets=(0, -100, 100, -194, 194, -320, 320) if x else (0, -112, 112, -191, 191))
        for i, a in enumerate(barriers(rows, "Lock room"), 1):
            x, y, _ = a["at"]
            path(f"L{i}", "中闸值班窗", (x, y, 0), 0, "双面窗台实墙", "绕两侧", "封闭窗口", test="阻")
    if name == T:
        path("Y", "货站门廊", (5380, 0, 0), 0, "装卸场", "南侧车道")
        for i, x in enumerate((1260, 1980, 2700, 3420), 1):
            path(f"W{i}", "海关联排票窗", (x, -740, 0), 90, "保税场围墙", "沿墙绕至后街", "封闭窗口", test="阻")
        path("W5", "东侧查验窗", (8950, 480, 0), 90, "查验隔断", "两端绕行", "封闭窗口", test="阻")
    if name == M:
        path("H", "调度主门", (-370, 0, 0), 0, "调度大厅", "同口回广场")
        for s, side, title, dest in ((-1, "N", "值班间", "报务室"), (1, "S", "复印间", "档案室")):
            for i, x in enumerate((475, 1970), 1):
                path(side+str(i), "大厅侧口", (x, 564*s, 0), 90, title, side+str(3-i))
            path(side+"3", title+"内门", (2490, 1440*s, 0), 0, dest, title+"回大厅")
        path("B1", "地下通廊尽头", (5178, 0, -320), 0, "实验室当前通过交互换区", "原梯返 1F",
             "实体封端", level="B1", test="阻")
    if name == L:
        path("06", "门禁双滑门", (320, 0, 0), 0, "核验门禁台后到档案区", "开启后双向", "需核验", test="锁通")
        for s in (-1, 1):
            box((320, 62*s, 107), (8, 62, 107), "锁")
            box((320, 194*s, 107), (8, 62, 107), "开")
        path("18", "核心隔墙", (5580, 0, 0), 0, "核心机柜", "中央走廊")
        for s, side in ((-1, "N"), (1, "S")):
            for i, x in enumerate((-3395, -1605, 1380, 4155, 6750, 8070)):
                dest = (("通风清洗", "档案机房", "机组备品") if s < 0 else ("访客更衣", "阅览室", "主机间"))[i//2]
                path(f"{side}{i+1}", "走廊侧门", (x, 570*s, 0), 90, dest, f"{side}{(i^1)+1}",
                     offsets=(0, -88, 88, 149, -149, 196, -196))
    if name == C:
        for code, place, x, y, angle in [("06", "救济点", -1355, -524, 90), ("08", "招领点", 515, -524, 90),
                                          ("W", "西侧收发", -2260, -1245, 0), ("E", "东侧收发", 1530, -1245, 0)]:
            path(code, place+"入口", (x, y, 0), angle, place, "大厅内另三口", offsets=(0, -100, 100, -180, 180))
        path("18", "粮站门廊", (4230, 0, 0), 0, "装卸场", "北侧绕墙")
        path("K", "货柜门廊", (6020, -1420, 0), 0, "粮柜前场", "同路返回")
        path("F", "粮柜双扇", (6341, -1420, 15), 0, "玉米柜", "同口折返", "两扇外展固定")
    facades(name, rows, path, record)
    stairways(name, rows, record, probes)
    assert len(set(i[3] for i in items)) == len(items)
    return items, boxes, probes


def barriers(rows, label):
    return sorted((a for a in rows if "half" in a and a["label"].rsplit(" ", 1)[0] == label), key=lambda a: a["at"])


def shed(code, title, at, angle, path):
    for i, (x, y, yaw) in enumerate(((-205, -293.8, 90), (388.8, 135, 0))):
        path(code+str(i+1), title+"正侧"[i]+"门", shifted(at, angle, x, y), yaw, title,
             code+str(2-i), offsets=(0, -42, 42))
    path(code+"W", title+"背窗", shifted(at, angle, -388.8, 165), 0,
         "墙裙及固定窗", code+"1 或 "+code+"2", "封闭窗口", test="阻")


def facades(name, rows, path, record):
    script = ast.parse((ROOT / "Tools/Finish/market.py").read_text("utf-8-sig"))
    shops = next(ast.literal_eval(a.value) for a in script.body
                 if isinstance(a, ast.Assign) and getattr(a.targets[0], "id", "") == "SHOPS")
    east = next(ast.literal_eval(a.value) for a in ast.walk(script)
                if isinstance(a, ast.Assign) and getattr(a.targets[0], "id", "") == "choices")
    bodies = [a for a in barriers(rows, ("East " if name == N else "")+"Shops") if a["half"][2] > 200]
    i = k = 0
    for a in sorted((a for a in rows if a.get("mesh") == "SM_StreetRow"), key=lambda a: tuple(a["at"])):
        x, y, z = loc = a["at"]
        yaw = a["yaw"]
        centre = shifted(loc, yaw, 22, 0, 560)
        body = next((b for b in bodies if tuple(b["at"]) == centre and b["yaw"] == yaw), None)
        if body:
            bodies.remove(body)
            i += 1
            seed = east.get((x, y), (round(x/916)*3 + round(y/910)*2 + 7) % len(shops))
            if abs(y) > 3000 and seed == 3:
                seed = 7
            title = shops[seed][0] + " %02d" % (3+abs(int(x//100)) % 83)
            # Test the middle and both shoulders. Positive detections must be
            # from the backing wall itself, not an arbitrary outer obstacle.
            path(f"J{i:02}", title, shifted(loc, yaw, -374, -61), yaw, "落闸后为实体铺面",
                 "沿街绕行", "卷闸落锁", offsets=(-185, 0, 185), test="阻")
        else:
            k += 1
            if z == 428 and name == M:
                kind, reason, level = "高层布景", "主楼顶层无楼梯", "2F"
            elif name == T and y == -1285 and 860 < x < 3840:
                kind, reason, level = "封闭院内", "保税场四面有围墙", "1F"
            else:
                assert x < -5100 or x > 10100 or abs(y) > 3680, (name, a)
                kind, reason, level = "远景", "实体街界以外", "1F"
            record(f"V{k:02}", "背景铺面", shifted(loc, yaw, -374, -61), kind, reason, "不可达", level)
    assert not bodies, (name, bodies)
    for a in barriers(rows, ("East " if name == N else "")+"Clock house"):
        x, y, _ = a["at"]
        path("CL", "钟楼基座", (x-343, y, 0), 0, "封砌基座", "广场环行", "固定封闭", test="阻")


def stairways(name, rows, record, probes):
    for label, expected, height, length in (("Stair tread", 20, -16, 38), ("East Footway step", 18, 17, 34)):
        legs = barriers(rows, label)
        if not legs:
            continue
        if label == "Stair tread":
            groups = [("B", "中央楼梯", legs, 1, "1F ↔ B1", "Lab platform")]
        else:
            groups = [("DW", "天桥西梯", legs[:18], 1, "1F ↔ 桥面", "East Bridge"),
                      ("DE", "天桥东梯", legs[18:][::-1], -1, "1F ↔ 桥面", "East Bridge")]
        for code, title, steps, direction, levels, end in groups:
            assert len(steps) == expected
            spans = []
            x0, y, _ = steps[0]["at"]
            prev = (x0-direction*length, y, 0)
            for index, a in enumerate(steps, 1):
                x, cy, z = a["at"]
                w, d, h = a["half"]
                top = z+h
                assert cy == y and x == prev[0]+length*direction and w*2 == length
                assert top-prev[2] == height and 0 < abs(height) <= 35 and d > RADIUS
                prev = (x, cy, top)
                # Discrete ascent/descent with foot kept clear of next nosing.
                spans.append([(px, y, HALF+2+top+abs(height)*2) for px in (x-length/2, x+length/2)])
            landing, = barriers(rows, end)
            assert abs(landing["at"][0]-prev[0]) == landing["half"][0]+length/2
            assert sum(a[2] for a in (landing["at"], landing["half"])) == prev[2]
            record(code, title, (x0, y, 0), f"{expected}级×{abs(height)}厘米",
                   "地下通廊" if name == M else "天桥", "原梯折返" if name == M else "对侧梯", levels)
            probes[code] = ("梯", spans)



def room_pairs(name, items):
    # Each rectangle is strictly inside ONE room. The search cannot go
    # around an external wall to prove an internal connection.
    for row in items:
        if row[4].endswith("正门") and row[3] != "H":
            key = row[3][:-1]
            second = next(x for x in items if x[3] == key+"2")
            x, y = second[5], row[6]
            u = 1 if x > row[5] else -1
            cx, cy = round(x-388.8*u), round(y+293.8*u)
            yield key+"1", key+"2", (cx-366, cy-266, cx+366, cy+266)
    if name == M:
        for key, s in (("N", -1), ("S", 1)):
            low, high = sorted([s*592, s*1762])
            yield key+"1", key+"2", (-328, low, 2455, high)
            yield key+"2", key+"3", (-328, low, 2455, high)
    if name == B:
        for i, y in enumerate((-1330, 1340), 1):
            for j in "东南北":
                yield f"P{i}西", f"P{i}{j}", (2860, y-525, 4100, y+525)
    if name == N:
        for k, x in enumerate((-2550, 2550), 1):
            for s, y in (("北", -2330), ("南", 2330)):
                bounds = (x-835, y-410, x+835, y+410)
                for side in ("东", "西"):
                    for edge in ("内", "外"):
                        yield s+str(k)+side+edge, s+str(k)+side, bounds
                yield s+str(k)+"西", s+str(k)+"东", bounds
    if name == C:
        for a, b in (("06", "W"), ("06", "08"), ("08", "E")):
            yield a, b, (-2240, -2260, 1510, -545)
    if name == L:
        for k, s in (("N", -1), ("S", 1)):
            low, high = sorted([s*595, s*2670])
            for i, (x, xx) in enumerate(((-5000, 276), (359, 5550), (5610, 9530))):
                yield k+str(2*i+1), k+str(2*i+2), (x, low, xx, high)


def route(start, end, bounds, hit):
    """Use the engine's own capsule queries for a short two-way indoor path."""
    from heapq import heappop, heappush
    from math import dist
    x0, y0, x1, y1 = bounds

    def inside(p):
        return x0 <= p[0] <= x1 and y0 <= p[1] <= y1

    start, end = tuple(start), tuple(end)
    assert inside(start) and inside(end)
    queue = [(0, start)]
    source = {start: None}
    while queue:
        _, p = heappop(queue)
        if not hit(p, end):
            points = [end]
            while p is not None:
                points.append(p)
                p = source[p]
            points.reverse()
            assert all(not hit(b, a) for a, b in zip(points, points[1:]))
            return points
        for step in ((40, 0), (0, 40), (-40, 0), (0, -40)):
            q = (p[0]+step[0], p[1]+step[1], p[2])
            if not inside(q) or q in source or hit(p, q):
                continue
            source[q] = p
            heappush(queue, (dist(q, end), q))
    return []


def walks(name, items, routes, trace, hit):
    walks = {}
    for a, b, bounds in room_pairs(name, items):
        x, y, xx, yy = bounds

        def inner_points(k):
            tests = trace[k][-1]
            return [p for j, span in enumerate(routes[k][1]) if not any(tests[j])
                    for p in span if x <= p[0] <= xx and y <= p[1] <= yy]

        label = a+"-"+b
        walks[label] = []
        for p in inner_points(a):
            for q in inner_points(b):
                result = route(p, q, bounds, hit)
                if result:
                    walks[label] = result
                    break
            if walks[label]:
                break
    return walks


def compare(name, entries, probes, trace):
    assert set(trace) == set(probes), name
    result = []
    for row in entries:
        code = row[3]
        message = "仅定位"
        if code in probes:
            expected, spans = probes[code]
            trials = trace[code]
            assert len(trials) == (2 if expected == "锁通" else 1)
            for i, trial in enumerate(trials):
                assert len(spans) == len(trial) and all(len(t) == 2 for t in trial)
                if expected == "阻" or (expected == "锁通" and not i):
                    assert all(a and b for a, b in trial), (name, code, trial)
                    message = "双向阻挡"
                else:
                    clear = [j for j, t in enumerate(trial) if t == [False, False]]
                    assert clear and (expected != "梯" or len(clear) == len(spans)), (name, code, trial)
                    message = {"锁通": "闭阻开通", "梯": "连续且有净空", "通": "双向通行"}[expected]
                    if len(spans) > 1 and expected != "梯":
                        message += " %.0f/%.0f" % tuple((u+v)/2 for u, v in zip(*spans[clear[0]]))[:2]
        result.append((*row, message))
    return result


def report():
    txt = io.StringIO(newline="")
    writer = csv.writer(txt, lineterminator="\n")
    writer.writerow("场景,区域,楼层,房号门号,位置,X,Y,Z,类型,门后,返回,碰撞核验".split(","))
    count = Counter()
    for name in NAMES:
        rows = json.loads((SAVED / (name+".json")).read_text("utf8"))
        entries, _, probes = paths(name, rows)
        receipt = json.loads((SAVED / (name+".trace.json")).read_text("utf8"))
        assert receipt["inputs"] == inputs(name), f"{name}: rerun survey.py"
        assert receipt["routes"] == json.loads(json.dumps(probes))
        writer.writerows(compare(name, entries, probes, receipt["trace"]))
        count.update(i[8] for i in entries)
        loops = {a+"-"+b for a,b,_ in room_pairs(name, entries)}
        assert set(receipt["walks"]) == loops
        assert all(receipt["walks"].values()), [k for k, v in receipt["walks"].items() if not v]
        print(name, len(entries), len(probes), "loops", len(loops))
    print(sum(count.values()), dict(count))
    if "--write" in sys.argv:
        TABLE.write_bytes(txt.getvalue().encode("utf-8-sig"))
    else:
        assert TABLE.read_text("utf-8-sig") == txt.getvalue(), "outdated table"


if __name__ == "__main__":
    report()
