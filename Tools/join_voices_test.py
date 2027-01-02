"""python Tools/join_voices_test.py: the rules of Data/sentences.md, what a speaker needs and what is missing, and the choice of a take."""
import random
import re

import join_voices as j
import make_voices as v
import numpy

VALUES = {"me", "short", "ship", "station", "dock", "channel", "distance", "count", "good", "mass"}
MUST = {"GiveDock": "{dock}", "TakeDock": "{dock}", "ComeIn": "cleared", "ComesIn": "Cleared", "MayLeave": "approved|permission", "ReadyForArm": "approved|Approved", "MayDrive": "approved|permission",
        "LaneBack": "wo four zero", "LaneFree": "{dock}", "Goodbye": "onfirming", "DriveOff": "{mass}", "AskLeave": "{mass}"}
for call, lines in j.sentences().items():
    assert any(not when for when, _ in lines), call + " has no sentence for every time"
    assert len({str(l) for l in lines}) == len(lines), call
    for when, parts in lines:
        said = " ".join(parts)
        assert not when or when in j.CONDITIONS or call == "Hesitations", when
        for k, p in enumerate(parts):
            value = re.findall(r"\{(\w+)\}", p)
            assert set(value) <= VALUES and len(value) <= 1, p
            assert len(p.replace("{me}", "Hauler Heron").replace("{ship}", "Hauler Heron").split()) >= 2, "a single word: " + p
            assert p[-1] in ".,!?:" or "{" in parts[k + 1], "only a number may follow without a sign: " + said
        assert "{count}" not in said or when in {"loaded", "half", "full", "mostly"}, said  # nobody has no containers on board
        assert re.search(MUST.get(call, ""), said), call + ": " + said
        assert call != "TakeDock" or "{short}" not in said and "{me}" not in said, "the ship calls the lane directly after this and says its name there: " + said
        assert call not in ("GiveDock", "TakeDock") or "{channel}" in said, said

assert [j.spell(n) for n in (7, 14, 20, 41, 600, 1000, 2300)] == ["seven", "fourteen", "twenty", "forty-one", "six hundred", "one thousand", "two thousand three hundred"]
assert j.masses(4, 770, 1100) == [600, 700, 800, 900, 1000, 1100] and 3100 not in j.masses(64, 4930, 7020)
assert j.fill("{count} containers on board.", {"count": 1}) == "One container on board."

cast, ships, ports = j.world()
assert len({j.channel(p, d) for p, docks in ports.items() for d in range(1, docks + 1)}) == sum(ports.values())

assert all(j.channel(w["port"], w["dock"]) == w["channel"] for w in v.load("Saved", "Voices", "visits.json")), "the game has other channels"

# what is missing: everything, nothing, a new ship, another load, another direction
full = j.Visit("Hauler Heron", "Halden", 1, [20], [2100], [41], [])
lane = "Halden, lane one"
person, all_of = j.missing(lane, {}, [full])
have = {(person["id"], j.key(t)): {"how": v.MOODS[person["mood"]]} for t in all_of}
assert all_of and j.missing(lane, have, [full])[1] == []
new = j.missing(lane, have, [full, full._replace(ship="Hauler Dunlin")])[1]
assert new and all("Dunlin" in t for t in new), new
assert j.missing(lane, have, [full._replace(tons=[2100, 1600])])[1] == ["One thousand six hundred tons, got it."]
have[person["id"], j.key(all_of[0])]["how"] = "another"
assert j.missing(lane, have, [full])[1] == [all_of[0]]
said = j.needs("Hauler Heron", [full])
assert "we're empty this time" not in said and "we're empty this time" in j.needs("Hauler Heron", [full._replace(counts=[0])])
assert "two thousand one hundred tons" in said and not any("food" in t for t in said)
real = j.world
j.world = lambda: (cast, ships, {**ports, "Nowhere": 2})
assert {"Nowhere Control", "Nowhere, lane two"} <= set(j.voiceless())
j.world = real

# everything that can be said is in what is needed: for the visits of today, and for any ship, dock and load
for visits in (j.today(), j.everywhere()):
    visits = [x for x in visits if j.speaker("Got", x) in cast]
    needed = {who: j.needs(who, visits) for who in cast}
    for seed in range(1500):
        chance = random.Random(seed)
        x = chance.choice(visits)
        for who, parts in j.visit(x.ship, x.port, x.dock, chance.choice(x.counts), chance.choice(x.tons), chance, chance.randrange(24), x.goods and [chance.choice(x.goods)]):
            for p in parts:
                assert j.key(p) in needed[who], (who, p)

talk = numpy.concatenate([numpy.zeros(8000), numpy.ones(8000), numpy.zeros(3200), numpy.ones(8000), numpy.zeros(8000)])
assert 0.18 <= j.gap(talk, 16000) <= 0.21
assert j.cuts([(0.5, 0.6), (1.5, 2.1)], 2.5, "Now a coffee would be nice, Heron.") == [[1.525, 2.075]]
assert j.cuts([(0.5, 0.6), (1.5, 2.1)], 4, "We're docked. Everything is fine.") == [[1.6, 2.0]]
assert j.cuts([(0.5, 1.1)], 2, "Ehm, let me see.") == []
tone = numpy.sign(numpy.sin(numpy.arange(16000) * 2 * numpy.pi * 120 / 16000))
assert j.fullness(tone, 16000) > 0.8 and j.fullness(numpy.random.default_rng(1).normal(size=16000), 16000) < 0.3
take = lambda seconds, gap, numbers=True, right=1, voice=0.6: j.Take(right, numbers, 3, seconds, gap, voice, "")
text = "Hauler Heron here."  # usual are 1.4 seconds
assert j.steady([take(1.4, .4), take(1.5, .05), take(2.6, .05), take(1.4, 0, False)], text, 1) == (take(1.5, .05), True)
assert j.steady([take(1.4, 0, False)], text, 1) == (None, False)
assert not j.steady([take(1.4, .5)], text, 1)[1]
assert j.steady([take(1.4, 0, voice=.3), take(1.5, 0)], text, 1, 0.6) == (take(1.5, 0), True) and not j.steady([take(1.4, 0, voice=.3)], text, 1, 0.6)[1]  # whispered
assert j.steady([take(2.6, .5)], "Ehm, let me see.", 1)[1] and not j.steady([take(2.6, .5)], text, 1)[1]
assert j.plain("<sigh> Docked at last.") == "Docked at last." and j.hesitates("<Uhm> okay.") and j.steady([take(3, .5, voice=.3)], "<sigh> Docked at last.", 1, .7)[1]
assert all(m in ("Uhm", "sigh") for m in re.findall(r"<(\w+)>", str(j.sentences())))
print("TEST join_voices is fine")
