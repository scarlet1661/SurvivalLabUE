"""Compare UE's actual F2 cards with the Kit exports from the same build.
Usage: python Tools/CheckGuide.py Saved/RidgeTests/Test_Fog_Kit_..._A-catalog.tsv Saved/RidgeTests/Display....log
"""
import csv
import re
import sys
from pathlib import Path


def read(file):
    with file.open(encoding="utf-8-sig", newline="") as data:
        return list(csv.DictReader(data, delimiter="\t"))


def compact(s):
    return "".join(s.split())


def field(text):
    # Preserve the separator between a material count and the following fee.
    return compact(re.sub(r"\s+(?=[0-9][0-9,]*\s+CR\b)", "|", text))


def label(name):
    shell = re.fullmatch(r"弹匣\d+/(\d+)", compact(name))
    if shell:
        return shell[1] + "发弹匣"
    return re.sub(r"弹×\d+$", "弹", compact(name))


def audit(catalogue, log):
    rows = read(catalogue)
    table = {r["id"]: r for r in rows}
    check = []

    def need(ok, description):
        if not ok:
            check.append(description)

    ids = {i for i in table if i.isdecimal()}
    other = set(table) - ids
    need(len(table) == len(rows) and bool(ids), "duplicate or missing physical rows")
    need(other == {"L0", "L1"} | {f"T{i}" for i in range(6)}, f"recheck extras {other}")
    cards, routes, loom = {}, {}, ""
    pairs = []
    for line in log.read_text(encoding="utf-8-sig").splitlines():
        if "INDEX_PAIR " in line:
            left, right = line.split("INDEX_PAIR ", 1)[1].split()
            pairs.append((left, right))
        if "INDEX_LOOM " in line:
            loom = field(line.split("INDEX_LOOM ", 1)[1])
        if "INDEX_CARD " in line:
            key, *fields = line.split("INDEX_CARD ", 1)[1].split("|")
            need(key not in cards and len(fields) == 7, f"duplicate/invalid card {key}")
            cards[key] = list(map(field, fields))
        if "INDEX_ROUTE " in line:
            key, kind = line.split("INDEX_ROUTE ", 1)[1].split()
            need(key not in routes, f"duplicate route {key}")
            routes[key] = kind
    if not cards or ids != routes.keys() or set(routes.values()) != cards.keys():
        raise ValueError("Missing or stale table. Run Kit and Display -TypeAudit on the same revision.")
    def cost_in(cost, text):
        return re.search(r"(?<![0-9])" + re.escape(cost) + r"CR", text.replace(",", "")) is not None

    titles = {c[2] for c in cards.values()}
    need(len(titles) == len(cards), "same title on multiple cards")
    for key in sorted(ids, key=int):
        r = table[key]
        chapter, section, title, benefit, use, origin, recipe = cards[routes[key]]
        expected = label(r["name"])
        need(title == expected and all((chapter, section, benefit, use, origin)), f"{key} maps to {title}, wanted {expected}")
        if title.endswith("发弹匣") and key == routes[key]:
            need(section == "弹匣" and ("手枪" in use) == (title == "12发弹匣"), f"{title} compatibility")
        elif r["rounds"] != "-1" and not title.endswith("发弹匣"):
            need(chapter == "子弹", f"{title} ammo")
        if r["ingredient1"] != "-1":
            for item, count in [(r["ingredient1"], r["quantity"]), (r["ingredient2"], "1")]:
                need(compact(table[item]["name"]) + "×" + count in recipe, f"{title} recipe {item}")
            if int(r["cost"]):
                need(cost_in(r["cost"], recipe), f"{title} upgrade cost")
    for title, site in (("潮铃手枪", "北岭转运站"), ("桥哨手枪", "沉泵湾")):
        entry = next((v for v in cards.values() if v[2] == title), None)
        need(entry and entry[1] == "枪械" and site in entry[5] and "12发" in entry[4] and "搜取" in entry[5], title)
    for key, card in cards.items():
        chapter, section, title, _, use, origin, recipe = card
        if section == "枪械配件":
            need(chapter == "装备" and "步枪" in use and "搜取" in origin and cost_in(table[key]["buy"], origin), f"{title} slot/source")
        if title == "20发弹匣":
            need("购买" not in origin, f"{title} has no shop button")

    # Reconstruct the current armor combinations from Kit slot data, without
    # trusting the links or the category assigned by the index itself.
    equipment = {}
    classes = {"战术胸挂": "快取胸挂", "防护背心": "防护衣身", "头盔": "头盔本体",
               "耳机": "耳机", "面罩": "独立面罩"}
    for k in ids:
        row = table[k]
        group = classes.get(row["slot"])
        if row["name"] in {"港勤插板", "巡行插板", "岩灰插板"}:
            group = "防弹插板"
        if group:
            equipment[k] = group
            need(cards[routes[k]][:2] == ["装备", group], f"wrong gear type: {row['name']}")
    links = {("防护衣身", "防弹插板"), ("防护衣身", "快取胸挂"),
             ("头盔本体", "独立面罩"), ("头盔本体", "耳机"), ("耳机", "独立面罩")}
    expected_pairs = {(a, b) for a, x in equipment.items() for b, y in equipment.items()
                      if (x, y) in links or (y, x) in links}
    need(len(equipment) == 18 and len(expected_pairs) == 90, "check new gear designs and mounts")
    need(len(pairs) == len(expected_pairs) and set(pairs) == expected_pairs,
         f"gear links missing/extra {sorted(expected_pairs ^ set(pairs))[:4]}")

    def materials(key, inputs, cost, alternate=None):
        info = cards[key]
        recipe = info[6] if alternate is None else alternate
        for i, amount in inputs:
            need(compact(table[i]["name"]) + "×" + amount in recipe, f"{info[2]} material {i}")
        need(cost_in(cost, recipe), f"{info[2]} fee")
    prefix = catalogue.name.removesuffix("-catalog.tsv")
    parts = read(catalogue.with_name(prefix + "-parts.tsv"))
    works = read(catalogue.with_name(prefix + "-works.tsv"))
    need(bool(parts and works), "empty auxiliary exports")
    for r in parts:
        if r["output"] != "-1":
            materials(r["output"], [(r["material"], r["qty"]), (r["other"], r["extra"])], r["cost"])
    for r in works:
        if r["loom"] == "1":
            materials(r["output"], [pair.split("*") for pair in r["inputs"].split(",")], r["cost"], loom)
        if (100 <= int(r["id"]) <= 103 or 150 <= int(r["id"]) < 200) and r["loom"] == "0":
            materials(r["output"], [pair.split("*") for pair in r["inputs"].split(",")], r["cost"])
            if int(r["amount"]) > 1:
                need("×" + r["amount"] in cards[r["output"]][5], r["name"] + " output")
    print(f"rows={len(rows)} states={len(ids)} extras={len(other)} cards={len(cards)} unique={len(titles)} issues={len(check)}")
    if check:
        raise ValueError(", ".join(dict.fromkeys(check)))


if __name__ == "__main__":
    audit(Path(sys.argv[1]), Path(sys.argv[2]))
