"""What everything is made of, from rock to ship: checks Data/resources.json, calculates with it and writes the tables of docs/resources.md.

python Tools/resources.py                  checks the data, and that the documents have the numbers of today
python Tools/resources.py write            writes the tables into the document, and the graphs in docs/components
python Tools/resources.py show drive_engine    what one component, ship or station needs, down to the rock

Data/bills.json says how many components a ship or station has; the test Mercator.Resources writes it (Tools/build.sh test Resources).
"""
import json
import math
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOCUMENT = ROOT / "docs" / "resources.md"
GRAPHS = ROOT / "docs" / "components"
YEAR_HOURS = 8766
FREE = {"O"}  # every rock is half oxygen, and it is left over when metal is made


def read(name):
    return json.loads((ROOT / "Data" / name).read_text(encoding="utf-8"))


class Resources:
    def __init__(self, data=None, catalogue=None, bills=None):
        self.data = data or read("resources.json")
        self.rules = self.data["rules"]
        self.rocks = {r["id"]: r for r in self.data["rocks"]}
        self.materials = {m["id"]: m for m in self.data["materials"]}
        self.parts = {p["id"]: p for p in self.data["parts"]}
        self.components = self.data["components"]
        self.goods = {g["id"]: g for g in self.data["goods"]}
        self.catalogue = {c["id"]: c for c in (catalogue or read("components.json"))["components"]}
        self.bills = {b["name"]: b for b in (bills or read("bills.json"))["bills"]}

    def problems(self):
        """Everything that is wrong with the data. Empty is good."""
        bad = []
        def whole(what, shares, known):
            if abs(sum(shares.values()) - 1) > 0.0011:
                bad.append(f"{what}: the shares are {sum(shares.values()):.4f}, not 1")
            bad.extend(f"{what}: nobody knows {k}" for k in shares if k not in known)
            bad.extend(f"{what}: {k} is not more than nothing" for k, v in shares.items() if v <= 0)
        elements = {e for r in self.rocks.values() for e in r["elements"]}
        for m in self.materials.values():
            whole(m["id"], m["elements"], elements)
            if m["least"] and m["kwh"] < m["least"]:
                bad.append(f"{m['id']}: less energy than physics allows")
            if m["least"] and m["today"] and m["kwh"] < (m["least"] + m["today"]) / 2 - 0.51:
                bad.append(f"{m['id']}: better than halfway between today and the limit")
            if m["sure"] not in "MPE":
                bad.append(f"{m['id']}: how sure is it?")
        for p in self.parts.values():
            whole(p["id"], p["made_of"], self.materials)
        for c, shares in self.components.items():
            whole(c, shares, {**self.parts, **self.materials})
        for m in self.materials.values():
            bad.extend(f"{m['id']}: nobody knows {k}" for k in m["from"] if k not in self.rocks and k not in self.materials)
        held = [k for g in self.goods.values() for k in g["holds"]]
        bad.extend(f"{k}: in {held.count(k)} goods, not in one" for k in [*self.materials, *self.parts] if held.count(k) != 1)
        for r in self.rocks.values():
            if sum(r["elements"].values()) > 1.001:
                bad.append(f"{r['id']}: more than the whole rock")
        bad.extend(f"{c}: no recipe" for c in self.catalogue if c not in self.components)
        bad.extend(f"{c}: a recipe for nothing" for c in self.components if c not in self.catalogue)
        used = {k for s in self.components.values() for k in s}
        bad.extend(f"{p}: no component needs it" for p in self.parts if p not in used)
        used |= {k for p in self.parts.values() for k in p["made_of"]}
        bad.extend(f"{m}: nothing needs it" for m in self.materials if m not in used and m != "deuterium")
        return bad

    # ---- from top to bottom. Everything in tons.

    def count(self, what):
        """How many of every component: a component itself, or all of a ship or station. The empty containers of a ship are part of it."""
        return {what: 1} if what in self.components else self.bills[what]["parts"]

    def mass(self, what):
        return sum(n * self.catalogue[c]["mass"] for c, n in self.count(what).items())

    def parts_of(self, what):
        need = defaultdict(float)
        for c, n in self.count(what).items():
            for k, share in self.components[c].items():
                need[k] += n * self.catalogue[c]["mass"] * share
        return dict(need)

    def materials_of(self, what):
        need = defaultdict(float)
        for k, tons in self.parts_of(what).items():
            for m, share in (self.parts[k]["made_of"] if k in self.parts else {k: 1}).items():
                need[m] += tons * share
        return dict(need)

    def goods_of(self, what):
        """The same as parts_of, with the few goods of the game."""
        need = defaultdict(float)
        for k, tons in self.parts_of(what).items():
            need[self.good(k)] += tons
        return dict(need)

    def good(self, k):
        return next(g["id"] for g in self.goods.values() if k in g["holds"])

    def recipe(self, good):
        """What 1 t of this good is made of, in other goods: the average of everything that ships and stations of today are built from."""
        need = defaultdict(float)
        for what in self.bills:
            for k, tons in self.parts_of(what).items():
                if k in self.parts and self.good(k) == good:
                    for m, share in self.parts[k]["made_of"].items():
                        need[self.good(m)] += tons * share
        return {m: tons / sum(need.values()) for m, tons in need.items()}

    def elements_of(self, what):
        need = defaultdict(float)
        for m, tons in self.materials_of(what).items():
            for e, share in self.materials[m]["elements"].items():
                need[e] += tons * share
        return dict(need)

    def rock_for(self, what, rock):
        """Tons of this rock for every single element, the largest first. All of them come out of the same tons, so only the first one counts. inf: it has none."""
        r, need = self.rocks[rock], {}
        for e, tons in self.elements_of(what).items():
            if e in FREE:
                continue
            share = r["elements"].get(e, 0)
            got = self.rules["recovered_rare"] if share < self.rules["rare_below"] else self.rules["recovered"]
            need[e] = tons / (share * got) if share else math.inf
        return sorted(need.items(), key=lambda n: -n[1])

    def energy(self, what, rock="metal"):
        """MWh to make it: breaking rock is a small part, materials, parts. Steel costs six times more where the iron is not metal yet."""
        kwh = 0
        for m, tons in self.materials_of(what).items():
            kwh += tons * (self.materials[m]["kwh"] if rock == "metal" else self.materials[m].get("hard", self.materials[m]["kwh"]))
        for k, tons in self.parts_of(what).items():
            kwh += tons * (self.parts[k]["kwh"] if k in self.parts else 0)
        return kwh

    def hours(self, what):
        return sum(tons * self.parts[k]["hours"] for k, tons in self.parts_of(what).items() if k in self.parts)

    # ---- running

    def deuterium_for(self, joule):
        return joule / self.rules["deuterium_joule_per_kg"]

    def flight(self, ship):
        """A journey with full tanks. Exhaust 50 km/s as in Flight.h: half the mass times its square is the energy of the jet."""
        water = self.bills[ship]["water"]
        burned = self.deuterium_for(0.5 * water * 1000 * 50_000 ** 2)
        inside = water * self.rules["deuterium_grams_per_ton_water"] / 1000 * self.rules["deuterium_recovered"]
        return {"water": water, "deuterium": burned, "inside": inside, "rock": water / (self.rocks["dark"]["water"] * self.rules["recovered"])}

    def journey(self, ship, km, load=1.0):
        """Hours and tons of water for a journey from rest to rest: half of the speed is gained, then the ship turns around and brakes. Full tanks allow 20 km/s in all, then it drifts.
        load: the part of its cargo that it carries. Only the water that is needed is on board. Engines of 40 kN and 50 km/s."""
        b, exhaust = self.bills[ship], 50_000.0
        flow = b["parts"]["drive_engine"] * 40_000 / exhaust  # kg/s
        arrives = (b["water"] / (math.exp(0.4) - 1) - self.mass(ship)) * load + self.mass(ship)  # tons, the factory fills the tanks for 20 km/s
        def burn(change):
            """Seconds, and metres of both burns, each changes the speed by half of it."""
            last = arrives * 1000
            middle, first = last * math.exp(change / 2 / exhaust), last * math.exp(change / exhaust)
            # way while the mass falls from a to b, beginning at rest: integral of exhaust * ln(a / m) dm / flow
            speeding = exhaust / flow * (first - middle - middle * math.log(first / middle))
            braking = change / 2 * (middle - last) / flow - exhaust / flow * (middle - last - last * math.log(middle / last))
            return (first - last) / flow, speeding + braking, (first - last) / 1000
        low, high = 0.0, 20_000.0
        for _ in range(60):
            half = (low + high) / 2
            low, high = (half, high) if burn(half)[1] < km * 1000 else (low, half)
        seconds, way, water = burn(low)
        drift = max(0.0, km * 1000 - way) / (low / 2)
        return (seconds + drift) / 3600, water

    def growth(self, station):
        """Can a station build a second one like itself? Tons in a year."""
        industry = sum(self.bills[station]["parts"].get(c, 0) * self.catalogue[c]["mass"] for c in ("refinery", "factory"))
        mass = self.mass(station)
        makes, wears = industry * self.rules["industry_makes_own_mass_per_year"], mass / self.rules["lifetime_years"]
        people = self.bills[station]["people"]
        # industry that is needed to double in so many years is itself counted in the mass already, as long as it is a small part of it
        return {"mass": mass, "people": people, "industry": industry, "makes": makes, "wears": wears, "left": makes - wears,
                "years": mass / (makes - wears) if makes > wears else math.inf,
                "hours": self.hours(station), "can_work": people * self.rules["workers"] * self.rules["hours_per_worker_year"],
                "fresh": wears * (1 - self.rules["recycled"]), "energy": self.energy(station, "dark"),
                "power": makes / mass * self.energy(station, "dark") / YEAR_HOURS, "spare": self.spare_power(station)}

    def spare_power(self, station):
        """MW that the reactors give and people and plants do not need. 5 MW from one reactor, as in Factory.h."""
        b, r = self.bills[station], self.rules
        return b["parts"]["reactor"] * r["reactor_megawatt"] - b["people"] * (r["kilowatts_per_person"] + r["kilowatts_lamps_per_person"] * b["food"]) / 1000

    def industry_for(self, station, years):
        """Times more industry than today, to double in so many years. The mass grows like interest, so growth is ln 2 / years."""
        g = self.growth(station)
        rate = math.log(2) / years + 1 / self.rules["lifetime_years"]
        other = g["mass"] - g["industry"]
        return other * rate / (self.rules["industry_makes_own_mass_per_year"] - rate) / g["industry"]

    # ---- the document

    def name(self, k):
        return (self.parts.get(k) or self.materials.get(k) or self.catalogue.get(k) or {"name": k})["name"]

    def tables(self):
        t = {}
        t["belt"] = table(["Rock", "Of the mass of the belt", "Types of asteroids", "Like these samples", "Water", "Iron", "Magnesium", "Silicon", "Carbon", "Aluminium", "Nickel"],
            [[r["name"], f"{r['belt']} %", r["types"], r["like"], percent(r["water"])] + [percent(r["elements"].get(e, 0)) for e in ("Fe", "Mg", "Si", "C", "Al", "Ni")] for r in self.rocks.values()])
        rare = ["S", "Ca", "Na", "Cr", "N", "P", "K", "Ti", "Zn", "Cl", "Cu", "Ga", "Ba", "Y", "Li", "Pt", "B"]
        t["elements"] = table(["In 1 t of rock"] + [r["name"] for r in self.rocks.values()],
            [[NAMES[e]] + [grams(r["elements"].get(e, 0)) for r in self.rocks.values()] for e in rare])
        t["materials"] = table(["Material", "How it is made", "For", "kWh for 1 kg: today", "limit of physics", "**in the game**", "Sure"],
            [[f"**{m['name']}**", m["made"], m["use"], number(m["today"]), number(m["least"]), f"**{number(m['kwh'])}**", m["sure"]] for m in self.materials.values()])
        t["parts"] = table(["Part", "What it is", "Made of", "kWh for 1 kg", "Work for 1 t"],
            [[f"**{p['name']}**", p["about"], self.mix(p["made_of"]), number(p["kwh"]), f"{p['hours']} h"] for p in self.parts.values()])
        t["components"] = table(["No.", "Component", "Mass", "Parts", "Energy", "Work"],
            [[c["number"], f"**{c['name']}**", f"{number(c['mass'])} t", self.mix(self.components[c["id"]]), f"{number(self.energy(c['id']))} MWh", f"{number(self.hours(c['id']))} h"]
             for c in sorted(self.catalogue.values(), key=lambda c: c["number"])])
        engine = "drive_engine"
        t["engine"] = table(["Part", "Mass", "Made of"], [[f"**{self.name(k)}**", f"{number(tons * 1000)} kg", self.mix(self.parts[k]["made_of"])] for k, tons in most(self.parts_of(engine))]) \
            + "\n\n" + table(["Basic material", "Mass"], [[self.name(m), f"{number(tons * 1000)} kg"] for m, tons in most(self.materials_of(engine))])
        t["rock_engine"] = self.rock_table(engine)
        t["rock_hauler"] = self.rock_table("Hauler")
        t["bills"] = table(["", "Mass", "Steel", "Plastics", "Aluminium", "Magnesium", "Carbon fibre", "Other", "Energy to build", "Work"], [self.bill_row(b) for b in self.bills])
        t["flight"] = table(["Full tanks", "Water", "Dark rock for it", "Deuterium that is burned", "Deuterium that is in this water"],
            [[s] + [f"{number(f['water'])} t", f"{number(f['rock'])} t", f"{f['deuterium']:.1f} kg", f"{f['inside']:.1f} kg"] for s, b in self.bills.items() if not b["station"] for f in [self.flight(s)]])
        stations = [s for s, b in self.bills.items() if b["station"]]
        t["journeys"] = table(["A hauler flies", "Full: time", "Water", "Empty: time", "Water"], [[f"{km:,} km, {to}"] + [x for load in (1, 0) for h, w in [self.journey("Hauler", km, load)] for x in (f"{number(h)} hours", f"{number(w)} t")]
            for km, to in ((10_000, "to the next station"), (100_000, "half across the group"), (190_000, "from edge to edge"), (270_000, "from corner to corner"))])
        t["running"] = table(["What", "Uses", "Gives"], self.running())
        t["growth"] = table(["", *stations], [[label] + [show(self.growth(s)) for s in stations] for label, show in (
            ("People", lambda g: number(g["people"])), ("Mass without water and goods", lambda g: f"{number(g['mass'])} t"), ("for every person", lambda g: f"{number(g['mass'] / g['people'])} t"),
            ("Its refineries and factories", lambda g: f"{number(g['industry'])} t"), ("They make in a year", lambda g: f"{number(g['makes'])} t"), ("Wears out in a year", lambda g: f"{number(g['wears'])} t"),
            ("New material for it, the rest is used again", lambda g: f"{number(g['fresh'])} t"), ("Power that this industry needs", lambda g: f"{number(g['power'])} MW"), ("Power that is left over today", lambda g: f"{number(g['spare'])} MW"),
            ("**Left to grow**", lambda g: f"**{number(g['left'])} t**"), ("**Years to build a second one**", lambda g: "**never**" if math.isinf(g["years"]) else f"**{number(g['years'])}**"),
            ("Energy to build it", lambda g: f"{number(g['energy'] / 1000)} GWh"), ("Work to build it", lambda g: f"{number(g['hours'])} h"), ("Work that its people can do in a year", lambda g: f"{number(g['can_work'])} h"))])
        t["industry"] = table(["Double in", *stations], [[f"{y} years"] + [f"{self.industry_for(s, y):.1f} times" for s in stations] for y in (70, 35, 20, 10)])
        t["graph"] = self.graph("drive_engine")
        t["game_graph"] = self.game_graph()
        made = [g for g in self.goods if self.recipe(g)]
        t["goods"] = table(["Good", "What is in it", "1 t is made of"], [[f"**{g['name']}**", g["about"], ", ".join(f"{self.goods[m]['name'].lower()} {percent(s)}" for m, s in most(self.recipe(g["id"]))) or "rock"] for g in self.goods.values()])
        shown = ["drive_engine", "reactor", "greenhouse", "quarters", "beam", "Hauler", "Halden"]
        t["game_components"] = table(["To build"] + [self.goods[g]["name"] for g in made] + ["Water and nitrogen"],
            [[self.catalogue[w]["name"] if w in self.catalogue else w] + [f"{number(self.goods_of(w).get(g, 0))} t" for g in made] + [f"{number(sum(v for k, v in self.goods_of(w).items() if k not in made))} t"] for w in shown])
        return t

    def running(self):
        r = self.rules
        reactor = self.deuterium_for(r["reactor_megawatt"] * 1e6 / r["reactor_efficiency"] * YEAR_HOURS * 3600)
        return [
            ["**One person**, for a day", f"{r['oxygen_kg_per_day']} kg oxygen, {number(r['food_kg_per_day'])} kg food ({r['food_dry_kg_per_day']} kg without its water), {r['water_kg_per_day']} kg water, {number(r['kilowatts_per_person'])} kW", f"{r['carbon_dioxide_kg_per_day']} kg carbon dioxide, {number(r['water_kg_per_day'] * r['water_recycled'])} kg of the water again, work"],
            ["**Greenhouse**, for a day", f"{number(r['people_per_greenhouse'] * r['kilowatts_lamps_per_person'])} kW for lamps, {number(r['people_per_greenhouse'] * r['carbon_dioxide_kg_per_day'])} kg carbon dioxide, water and plant food that come back", f"food and oxygen for {r['people_per_greenhouse']} people"],
            ["**Reactor**, for a year", f"{reactor:.1f} kg deuterium", f"{r['reactor_megawatt']} MW electricity, {number(r['reactor_megawatt'] / r['reactor_efficiency'] - r['reactor_megawatt'])} MW heat for the radiators"],
            ["**Drive engine**, for a second", f"0.8 kg water, {number(self.deuterium_for(r['engine_kilowatts'] * 1000) * 1e6)} mg deuterium", "40 kN push"],
            ["**Thruster**, for a second", f"{r['thruster_kg_per_second']} kg of hydrogen and oxygen", "100 kN push"],
            ["**Cargo tug**, for a container", f"{number(r['tug_gas_tons_per_container'] * 1000)} kg of hydrogen and oxygen, which is {number(r['tug_gas_tons_per_container'] * self.gas())} MWh to split the water", "a container on the other side"],
            ["**Splitting 1 t of water**", f"{number(self.gas())} MWh", "889 kg oxygen, 111 kg hydrogen"],
        ]

    def gas(self):
        return self.materials["water"]["elements"]["H"] * self.materials["hydrogen"]["kwh"]

    def bill_row(self, what):
        m = self.materials_of(what)
        main = ("steel", "plastics", "aluminium", "magnesium", "carbon_fibre")
        return [what, f"{number(self.mass(what))} t"] + [f"{number(m[k])} t" for k in main] + [f"{number(sum(v for k, v in m.items() if k not in main))} t", f"{number(self.energy(what, 'dark') / 1000)} GWh", f"{number(self.hours(what))} h"]

    def rock_table(self, what, rows=6):
        rocks = list(self.rocks)
        columns = [self.rock_for(what, r) for r in rocks]
        def cell(c, i):
            return "" if i >= len(c) else f"{NAMES[c[i][0]]}: " + ("**not there**" if math.isinf(c[i][1]) else f"{number(c[i][1])} t")
        return table(["Needs most of this rock for"] + [self.rocks[r]["name"] for r in rocks], [[f"{i + 1}."] + [cell(c, i) for c in columns] for i in range(rows)])

    def mix(self, shares):
        return ", ".join(f"{self.name(k).lower() if k != 'superconductor' else 'superconductor'} {percent(v)}" for k, v in most(shares))

    def graph(self, component):
        """What one component is made of, back to the rock, and dotted what it needs to run. Less than a tenth of a part is left out, or nobody could read it."""
        lines, seen = ["```mermaid", "flowchart LR"], set()
        def back(m):
            if m in seen:
                return
            seen.add(m)
            if m in self.rocks:
                lines.append(f'  {m}(["{self.rocks[m]["name"]}"])')
                return
            lines.append(f'  {m}["{self.name(m)}"]')
            for k in self.materials[m]["from"]:
                back(k)
                lines.append(f"  {k} --> {m}")
        lines.append(f'  it{{{{"{self.name(component)}"}}}}')
        for p, tons in most(self.parts_of(component)):
            if p not in self.parts:
                back(p)
            else:
                lines.append(f'  p_{p}("{self.name(p)}")')
                for m, share in most(self.parts[p]["made_of"]):
                    if share >= 0.10 or m == "superconductor":
                        back(m)
                        lines.append(f"  {m} --> p_{p}")
            lines.append(f"  {p if p not in self.parts else 'p_' + p} -- \"{number(tons * 1000)} kg\" --> it")
        for line in self.catalogue[component].get("needs", "").split():
            lines.append(f'  run_{line}[/"{RUNNING[line]}"/] -.-> it')
        return "\n".join(lines + ["```"])

    def game_graph(self):
        """Everything in one picture, with the few goods of the game."""
        lines = ["```mermaid", "flowchart LR"]
        lines.extend(f'  rock_{r["id"]}(["{r["name"]}"])' for r in self.rocks.values() if r["id"] != "stone")
        lines.extend(f'  {g["id"]}["{g["name"]}"]' for g in self.goods.values())
        lines += ['  plants("Greenhouses")', '  food["Food"]', '  people(("People"))', '  ships{{"Ships"}}', '  stations{{"Stations"}}']
        ways = []
        for g in self.goods.values():
            for m in g["holds"]:
                for k in self.materials.get(m, {"from": []})["from"]:
                    if k in self.rocks:
                        ways.append((f"rock_{k}", g["id"]))
            ways.extend((m, g["id"]) for m, share in self.recipe(g["id"]).items() if share >= 0.01 or m == "rare")
        ways.append(("water", "plastics"))  # its hydrogen
        ways.extend((g, to) for g in ("structure", "machines", "electronics") for to in ("ships", "stations"))
        lines.extend(f"  {a} --> {b}" for a, b in dict.fromkeys(ways) if a != b)
        lines += ["  plant_food --> plants", "  water --> plants", "  plants --> food", "  food --> people", "  water --> people", '  water -. "to fly" .-> ships', '  people -. "work" .-> stations']
        return "\n".join(lines + ["```"])

    def graphs(self):
        """docs/components: a small document with a graph for every component, and a list of them. Name of the file and its text."""
        note = "Written by `python Tools/resources.py write` from `Data/resources.json`, do not change it by hand."
        files, rows = {}, []
        for c in sorted(self.catalogue.values(), key=lambda c: c["number"]):
            file = f"{c['number']:02d}-{c['id'].replace('_', '-')}.md"
            rows.append([c["number"], f"[{c['name']}]({file})", f"{number(c['mass'])} t", f"{number(self.energy(c['id']))} MWh", f"{number(self.hours(c['id']))} h"])
            files[file] = "\n".join([f"# {c['name']}", "", c.get("about", ""), "", f"No. {c['number']}, {number(c['mass'])} t. To build it takes {number(self.energy(c['id']))} MWh and {number(self.hours(c['id']))} hours of work.", "",
                self.graph(c["id"]), "", "Dotted is what it needs to run. Materials that are less than a tenth of a part are left out.", "", "[All components](README.md), [what everything is made of](../resources.md)", "", note, ""])
        files["README.md"] = "\n".join(["# What every component is made of", "", "Every component has a graph: rock, basic materials, parts, the component. [resources.md](../resources.md) explains it.",
            "Steel can also be made from dark rock, for six times more energy.", "", table(["No.", "Component", "Mass", "Energy to build", "Work"], rows), "", note, ""])
        return files


