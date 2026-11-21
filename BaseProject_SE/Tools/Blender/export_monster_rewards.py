"""Build and export the monster rewards using the shared SGMESH pipeline."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props

helper = Path(__file__).with_name("export_crafting_props.py")
exporter = {"__file__": str(helper)}
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"), exporter)
exporter["OUT"] = props.ROOT / "SimpleGame/Assets/Models/Environment_v2"


def export_model(name, scale=None):
    exporter["export"](props.model, name, .72, scale=scale, pivot_xy=(0, 0))


props.start("HoneyDrop")
honey = props.material("Amber honey", (.82, .36, .035), roughness=.21)
shine = props.material("Golden honey streak", (1, .69, .15), roughness=.22)
props.lathe("Tapered honey drop", [(0, 0), (.18, .03), (.25, .15), (.23, .29),
                                   (.16, .40), (.09, .52), (.023, .63), (0, .65)], honey, 30)
props.tube("Amber glint", [(-.15, -.17, .14), (-.14, -.184, .23), (-.11, -.15, .33)],
           [.025, .024, .006], shine)
export_model("honey-drop")

props.start("VenomSac")
membrane = props.material("Violet sac", (.25, .09, .35), roughness=.32)
vein = props.material("Warm violet seams", (.38, .14, .34))
cap = props.material("Dark red chitin", (.13, .044, .027))
props.ell("Venom bulb", (0, 0, .19), (.25, .18, .19), membrane)
props.tube("Narrow duct", [(0, .02, .27), (.10, .05, .37), (.13, .05, .43)],
           [.09, .062, .032], cap)
for side in (-1, 1):
    props.tube("Sac membrane vein", [(0, -.16, .07), (side*.12, -.157, .17),
                                     (side*.13, -.139, .25), (.06, -.14, .31)],
               [.004, .013, .010, .004], vein)
export_model("venom-sac")

props.start("PillbugShell")
slate = props.material("Green slate plates", (.105, .15, .10))
rim = props.material("Worn olive rims", (.25, .28, .15))
for index in range(3):
    y = -.17 + .17 * index
    props.ell("Overlapping shell plate", (0, y, .135), (.32 - .034*index, .144, .135), slate)
    props.tube("Shell rim", [(-.26 + index*.03, y-.08, .12), (0, y-.11, .245),
                             (.26 - index*.03, y-.08, .12)], [.016, .024, .016], rim)
export_model("pillbug-shell")

props.start("HoneySkewer")
banana = props.material("Roasted banana", (.77, .49, .13))
caramel = props.material("Honey glaze", (.92, .46, .057), roughness=.21)
wood = props.palette["wood"]
props.tube("Skewer", [(0, -.46, .07), (0, .65, .07)], [.033, .008], wood)
for index in range(4):
    y = -.19 + .20*index
    props.ell("Banana slice", (0, y, .14), (.16, .093, .13), banana)
    props.tube("Glaze ribbon", [(-.14, y, .19), (-.08, y-.04, .249), (.04, y+.035, .263),
                                (.14, y, .19)], [.012, .026, .022, .012], caramel)
export_model("honey-skewer")

props.start("VenomSpear")
wood = props.palette["wood"]
rope = props.palette["rope"]
chitin = props.material("Lavender black stinger", (.16, .10, .22), roughness=.31)
props.tube("Spear shaft", [(0, .67, .038), (0, -.60, .038)], [.035, .041], wood, 12)
for y in (-.51, -.55, -.59, -.63):
    props.ring("Fiber lash", (0, y, .038), (.052, .052), rope, thickness=.012, plane="XZ")
tip = [(0, -.55, .039), (0, -.69, .051), (.018, -.86, .066), (.035, -1.03, .04)]
props.tube("Stinger spearhead", tip, [.044, .083, .039, .003], chitin, 8)
export_model("venom-spear")

props.start("ShellVest")
slate = props.material("Overlapping shell armor", (.11, .16, .11))
rim = props.material("Pale shell edges", (.25, .30, .17))
backing = props.palette["cloth"]
props.ell("Front leather backing", (0, -.38, .75), (.40, .15, .38), backing)
props.ell("Back leather backing", (0, .29, .76), (.38, .16, .36), backing)
for side in (-1, 1):
    x = .26*side
    props.tube("Shoulder strap", [(x, -.37, .95), (x, -.22, 1.13), (x, .13, 1.13),
                                 (x, .30, .94)], .049, backing)
for side in (-1, 1):
    for index in range(4):
        z = .50 + index*.15
        width = [.26, .35, .37, .32][index]
        y = side*(.425 if side < 0 else .37)
        props.ell("Layered armor plate", (0, y, z), (width, .11, .118), slate)
        props.tube("Polished armor lip", [(-width*.85, y+side*.051, z-.058),
                                         (0, y+side*.109, z-.075),
                                         (width*.85, y+side*.051, z-.058)], .017, rim)
export_model("shell-vest", scale=1)
