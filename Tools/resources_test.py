"""python Tools/resources_test.py: the chain from rock to ship loses nothing and invents nothing, and the document has the numbers of today."""
import copy
import math

import resources as R

r = R.Resources()
assert r.problems() == [], r.problems()

# no mass from nowhere: on every step of the chain it is the same
for what in [*r.components, *r.bills]:
    tons = r.mass(what)
    for step in (r.parts_of(what), r.materials_of(what), r.elements_of(what)):
        assert abs(sum(step.values()) - tons) < 0.004 * tons, (what, tons, sum(step.values()))
hauler = r.bills["Hauler"]["parts"]
assert abs(sum(r.materials_of(c)["steel"] * n for c, n in hauler.items() if "steel" in r.materials_of(c)) - r.materials_of("Hauler")["steel"]) < 0.01, "a ship is the sum of its components"

assert set(r.goods_of("Hauler")) == {"structure", "machines", "electronics"}, "three goods build a ship"
for g in ("structure", "machines", "electronics"):
    assert abs(sum(r.recipe(g).values()) - 1) < 1e-9
for c in r.components:
    lines = r.graph(c).splitlines()
    ends = {w for l in lines if "-->" in l or "-.->" in l for w in (l.split()[0].split("[")[0], l.split()[-1])}
    known = {l.split("(")[0].split("[")[0].split("{")[0].strip() for l in lines[2:] if "-->" not in l}
    assert ends <= known, (c, ends - known)
    assert not {"oxygen", "nitrogen"} & known or c in ("air_tank", "cargo_tug"), c + " shows what it is not made of"

boxes = [l.split("(")[0].split("[")[0].split("{")[0].strip() for l in r.game_graph().splitlines()[2:-1] if "-->" not in l and "-." not in l]
assert len(boxes) == len(set(boxes)), "two things with one name would be one box"

# rock: dark rock has everything, metal rock has no water, and the first line is the largest
for what in r.components:
    need = r.rock_for(what, "dark")
    assert all(math.isfinite(t) for _, t in need), what
    assert need == sorted(need, key=lambda n: -n[1])
assert math.isinf(r.rock_for("water_tank", "metal")[0][1])
assert r.energy("beam", "dark") > r.energy("beam", "metal"), "steel is cheaper where iron is metal"
assert r.rock_for("drive_engine", "dark")[0][1] > r.mass("drive_engine")

cell = r.parts["battery_cell"]["made_of"]
used = 500 / (1274 * r.components["battery"]["battery_cell"] * (cell["sodium"] + cell["sulfur"]))
assert used < 0.85, f"a battery would need {used:.0%} of what is possible in theory"

# running: the same numbers as in COMPONENTS.md
f = r.flight("Hauler")
assert abs(r.deuterium_for(12e9 * 27.2 * 3600) - 3.4) < 0.1, "a hauler burns 3.4 kg of deuterium"
assert f["deuterium"] < f["inside"], "its water has enough of it"

hours, water = r.journey("Hauler", 1_000_000)
assert abs(hours / 24 - 1.7) < 0.1 and abs(water - r.bills["Hauler"]["water"]) < 1, "a long journey takes as long as in COMPONENTS.md, and all water"
mass, push = 1950e3, 12 * 40e3  # a short one is almost as if the ship did not get lighter: way = push / mass * time^2 / 4
assert abs(r.journey("Hauler", 1000)[0] * 3600 / math.sqrt(4 * 1e6 * mass / push) - 1) < 0.03
times = [r.journey("Hauler", km) for km in (1000, 10_000, 100_000, 1_000_000, 2_000_000)]
assert times == sorted(times) and r.journey("Hauler", 10_000, 0) < times[1]

# growth: with enough industry a station doubles in time
g = r.growth("Halden")
assert abs(g["makes"] - g["wears"] - g["left"]) < 1e-9
for years in (20, 70):
    more = copy.deepcopy(r.bills["Halden"])
    times = r.industry_for("Halden", years)
    industry = g["industry"] * times
    mass = g["mass"] - g["industry"] + industry
    assert abs((industry - mass / r.rules["lifetime_years"]) / mass - math.log(2) / years) < 1e-9
assert r.industry_for("Halden", 20) > r.industry_for("Halden", 70)

# faults are found
def broken(change):
    data = copy.deepcopy(r.data)
    change(data)
    return R.Resources(data).problems()
def more(d): d["components"]["beam"]["frame"] += 0.1
def unknown(d): d["components"]["beam"]["magic"] = d["components"]["beam"].pop("frame")
def gone(d): del d["components"]["beam"]
def magic(d): next(m for m in d["materials"] if m["id"] == "aluminium")["kwh"] = 5
for change, word in ((more, "not 1"), (unknown, "nobody knows"), (gone, "no recipe"), (magic, "physics")):
    assert any(word in p for p in broken(change)), word

# the document
assert R.number(12345) == "12,300" and R.number(0.5) == "0.5" and R.number(1.234) == "1.23" and R.number(100) == "100" and R.number(0) == "0"
assert {f.name: f.read_text(encoding="utf-8") for f in R.GRAPHS.glob("*.md")} == r.graphs(), "old graphs: python Tools/resources.py write"
text = R.DOCUMENT.read_text(encoding="utf-8")
assert R.fill(text, r.tables()) == text, "old tables: python Tools/resources.py write"
try:
    R.fill("<!-- table nobody -->\n<!-- end -->", {})
    assert False, "a mark without a table"
except ValueError:
    pass
print("RESOURCES test passed")
