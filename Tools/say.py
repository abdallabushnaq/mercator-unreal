"""Makes a written sentence into what one person says at this moment: with a hesitation here and there, or none.

Places in a sentence:   ~  here somebody may hesitate, before something that has to be looked up
                        ^  at the beginning: here somebody may begin with "ehm"
Never put one into a permission. Habits of a person, from Data/people.json:
    "fills": ["em", "uh"]   the sounds that belong to the accent, the first one most often
    "often": 0.25           how many of the places get one; this belongs to the person, not to the accent
"""
import re

PLACE = re.compile(r"\s*([~^])\s*")
STARTS = ["Ehm,", "Uh,"]


class Speaker:
    """Somebody who talks. Remembers the last call, so that no two calls in a row have a hesitation."""
    def __init__(self, person, chance):
        self.person, self.chance, self.last = person, chance, False

    def say(self, text):
        places = [m.start(1) for m in PLACE.finditer(text)]
        chosen = None
        if places and not self.last and self.chance.random() < 1 - (1 - self.person.get("often", 0.15)) ** len(places):
            chosen = self.chance.choice(places)  # one for every call at most
        self.last = chosen is not None
        said = PLACE.sub(lambda m: self.sound(m.group(1)) if m.start(1) == chosen else " ", text)
        return re.sub(r"\s+([,.!?])", r"\1", re.sub(r"([,.]),", r"\1", re.sub(r"\s+", " ", said))).strip()

    def sound(self, place):
        if place == "^":
            return " %s " % self.chance.choice(STARTS)
        if self.chance.random() < 0.35:
            return "... "  # only a pause
        fills = self.person.get("fills", ["uh", "um"])
        return ", %s, " % (fills[0] if self.chance.random() < 0.6 else self.chance.choice(fills))


def plain(text):
    """Without places: for the screen, and for a comparison of what one should hear."""
    return PLACE.sub(" ", text).strip()
