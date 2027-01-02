"""Sentences on the radio that are joined from parts: Data/sentences.md. Every part is recorded once for a speaker, alone, and used in every sentence that has it.

python Tools/join_voices.py missing                    what every speaker still needs, and who has no voice yet. Needs no graphics card
Tools/build.sh voices parts                            records all that is missing, for everybody. HOURS=3 in front of it: stops after 3 hours
Tools/build.sh voices parts "Hauler Heron" "Halden, lane one"    only for these
Tools/build.sh voices talk "Hauler Heron" Halden 1 20 2100  a whole visit at dock 1 with 20 containers and 2100 tons, to listen to: Saved/Voices/talk.wav

What is needed is calculated every time from Data/sentences.md, the speakers in Data/people.json and the visits of the game: which ship comes to which dock with which load, as the test Talk saw it. So after a new
ship, station, route or sentence: Tools/build.sh test Talk, then "voices parts" again: it finds and records only what is not there. It saves after every few parts and can be stopped at any time.
Recordings belong to a person: Voices/Parts/PERSON/*.ogg, listed in Data/parts.json.
"""
import collections
import json
import math
import os
import random
import re
import statistics
import sys
import time

import make_voices as v

LIST = os.path.join(v.ROOT, "Data", "parts.json")
CONDITIONS = {"empty", "loaded", "half", "full", "mostly", "morning", "afternoon", "evening"}
STATION = {"GiveDock", "LaneAnswers", "ComeIn", "Got", "Locked", "MayLeave", "Free", "MayDrive", "Goodbye"}  # said by the station, all others by the ship
HESITATE = {"AskDock", "GiveDock", "DriveOff", "AskLeave"}  # somebody has to look a number up
# containers, and tons of a full ship when it arrives and when it leaves with full tanks, as the test Talk measures them
TYPES = {"Courier": (4, 770, 1100), "Hauler": (20, 2050, 2910), "Passenger ship": (4, 1190, 1690), "Heavy hauler": (64, 4930, 7020)}
FIRST, MORE, SAVE = 3, 6, 12  # takes of a part, takes when none of them is good, and parts until the list is saved
GAPS = {",": (0.03, 0.08), "": (0.0, 0.03)}  # seconds after a comma, and after nothing: a number follows
STOP = (0.16, 0.26)
SMALL = "zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split()
TENS = "twenty thirty forty fifty sixty seventy eighty ninety".split()


