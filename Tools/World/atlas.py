"""World-space fit for the six raid maps, in Unreal centimetres.

This is an engineering plan, not a list of live gateways. Run survey.py in UE
first. Run 'python Tools/World/atlas.py --map' and 'python Tools/World/atlas.py --table' to refresh the map in Docs.
"""
import csv
import heapq
import io
import json
import math
from pathlib import Path
import runpy
import sys

D = runpy.run_path(str(Path(__file__).with_name("doors.py")))
N, B, T, M, L, C = (D[k] for k in "NBTMLC")
ROOT, SAVED = D["ROOT"], D["SAVED"]
LABEL = D["NAMES"]
ORIGIN = {N: (0, 0, 0), T: (20500, 0, 0), M: (20500, 10800, 0),
          C: (17900, 21100, 0), B: (0, 18700, -128), L: (34100, 10800, -592)}
GROUND = {
    N: [(-5370,-3925),(5390,-3925),(5390,-1320),(7930,-1320),(7930,-2890),
        (12270,-2890),(12270,2890),(7930,2890),(7930,1320),(5390,1320),(5390,3925),(-5370,3925)],
    B: [(-5370,-3925),(5370,-3925),(5370,3925),(-5370,3925)],
    **{k: [(-5100,-3680),(10100,-3680),(10100,3680),(-5100,3680)] for k in (T,M,C)},
    L: [(-5030,-2700),(9580,-2700),(9580,2700),(-5030,2700)]
}

# Endpoints use a map-local frame. Interior vertices use world coordinates.
# All junctions have independent travel lanes and zero dependency on an exit.
ROADS = [
 ("01","东街货道",N,(12270,0,0),T,(-5100,0,0),640,[],
  "东街挡墙分段，沿钟楼街路缘接货站。虎口西墙后有一组背景铺面须移出道路。"),
 ("02","西堤步道",T,(-4350,3680,0),M,(-2240,-3680,0),430,
  [(16150,4260,0),(17140,5510,0),(18260,6470,0)],
  "沿海关围墙外侧折向主楼北街。两头的西堤渡口分称货站栈桥、主楼渡口。候船位在步道旁。"),
 ("03","后院校道",M,(6800,3680,0),C,(9400,-3680,0),520,[],
  "沿后院通勤车道接北货场，校门两侧围墙收口。移开两组外围布景，保持人车分道。"),
 ("04","南货运线",C,(-5100,0,0),B,(5370,2400,0),600,
  [(11200,21100,0),(8000,21100,-128)],
  "校园大道向西沿货车道接泵区，坡段长 32 米。装卸站和空运坪均不占主路。"),
 ("05","检修堤",B,(-5370,-1670,0),N,(-5370,2140,0),380,
  [(-7660,17030,-128),(-7660,8800,-128),(-7660,5600,-384),(-7660,2140,-384),
   (-7032,2140,-384),(-6576,2140,-192),(-6296,2140,-192),(-5840,2140,0)],
  "沿西侧泵管，经 32 米坡道下穿北岭南线，两个 12 级梯段回站。高水位时走堤顶，不借列车轨面。"),
 ("06","地下联廊",M,(5178,0,-320),L,(-5030,0,0),360,
  [(26300,10800,-320),(26908,10800,-592),(27640,10800,-592)],
  "主楼 B1 封端开口，保留上层外墙。缓冲厅后下 16 级至实验室西端。接点在 06 核验门外。")
]
# Explicit physical dispositions for all perimeter sides, including unused stubs.
EDGES = {
 N: ["北线异侧站台。接力候车位外留检票区，轨床止步。","东街货运道通虎口。E1 和 E2 留作同区回路。","南线列车占用轨床，空运坪单独候机。","西侧检修堤过区，西门为站内候车位。"],
 B: ["罐组背后为进水岸与检修护栏。","堤内货道进校区，装卸人流绕开空运坪。","列车到站停靠，轨道沿岸继续。","西检修门上堤，01 号门另设接引区。"],
 T: ["货栈高墙和保税仓边界，后街转回钟楼街。","卸车道回转，南线站只负责接驳。","西段沿堤进主楼，东段收于货场围墙。","钟楼街通北岭，货站栈桥负责候船。"],
 M: ["门房间留出西堤步道，北通道环楼。","后院车道回转，B1 在下方通向实验室。","后院通校区北货场，另一侧南街折回大厅。","主楼渡口候船，广场直达值班厅。"],
 C: ["北货场接后院，救济点后街回校园大道。","粮柜码头装卸区，B 候乘位有独立泊位。","操场和南货场以校墙收边。","校园大道接泵区，校门 A 候乘区在北侧。"],
 L: ["机房与冷却设备外墙，巡查道折回。","井前厅止于货运井，核验后才能搭乘。","货运通道折回核心机柜，机房封闭墙体。","地下联廊可返主楼，A 后勤出口另行接引。"]
}


