"""python Tools/say_test.py"""
import json
import os
import random

from say import Speaker, plain

CALL = "^ Lane one, Heron here. Our mass is ~ two zero five zero tons."
assert plain(CALL) == "Lane one, Heron here. Our mass is two zero five zero tons."
counts = {}
for often in (0.0, 0.15, 0.5):
    s = Speaker({"fills": ["em"], "often": often}, random.Random(1))
    said = [s.say(CALL) for _ in range(4000)]
    with_it = [t != plain(CALL) for t in said]
    counts[often] = sum(with_it) / len(said)
    assert not any(a and b for a, b in zip(with_it, with_it[1:])), "two calls in a row"
    for t in said:
        assert "~" not in t and "^" not in t and "  " not in t and ",," not in t and " ," not in t, t
        assert sum(t.count(x) for x in ("em,", "...", "[")) <= 1, t
    if often:
        assert "Our mass is, em, two zero" in " ".join(said) and "Our mass is... two zero" in " ".join(said), set(said)
assert counts[0.0] == 0 < counts[0.15] < counts[0.5], counts
assert Speaker({"often": 1.0}, random.Random(2)).say("You are cleared to dock one.") == "You are cleared to dock one."
with open(os.path.join(os.path.dirname(__file__), "..", "Data", "people.json"), encoding="utf-8") as f:
    for p in json.load(f)["people"]:
        assert p["fills"] and 0 <= p["often"] <= 0.5, p
print("TEST say is fine:", {k: "%.0f %%" % (v * 100) for k, v in counts.items()}, "of the calls have one")