def spell(n):
    """2300 is two thousand three hundred. Up to 9999, above 99 only whole hundreds."""
    if n < 20:
        return SMALL[n]
    if n < 100:
        return TENS[n // 10 - 2] + ("-" + SMALL[n % 10] if n % 10 else "")
    return " ".join(([SMALL[n // 1000] + " thousand"] if n >= 1000 else []) + ([SMALL[n // 100 % 10] + " hundred"] if n // 100 % 10 else []))


def sentences():
    """Data/sentences.md: call -> list of condition or "", and parts. Hesitations is one of them: those before a number, and those at the beginning have the condition "first"."""
    calls = {}
    with open(os.path.join(v.ROOT, "Data", "sentences.md"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("## "):
                name = line[3:].strip().split(":")[0]
                now, first = calls.setdefault(name, []), ""
            elif line.startswith("At the beginning"):
                first = "first"
            elif line.startswith("- ") and calls:
                when, text = re.fullmatch(r"(?:\[(\w+)\] )?(.*)", line[2:].strip()).groups()
                now.append((when or first, [p.strip() for p in text.split("|")]))
    return {c: lines for c, lines in calls.items() if lines}


def rounded(tons):
    """As the ship says it: to 100 tons, from 3000 on to 500."""
    step = 100 if tons < 3000 else 500
    return int(tons / step + 0.5) * step


def masses(containers, arrives, leaves):
    """All masses that a ship can name. Arrives and leaves: its tons when it is full; a container has 50."""
    return sorted({rounded(m) for full in (arrives, leaves) for m in range(full - 50 * containers, full + 1, 10)})


def type_of(ship):
    return max((t for t in TYPES if ship.startswith(t + " ")), key=len, default=None)


def short(ship):
    """Hauler Heron is Heron."""
    return ship[len(type_of(ship)) + 1:]


def world():
    """The speakers with their person, all ships, and the stations with the number of their docks."""
    cast = v.load("Data", "people.json")["cast"]
    return cast, [s for s in cast if type_of(s)], {d["name"]: d["berths"] for d in v.load("Data", "designs.json")["stations"]}


def voiceless():
    """Speakers of this world that nobody speaks for."""
    cast, ships, ports = world()
    wanted = [s for p, docks in ports.items() for s in [p + " Control"] + ["%s, lane %s" % (p, spell(n + 1)) for n in range(docks)]]
    if os.path.exists(os.path.join(v.ROOT, "Saved", "Voices", "visits.json")):
        wanted += [x.ship for x in today()]
    return [w for w in wanted if w not in cast]


def fill(part, values):
    """A part as it is spoken."""
    said = re.sub(r"\{(\w+)\}", lambda m: spell(values[m.group(1)]) if isinstance(values[m.group(1)], int) else values[m.group(1)], part)
    said = said.replace("one containers", "one container") if values.get("count") == 1 else said
    return said[0].upper() + said[1:]


def key(text):
    """The same recording for the same words, whatever sign follows."""
    return text.lower().strip(" .,!?")


Visit = collections.namedtuple("Visit", "ship port dock counts tons distances goods")


def today():
    """The visits that happen in the game now. The test Talk has written them, with the real docks, loads and masses."""
    if not os.path.exists(os.path.join(v.ROOT, "Saved", "Voices", "visits.json")):
        sys.exit("error: first Tools/build.sh test Talk, it writes which ship flies where")
    return [Visit(w["ship"], w["port"], w["dock"], *(sorted(w[x]) for x in ("counts", "tons", "distances", "goods"))) for w in v.load("Saved", "Voices", "visits.json")]


def everywhere():
    """Any ship at any dock with any load: what a free economy may need."""
    _, ships, ports = world()
    every = [g["name"].lower() for g in goods()]
    return [Visit(s, p, d, range(TYPES[type_of(s)][0] + 1), masses(*TYPES[type_of(s)]), range(36, 46), every) for s in ships for p, docks in ports.items() for d in range(1, docks + 1)]


def channel(port, dock):
    """Every station has its own ten: Lantern 11, 12, Halden 21 to 24, Meridian 31 to 40."""
    return 10 * (list(world()[2]).index(port) % 9 + 1) + dock  # as FTraffic::AddPort


def speaker(call, visit):
    return visit.ship if call not in STATION else visit.port + " Control" if call == "GiveDock" else "%s, lane %s" % (visit.port, spell(visit.dock))


def possible(when, visit):
    """Can this condition be true in such a visit? Any hour can come."""
    places = TYPES[type_of(visit.ship)][0]
    return when == "first" or any(is_true(when, n, places, hour) for n in visit.counts for hour in (8, 14, 20)) and (when != "mostly" or bool(visit.goods))


def needs(who, visits=None):
    """Everything that this speaker may have to say in these visits, or in those of today: key -> text."""
    calls, out = sentences(), {}
    for visit in today() if visits is None else visits:
        mine = [c for c in calls if c != "Hesitations" and speaker(c, visit) == who]
        if not mine:
            continue
        values = dict(ship=[visit.ship], me=[visit.ship], short=[short(visit.ship)], station=[visit.port], dock=[visit.dock], channel=[channel(visit.port, visit.dock)],
                      count=[n for n in visit.counts if n], mass=visit.tons, distance=visit.distances, good=visit.goods)
        hesitates = any(c in HESITATE for c in mine)
        for call in mine + ["Hesitations"] * hesitates:
            for when, parts in calls[call]:
                if not possible(when, visit):
                    continue
                for p in parts:
                    place = re.findall(r"\{(\w+)\}", p)
                    for value in values[place[0]] if place else [None]:
                        text = fill(p, {place[0]: value} if place else {})
                        # with a full stop the voice falls at the end, as it should; so that one wins
                        if key(text) not in out or text[-1] == ".":
                            out[key(text)] = text
    return out


def goods():
    data = v.load("Data", "goods.json")
    return data if isinstance(data, list) else data["goods"]


def recorded():
    """(person, key) -> recording. One whose file is gone counts as missing."""
    if not os.path.exists(LIST):
        return {}
    return {(r["person"], key(r["text"])): r for r in v.load("Data", "parts.json") if os.path.exists(os.path.join(v.ROOT, r["file"]))}


def missing(who, have=None, visits=None):
    """What was recorded with another direction than the person has now is missing too."""
    data, have = v.load("Data", "people.json"), recorded() if have is None else have
    person = next(p for p in data["people"] if p["id"] == data["cast"][who])
    return person, [t for k, t in needs(who, visits).items() if have.get((person["id"], k), {}).get("how") != v.MOODS[person["mood"]]]


def save(have):
    """First into another file: a stop in this moment must not leave half a list."""
    with open(LIST + ".new", "w", encoding="utf-8", newline="\n") as f:
        f.write("[\n" + ",\n".join(json.dumps(r, ensure_ascii=False) for _, r in sorted(have.items())) + "\n]\n")
    os.replace(LIST + ".new", LIST)


def edges(wave, rate):
    """Where the speech begins and ends, as numbers of samples."""
    import numpy
    on = numpy.flatnonzero(numpy.abs(wave) > 0.03 * numpy.abs(wave).max())
    return max(0, int(on[0]) - rate // 100), min(len(wave), int(on[-1]) + rate // 50)


def close(wave, rate):
    """Without any silence at both ends."""
    begin, end = edges(wave, rate)
    return wave[begin:end]


def silences(wave, rate):
    """Every silence inside, as seconds from where to where."""
    import numpy
    step, (begin, end) = rate // 100, edges(wave, rate)
    inside = wave[begin:end]
    loud = numpy.sqrt(numpy.mean(inside[:len(inside) // step * step].reshape(-1, step) ** 2, axis=1))
    out, since = [], None
    for i, quiet in enumerate(list(loud < 0.06 * loud.max()) + [False]):
        if quiet and since is None:
            since = i
        elif not quiet and since is not None:
            if since:
                out.append((begin / rate + since / 100, begin / rate + i / 100))
            since = None
    return out


def hesitates(text):
    """Or sighs: who does that may be slow."""
    return bool(re.match(r"(<|(uh|ehm|wait)\b)", key(text)))


def plain(text):
    """Without marks like <sigh>, which are sounds and no words."""
    return re.sub(r"<\w+> ?", "", text)


def cuts(silent, end, text):
    """What the game leaves out: the middle of every pause that is too long. Before a name that closes the sentence hardly any pause stays. Who hesitates may be slow."""
    if hesitates(text):
        return []
    closing = bool(re.search(r"[.,!?] \w+[.!?]?$", text)) and text.split()[-1].strip(".!?")[:1].isupper()
    out = []
    for a, b in silent:
        keep = 0.05 if closing and (a, b) == max((s for s in silent if end - 0.9 < s[1] < end - 0.2), key=lambda s: s[1] - s[0], default=None) else 0.2
        if b - a > keep + 0.02:
            out.append([round(a + keep / 2, 3), round(b - keep / 2, 3)])
    return out


def measured(file, text):
    """What the game must know of a recording, in seconds: from where to where somebody speaks, and what it leaves out."""
    import soundfile
    wave, rate = soundfile.read(os.path.join(v.ROOT, file), dtype="float32")
    begin, end = edges(wave, rate)
    return {"from": round(begin / rate, 3), "to": round(end / rate, 3), "cuts": cuts(silences(wave, rate), end / rate, text)}


def gap(wave, rate):
    """The longest silence inside, in seconds. The t in "out" needs 0.1, more is a pause."""
    return max((b - a for a, b in silences(wave, rate)), default=0)


def fullness(wave, rate):
    """How much voice is in it: 0.3 is whispered, 0.6 and more is a full voice. Whispering has no tone, so the sound does not repeat itself."""
    import numpy
    size, loud, out = rate // 25, numpy.sqrt(numpy.mean(wave ** 2)), []
    for i in range(0, len(wave) - 2 * size, size // 2):
        x = wave[i:i + 2 * size]
        if numpy.sqrt(numpy.mean(x ** 2)) < 0.4 * loud:
            continue
        again = numpy.fft.irfft(numpy.abs(numpy.fft.rfft((x - x.mean()) * numpy.hanning(len(x)), 4 * size)) ** 2)
        out.append(float(again[rate // 350:rate // 65].max() / (again[0] + 1e-9)))
    return statistics.median(out) if out else 0.0


Take = collections.namedtuple("Take", "right numbers melody seconds gap voice path")


def slow(take, text):
    """How long it takes for this text; 1 is about usual."""
    return take.seconds / (0.2 + len(plain(text)) / 15)


def faults(take, text, usual, full=0.0):
    """0 is a perfect fit: no gap, as fast and with as much voice as this person usually speaks, and no singing. Who hesitates may be slow."""
    full = 0 if "<sigh>" in text else full  # a sigh is breath
    allowed = 0.6 if hesitates(text) else 0.35 if re.search(r"[,.!?] ", text) else 0.12
    return (0 if hesitates(text) else abs(math.log(slow(take, text) / usual))) + 4 * max(0, take.gap - allowed) + (0.5 if take.melody > 7 else 0) + 3 * max(0, 0.9 * full - take.voice)


def steady(takes, text, usual, full=0.0):
    """The take that fits to the others, never one with a wrong number. Good: it was also understood."""
    true = [t for t in takes if t.numbers]
    fine = [t for t in true if t.right >= v.GOOD]
    best = min(fine or true, key=lambda t: faults(t, text, usual, full), default=None)
    return best, bool(fine) and faults(best, text, usual, full) < 0.4 and (best.voice >= 0.75 * full or "<sigh>" in text)


def listen(path, text):
    """In another process."""
    import soundfile
    right, numbers, melody, _, _ = v.judge(path, plain(text))
    wave, rate = soundfile.read(path, dtype="float32")
    return Take(right, numbers, melody, len(close(wave, rate)) / rate, gap(wave, rate), fullness(close(wave, rate), rate), path)


def record(names=()):
    import ctypes
    if os.name == "nt":
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000001)  # no sleep as long as this program runs
    cast, have, began = world()[0], recorded(), time.time()
    for r in have.values():
        if "cuts" not in r:
            r.update(measured(r["file"], r["text"]))
    save(have)
    unknown = [n for n in names if n not in cast]
    if unknown:
        sys.exit("error: nobody speaks for %s, see cast in Data/people.json" % ", ".join(unknown))
    for w in voiceless():
        print("VOICE MISSING nobody speaks for %s, see cast in Data/people.json" % w, flush=True)
    jobs = [(who, *missing(who, have)) for who in (names or cast)]
    total, done, left = sum(len(j[2]) for j in jobs), 0, 3600 * float(os.environ.get("HOURS", 1000))
    print("VOICES %d parts are missing" % total, flush=True)
    if not total:
        return
    voice = v.Voice()
    v.people(voice)
    began = time.time()
    with v.pool() as ears:
        for who, person, texts in jobs:
            say = lambda text, k: ears.submit(listen, voice.say(re.sub(r"<(\w+)>", r"[\1]", text), v.MOODS[person["mood"]], v.hash_of(key(text)) + k, "part-%s-%05d-%d" % (person["id"], v.hash_of(key(text)), k), v.sample_of(person["id"])), text)
            os.makedirs(os.path.join(v.ROOT, "Voices", "Parts", person["id"]), exist_ok=True)
            for at in range(0, len(texts), SAVE):
                if time.time() - began > left:
                    return print("VOICES time is over, %d of %d parts. Start again to go on" % (done, total), flush=True)
                some = texts[at:at + SAVE]
                takes = {t: [r.result() for r in rs] for t, rs in {t: [say(t, k) for k in range(FIRST)] for t in some}.items()}
                # how fast somebody speaks is measured with everything that they have said so far
                before = [r for (p, _), r in have.items() if p == person["id"] and "voice" in r and r["how"] == v.MOODS[person["mood"]]]
                now = [(slow(t, text), t.voice) for text, ts in takes.items() for t in ts] if len(before) <= 20 else []
                usual, full = (statistics.median(x) for x in zip(*[(r["slow"], r["voice"]) for r in before] + now))
                for text in [t for t in some if not steady(takes[t], t, usual, full)[1]]:
                    takes[text] += [r.result() for r in [say(text, k) for k in range(FIRST, MORE)]]
                for text in some:
                    best, good = steady(takes[text], text, usual, full)
                    if not best:
                        print("VOICE MISSING %s, a number was wrong in every take: %s" % (who, text), flush=True)
                        continue
                    file = "Voices/Parts/%s/%s-%05d.ogg" % (person["id"], re.sub(r"[^a-z0-9]+", "-", key(text))[:50].strip("-"), v.hash_of(key(text)))
                    v.finish(best.path, os.path.join(v.ROOT, file))
                    have[person["id"], key(text)] = {"person": person["id"], "text": text, "file": file, **measured(file, text), "how": v.MOODS[person["mood"]], "slow": round(slow(best, text), 3), "voice": round(best.voice, 3)}
                    if not good:
                        print("VOICE CHECK %3.0f %%, speed %.2f, gap %.2f, voice %.2f of %.2f, %s: %s" % (best.right * 100, slow(best, text) / usual, best.gap, best.voice, full, who, text), flush=True)
                for takes_of in takes.values():
                    for t in takes_of:
                        os.remove(t.path)
                save(have)
                done += len(some)
                spent = time.time() - began
                print("VOICES %s %s: %d of %d parts, %.1f hours left" % (time.strftime("%H:%M"), who, done, total, spent / done * (total - done) / 3600), flush=True)
    print("VOICES parts done after %.0f minutes, %d are still missing" % ((time.time() - began) / 60, sum(len(missing(j[0], have)[1]) for j in jobs)), flush=True)


def is_true(when, count, places, hour):
    return {"": True, "empty": count == 0, "loaded": count > 0, "half": places / 3 <= count <= places * 2 / 3 and count > 0, "full": count == places, "mostly": count > 0,
            "morning": 5 <= hour < 12, "afternoon": 12 <= hour < 18, "evening": hour >= 18 or hour < 5}[when]


def visit(ship, port, dock, count, tons, chance, hour=9, goods=()):
    """A whole visit as it may be said: speaker, and parts as text."""
    calls, out, hesitated = sentences(), [], False
    often = {p["id"]: p.get("often", 0.15) for p in v.load("Data", "people.json")["people"]}
    for call in (c for c in calls if c != "Hesitations"):
        who = speaker(call, Visit(ship, port, dock, [], [], [], []))
        values = dict(ship=ship, me=ship, short=short(ship), station=port, dock=dock, channel=channel(port, dock), distance=41, count=count, mass=rounded(tons), good=goods[0] if goods else "")
        parts = chance.choice([p for when, p in calls[call] if is_true(when, count, TYPES[type_of(ship)][0], hour) and (when != "mostly" or goods)])
        said = []
        now = call in HESITATE and not hesitated and chance.random() < 2 * often[world()[0][who]]
        for k, p in enumerate(parts):
            # before the text that leads to the number
            if now and k and re.search(r"\{(count|mass|dock)\}", p if p[-1] in ".,!?" and "{" in p else (parts[k + 1] if k + 1 < len(parts) and p[-1] not in ".,!?" else "")):
                said.append(chance.choice([t[0] for when, t in calls["Hesitations"] if not when]))
                now = False
            said.append(fill(p, values))
        hesitated = len(said) > len(parts)
        out.append((who, said))
    return out


def talk(ship, port, dock, count, tons):
    import numpy
    import soundfile
    have, cast, rate, chance, out = recorded(), world()[0], 16000, random.Random(int(os.environ.get("SEED", 1))), []
    for who, parts in visit(ship, port, int(dock), int(count), float(tons), chance):
        print("%-22s %s" % (who + ":", " ".join(parts)))
        for p in parts:
            r = have.get((cast.get(who), key(p)))
            if not r:
                print("   NOT RECORDED: " + p)
                continue
            wave, ends = soundfile.read(os.path.join(v.ROOT, r["file"]), dtype="float32")[0], [r["from"], *sum(r["cuts"], []), r["to"]]
            out += [wave[int(a * rate):int(b * rate)] for a, b in zip(ends[::2], ends[1::2])] + [numpy.zeros(int(rate * chance.uniform(*GAPS.get(re.sub(r"[^.,!?]", "", p[-1]), STOP))), "float32")]
        out.append(numpy.zeros(rate, "float32"))
    path = os.path.join(v.ROOT, "Saved", "Voices", "talk.wav")
    soundfile.write(path, numpy.clip(numpy.concatenate(out), -1, 1), rate)
    print("%s, %.0f s" % (path, sum(map(len, out)) / rate))


def report():
    have, total, all_visits = recorded(), 0, everywhere()
    for who in world()[0]:
        n = len(missing(who, have)[1])
        total += n
        print("%-24s %4d of %4d parts are missing; %4d if every ship could fly everywhere" % (who, n, len(needs(who)), len(needs(who, all_visits))))
    print("%d together. Nobody speaks for: %s" % (total, ", ".join(voiceless()) or "-"))


if __name__ == "__main__":
    if sys.argv[1:] == ["missing"]:
        report()
    else:
        sys.exit("error: " + __doc__)