RUNNING = {"power": "Power", "water": "Water", "air": "Air", "fuel": "Deuterium", "gas": "Hydrogen and oxygen", "cooling": "Cooling"}
NAMES = {"H": "hydrogen (from water)", "C": "carbon", "N": "nitrogen", "O": "oxygen", "Na": "sodium", "Mg": "magnesium", "Al": "aluminium", "Si": "silicon", "P": "phosphorus", "S": "sulfur", "K": "potassium", "Ca": "calcium",
         "Ti": "titanium", "Cr": "chromium", "Mn": "manganese", "Fe": "iron", "Co": "cobalt", "Ni": "nickel", "Cu": "copper", "Zn": "zinc", "Ga": "gallium", "Y": "yttrium", "Ba": "barium", "Pt": "platinum", "Li": "lithium", "B": "boron", "Cl": "chlorine"}


def most(shares):
    return sorted(shares.items(), key=lambda s: -s[1])


def number(n):
    """Two or three digits that mean something: 12345 becomes 12,300."""
    if n is None:
        return "?"
    if math.isinf(n):
        return "no end of"
    if n == 0:
        return "0"
    digits = 2 - math.floor(math.log10(abs(n)))
    n = round(n, digits)
    return f"{n:,.0f}" if digits <= 0 or n == int(n) else f"{n:.{digits}f}".rstrip("0").rstrip(".")


