"""Rebuild the two static Chinese UI faces. Only needed when extending the character set."""
import argparse
import hashlib
import io
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "Content/FogFonts"
# google/fonts ofl/notosanssc/NotoSansSC[wght].ttf, SIL OFL, see Noto-OFL.txt.
ORIGINAL = "a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da"

def repertoire():
    chars = set(range(32, 127))
    for p in sorted((ROOT / "Source/SurvivalLab").iterdir()):
        if p.suffix in (".h", ".cpp"):
            chars.update(ord(c) for c in p.read_text("utf-8") if ord(c) > 127)
    chars.update(map(ord, "¥·×÷±↑↓←→—°“”‘’《》、：？！。…（）~【】％，／＋－ 0123456789"))
    # In-world door signage is outlined from this same typeface in Blender.
    chars.update(map(ord, "泊灯号甲板靶场枪匠军营"))
    for p in sorted((ROOT / "Content/ClinicTables").glob("*.csv")):
        chars.update(ord(c) for c in p.read_text("utf-8") if ord(c) > 127)
    # District chest names are authored in Blender scene data, not in C++.
    for p in sorted((ROOT / "Tools/District").glob("*.py")):
        chars.update(ord(c) for c in p.read_text("utf-8") if ord(c) > 127)
    return chars

def build(original, name, weight, chars, check):
    dest = DEST / ("Dispatch" + name + ".ttf")
    if not check:
        raw = Path(original).read_bytes()
        if hashlib.sha256(raw).hexdigest() != ORIGINAL:
            raise ValueError("Unexpected Noto source. Check release and license before updating.")
        font = TTFont(io.BytesIO(raw), recalcTimestamp=False)
        options = subset.Options()
        options.name_IDs = ["*"]
        options.name_languages = ["*"]
        options.layout_features = ["kern", "liga"]
        subsetter = subset.Subsetter(options)
        subsetter.populate(unicodes=chars)
        subsetter.subset(font)
        instantiateVariableFont(font, {"wght": weight}, inplace=True)
        # These static subsets use their own family name. Keep copyright and OFL records.
        family = "Dispatch SC"
        values = {1: family, 2: name, 3: family + "-" + name + "-080",
                  4: family + " " + name, 6: "DispatchSC-" + name, 16: family, 17: name}
        table = font["name"]
        table.names = [n for n in table.names if n.nameID not in values]
        for key, val in values.items():
            table.setName(val, key, 3, 1, 0x409)
        font.save(dest)
    face = TTFont(dest)
    missing = chars.difference(face.getBestCmap())
    missing = sorted(c for c in missing if c != 0xfeff)
    if missing:
        raise ValueError("Missing game text: " + "".join(map(chr, missing)))
    print(dest.name, len(face.getBestCmap()), dest.stat().st_size)

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--source")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    if not args.source and not args.check:
        ap.error("--source or --check is required")
    for style, value in [("Medium", 500), ("Heavy", 840)]:
        build(args.source, style, value, repertoire(), args.check)