def world(name, point):
    return tuple(a+b for a, b in zip(ORIGIN[name], point))


def length(points):
    return sum(math.dist(a,b) for a,b in zip(points, points[1:]))


def link_points(road):
    _, _, a, start, b, end, _, via, _ = road
    return [world(a, start), *via, world(b, end)]


def inside(name, x, y):
    output = False
    shape = GROUND[name]
    for (x0, y0), (x1,y1) in zip(shape, shape[1:]+shape[:1]):
        if (y0 <= y < y1 or y1 <= y < y0) and x < x0:
            output = not output
    return output


def measured(name):
    actors = json.loads((SAVED / (name + ".json")).read_text("utf8"))
    receipt = json.loads((SAVED / (name + ".trace.json")).read_text("utf8"))
    assert receipt["inputs"] == D["inputs"](name), "rerun UE survey after updating maps"
    _, dynamic, _ = D["paths"](name, actors)
    blocks, backdrop, exits = [], [], []
    for a in actors:
        x,y,z = a["at"]
        if 40 <= a.get("node", -1) <= 44:
            exits.append([a["node"], x, y])
        if a.get("mesh") == "SM_StreetRow" and not inside(name, x, y) and not z:
            backdrop.append([x,y])
        if "half" not in a:
            continue
        w,h,e = a["half"]
        if abs(a["yaw"]) == 90:
            w,h = h,w
        if z+e > 25 and z-e < 182:
            blocks.append([x,y,w,h])
    for (x,y,z), (w,h,e), group in dynamic:
        if z+e > 25 and z-e < 182 and group != "开":
            blocks.append([x,y,w,h])
    if name == M:
        blocks.append([3840,0,1340,235])  # avoid treating the stairwell as 1F
    if name == N:
        assert len(exits) == 5 and inside(name, 12269,0)
    return blocks, exits, backdrop