def percent(share):
    return "-" if not share else f"{number(round(share * 100, 4))} %" if share >= 0.001 else f"{share * 100:.2g} %"


def grams(share):
    return "-" if not share else f"{number(share * 1000)} kg" if share >= 0.001 else f"{number(share * 1e6)} g"


def table(head, rows):
    return "\n".join("| " + " | ".join(str(c) for c in row) + " |" for row in [head, ["---"] * len(head), *rows])


def fill(text, tables):
    """Puts every table between its two marks. A mark without a table, or a table without a mark, is an error."""
    marks = re.findall(r"<!-- table (\w+) -->", text)
    if sorted(marks) != sorted(tables):
        raise ValueError(f"marks and tables differ: {sorted(set(marks) ^ set(tables))}")
    return re.sub(r"(<!-- table (\w+) -->\n).*?(<!-- end -->)", lambda m: m[1] + tables[m[2]] + "\n" + m[3], text, flags=re.S)


def main(words):
    sys.stdout.reconfigure(encoding="utf-8")
    r = Resources()
    bad = r.problems()
    for b in bad:
        print("PROBLEM", b)
    if words[:1] == ["show"]:
        for what in words[1:]:
            print(f"{what}: {number(r.mass(what))} t, {number(r.energy(what))} MWh, {number(r.hours(what))} hours of work")
            for title, need in (("parts", r.parts_of(what)), ("materials", r.materials_of(what))):
                print(f"  {title}: " + ", ".join(f"{r.name(k)} {number(v * 1000)} kg" for k, v in most(need)))
            for rock in r.rocks:
                print(f"  {rock}: " + ", ".join(f"{NAMES[e]} {number(t)} t" for e, t in r.rock_for(what, rock)[:4]))
        return bool(bad)
    old = DOCUMENT.read_text(encoding="utf-8")
    new = fill(old, r.tables())
    drawn = {f.name: f.read_text(encoding="utf-8") for f in GRAPHS.glob("*.md")}
    if words[:1] == ["write"]:
        GRAPHS.mkdir(exist_ok=True)
        for file in drawn.keys() - r.graphs().keys():  # of a component that has another name now
            (GRAPHS / file).unlink()
        for file, text in r.graphs().items():
            (GRAPHS / file).write_text(text, encoding="utf-8", newline="\n")
        DOCUMENT.write_text(new, encoding="utf-8", newline="\n")
        print("WRITTEN", DOCUMENT.relative_to(ROOT))
    elif new != old or drawn != r.graphs():
        print("PROBLEM the tables of the document are old: python Tools/resources.py write")
        bad.append("old")
    if not bad:
        print(f"RESOURCES fit: {len(r.rocks)} rocks, {len(r.materials)} materials, {len(r.parts)} parts, {len(r.components)} components")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
