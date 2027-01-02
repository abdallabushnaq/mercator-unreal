"""python Tools/make_voices_test.py: the comparison of wanted and heard words, the choice of a take, and whether the lists fit together."""
from make_voices import GOOD, MOODS, alike, aloud, best_of, load, numbers, words

assert words("Mass 2050 tons.") == words("mass two zero five zero tonnes")
assert alike("You have dock one. Contact lane one.", "You have dock 1, contact lane 1.") == 1
assert alike("You have dock one. Contact lane one.", "You have dock two. Contact lane two.") < GOOD
assert alike("Main drive is off.", "Main drive is off. Main drive is off. Off.") < GOOD
assert words("We're four one, uh, out. Main drive's off.") == words("We are 41 out. Main drive is off.")
assert aloud("Lane one, Hauler Heron here. 2910 tons.") == "Lane one, Hauler, Heron here. two nine one zero tons."
assert numbers("Dock one's free, 240 metres.") == numbers("Dock once free, two four zero meters.") == ["one", "two", "four", "zero"]
assert best_of([(1.0, False, 3.0, "a wrong number"), (0.9, True, 2.0, "stiff"), (0.9, True, 3.0, "lively"), (0.9, True, 9.0, "sings")])[3] == "lively"
assert best_of([(1.0, False, 3.0, "")]) is None
assert words("sixty-four containers, 41 kilometres, twenty") == words("64 containers, forty-one kilometers, 20")
assert numbers("You're cleared to dock two, the arm") == numbers("You're cleared to dock too, the arm") == ["two"]
assert numbers("sixty-four") != numbers("46")
assert words("two thousand nine hundred tons, channel fourteen") == words("2,900 tons, channel 14")
assert words("Hello Held In, holler Heron here.") == words("Hello Halden, Hauler Heron here.") == words("Hello Holden, hauler heron here")
assert words("three thousand tons") == words("3000 tons") and words("Dock four.") == words("Doc for.")
assert words("Is there a dock for us?") == ["is", "there", "a", "dock", "for", "us"]
for c in load("Data", "radio.json")["calls"]:
    assert len(c["moods"]) == len(c["says"]) and set(c["moods"]) <= set(MOODS), c["id"]
data = load("Data", "people.json")
assert set(data["cast"].values()) <= {p["id"] for p in data["people"]}
assert {p["mood"] for p in data["people"]} <= set(MOODS) - {"loud"}
assert words("six hundred tons") == words("600 tons")
assert len(set(data["cast"].values())) == len(data["cast"]), "somebody speaks for two"
print("TEST make_voices is fine")