def detour(name, blocks, exits):
    """Rasterise with conservative capsule clearance. Include closed gates."""
    step = 40
    missing = set()
    for x,y,w,h in blocks+[[x,y,180,180] for _,x,y in exits]:
        for i in range(math.ceil((x-w-54)/step),math.floor((x+w+54)/step)+1):
            for j in range(math.ceil((y-h-54)/step),math.floor((y+h+54)/step)+1):
                missing.add((i,j))
    if name == B:
        for x in (-1800,1800):
            for i in range((x-280)//step,(x+280)//step+1):
                for j in range(-70,71):
                    if abs(j*step)>117 and abs(abs(j*step)-1630)>72:
                        missing.add((i,j))

    def node(p):
        n = tuple(round(u/step) for u in p[:2])
        assert n not in missing and inside(name,n[0]*step,n[1]*step), (name, p)
        return n

    def connect(a,b):
        start,end = node(a),node(b)
        todo = [(0,0,start)]
        paths = {start:(0,None)}
        while todo:
            _, g, cur = heapq.heappop(todo)
            if g != paths[cur][0]:
                continue
            if cur == end:
                chain = []
                while cur:
                    chain.append([v*step for v in cur])
                    cur = paths[cur][1]
                chain.reverse()
                return [p for i,p in enumerate(chain) if i in (0,len(chain)-1) or
                        any(chain[i-1][j]+chain[i+1][j] != 2*p[j] for j in (0,1))]
            x,y=cur
            for q in ((x+1,y),(x-1,y),(x,y+1),(x,y-1)):
                if q in missing or not inside(name,q[0]*step,q[1]*step):
                    continue
                if q not in paths or g+1 < paths[q][0]:
                    paths[q] = (g+1,cur)
                    h = abs(q[0]-end[0])+abs(q[1]-end[1])
                    heapq.heappush(todo,(g+1+h,g+1,q))
        raise ValueError(f"{name} route blocked {a} -> {b}")
    return connect


def approaches(name, blocks, exits):
    # Stop inside each existing wall. The cut and its outer surface remain
    # future work, visible as gaps in the planner.
    spots = {N: [(12120,0),(-5200,2160)],
             B: [(-5200,-1680),(5200,2400)],
             T: [(-4920,0),(-4360,3520)],
             M: [(-2240,-3520),(-1120,0),(2320,0),(6800,3520)],
             L: [(-4840,0),(-480,240)],
             C: [(9400,-3520),(-4920,0)]}[name]
    connect = detour(name, blocks, exits)
    legs = [(0,1),(1,2),(1,3)] if name == M else [(0,1)]
    return [connect(spots[i],spots[j]) for i,j in legs]


def route_book():
    book = {}
    for a in ORIGIN:
        for b in ORIGIN:
            if a == b:
                continue
            best = None
            todo = [(a,[a],[])]
            while todo:
                current, path, codes = todo.pop()
                if current == b:
                    if best is None or len(path) < len(best[0]):
                        best = (path,codes)
                    continue
                for code, _, u, _, v, *_ in ROADS:
                    if current not in (u,v):
                        continue
                    other = v if u == current else u
                    if other not in path:
                        todo.append((other,path+[other],codes+[code]))
            assert best, (a,b)
            book[a+"/"+b] = best
    assert len(book) == 30
    return book


def collect():
    maps = {}
    for k, origin in ORIGIN.items():
        blocks, exits, scenery = measured(k)
        walks = approaches(k, blocks, exits)
        maps[k] = dict(name=LABEL[k], origin=origin, area=GROUND[k], limits=EDGES[k],
                       walls=blocks, gates=exits, scenic=scenery, walks=walks)
    return maps


def test_segments(k, sweep):
    walls, gates, _ = measured(k)
    walks = approaches(k, walls, gates)
    result = []
    for path in walks:
        for p,q in zip(path, path[1:]):
            # The dry decks are 22 cm steps. Check headroom at deck level.
            base = 22 if k == B and any(min(p[0],q[0])-369 <= x <= max(p[0],q[0])+369
                      for x in (-1800,1800)) else 0
            a,b = (*p,92+base),(*q,92+base)
            result.append([a,b,sweep(a,b),sweep(b,a)])
    (SAVED / (k+".roads.json")).write_text(json.dumps(
        dict(paths=walks, sweeps=result, inputs=D["inputs"](k))),"utf8")
    return len(result),sum(r[2] or r[3] for r in result)


def check_crossing(road, maps):
    key, name, a, p, b, q, width, via, _ = road
    vertices = link_points(road)
    assert width >= 2*90 and len(vertices) >= 2
    for i,(u,v) in enumerate(zip(vertices, vertices[1:])):
        run = math.dist(u[:2], v[:2])
        rise=abs(u[2]-v[2])
        assert run>0
        if rise/run>.08:
            assert rise in [192,272] and run in [456,608] and key in ["05","06"]
        # The projected axis must fit through the entire gap. Basement
        # overlap is intentional: its own roof must remain below the slab.
        for j in range(1,101):
            at = [x+(y-x)*j/101 for x,y in zip(u,v)]
            for k, (ox,oy,oz) in ORIGIN.items():
                if k==L or key=="06":
                    continue
                assert not inside(k,at[0]-ox,at[1]-oy), (key,k,i,at)
    for k, at in ((a,p),(b,q)):
        x,y,z = at
        # The existing face must be found, including both B1 wall sections.
        geometry = json.loads((SAVED / (k+".json")).read_text("utf8"))
        cuts=[]
        for r in geometry:
            if "half" not in r:
                continue
            cx,cy,cz=r["at"]
            w,h,d=r["half"]
            if abs(r["yaw"]) == 90:
                w,h=h,w
            if abs(cx-x)<=w and abs(cy-y)<=h and cz-d<z+180 and cz+d>z+25:
                cuts.append(r["label"])
        assert cuts, (k,at)
        for _,gx,gy in maps[k]["gates"]:
            assert math.dist(at[:2],(gx,gy)) > width/2+180, (key,k)
    assert key!="06" or (ORIGIN[L][2]+426 <= -150 and p[2]==-320 and q[0]<320)
    return vertices


def create():
    maps = collect()
    for key, d in maps.items():
        test = json.loads((SAVED / (key+".roads.json")).read_text("utf8"))
        assert test["inputs"] == D["inputs"](key)
        assert test["paths"] == d["walks"]
        assert len(test["sweeps"]) == sum(len(p)-1 for p in d["walks"])
        assert all(not forward and not backward for a,b,forward,backward in test["sweeps"])
    assert sum(len(m["gates"]) for m in maps.values()) == 18
    table = io.StringIO(newline="")
    csvout = csv.writer(table, lineterminator="\n")
    csvout.writerow("路段,名称,起区,本地起点厘米,终区,本地终点厘米,净宽米,路中线米,起标高米,终标高米,走向,工程边界,世界坐标折点厘米".split(","))
    fmt = lambda p: "/".join(map(str,p))
    roads = []
    for rd in ROADS:
        key,title,a,p,b,q,width,via,why = rd
        points = check_crossing(rd,maps)
        m = round(length(points)/100,1)
        compass = ("东","东南","南","西南","西","西北","北","东北")
        dx,dy = (points[-1][i]-points[0][i] for i in (0,1))
        bearing = compass[round(math.atan2(dy,dx)*4/math.pi)%8]
        roads.append(dict(id=key,name=title,a=a,b=b,points=points,m=m,width=width/100,why=why,dir=bearing))
        csvout.writerow([key,title,LABEL[a],fmt(p),LABEL[b],fmt(q),width/100,m,
                         points[0][2]/100,points[-1][2]/100,bearing,why," → ".join(map(fmt,points))])
    return dict(maps=maps,roads=roads,trips=route_book()), table.getvalue()


def publish_local():
    atlas, sheet = create()
    data = json.dumps(atlas, ensure_ascii=False, separators=(",", ":"))
    assert "<" not in data
    viewer = ROOT / "Docs/六区道路总图.html"
    grid = ROOT / "Docs/六区接缝表.csv"
    html = viewer.read_text("utf8")
    left = '<script type="application/json" id="atlas-data">'
    head,tail = html.split(left)
    _,end = tail.split("</script>",1)
    updated = head+left+data+"</script>"+end
    if "--map" in sys.argv:
        viewer.write_bytes(updated.encode("utf8"))
    elif "--table" in sys.argv:
        grid.write_bytes(sheet.encode("utf-8-sig"))
    else:
        assert grid.read_text("utf-8-sig") == sheet
        assert updated == html
    print("MAP01 links",len(atlas["roads"]),"trips",len(atlas["trips"]),
          "paths",sum(len(v["walks"]) for v in atlas["maps"].values()))


if __name__ == "__main__":
    publish_local()
