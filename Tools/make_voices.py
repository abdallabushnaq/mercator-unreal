"""Speaks everything that is said on the radio, with VoxCPM2 (Apache 2.0). The model never runs in the game, only its recordings do.

Tools/build.sh voices install                  once: the Python and the model in Raw/voices/vox, about 10 GB
Tools/build.sh voices people                   invents everybody in Data/people.json who has no sample yet: Voices/People/ID.flac. From then on they always sound like that
Tools/build.sh voices record "Hauler Heron"    everything that this ship and its partners say: Voices/*.ogg and Data/voices.json. What that is, the test Talk
                                               has written to Saved/Voices/wanted.json. Only what is missing is spoken. AGAIN=1 speaks everything again

Tools/build.sh voices night                    first people, then record for every ship. Saved after every ship; started again, it goes on where it was. Close the game before.
                                               Names of ships behind it come first. HOURS=3 in front of it: no ship is begun that would not be ready after 3 hours
Tools/build.sh voices sheet                    one sentence of everybody, one after the other: Saved/Voices/people.wav

Tools/build.sh voices parts                    the parts of Data/sentences.md that are missing, see join_voices.py

Every sentence has a mood from Data/radio.json, MOODS says how the model is told. A speech recognition hears every take: one with a wrong number is never used.
Needs 7 GB on the graphics card and nearly two seconds for a second of speech.
"""
import difflib
import json
import os
import random
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "Raw", "voices")
TAKES = os.path.join(RAW, "takes")
GOOD = 0.88  # so much of the words must be right; names are often written in another way
LIVELY = 5.5  # half tones; more than that sounds like singing
FIRST, MORE = 2, 5  # takes of every sentence, and when none of them is good
# never "quiet": then they whisper in some sentences
MOODS = {
    "calm": "calm and friendly, with a full, clear voice at normal volume",
    "loud": "speaks loudly over the noise of an engine, almost shouting, but friendly",
    "cheerful": "in a very good mood, smiling, lively",
    "tired": "tired after a long shift, slow, a little sleepy",
    "hurry": "in a hurry, quick and short",
    "busy": "concentrated, doing something else at the same time, absent-minded",
    "proud": "relaxed and self-confident, takes their time",
}
SAMPLE = "Halden Control, hello. Hauler, Heron here. We're four one kilometres out and braking, with twenty containers for you. Could we get a dock, please?"
QUIET = ", speaks quietly and calmly at a normal volume, close to the microphone, never shouts"
SMALL = dict(zip("0123456789", "zero one two three four five six seven eight nine".split()))
TENS = dict(zip("twenty thirty forty fifty sixty seventy eighty ninety".split(), "two three four five six seven eight nine".split()))
TEENS = dict(zip("ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split(), "zero one two three four five six seven eight nine".split()))
EARS = None


def words(text):
    """Only what one hears: no signs, and every digit alone."""
    text = text.lower()
    for short, full in (("'s", " is"), ("'re", " are"), ("'ll", " will"), ("'ve", " have"), ("'d", " would")):
        text = text.replace(short, full)
    text = re.sub(r"\b(uh|um|uhm|er|em|ehm|erm|hmm)\b", " ", text)
    # the recognition writes 64 for sixty-four, and "dock too" for dock two
    text = re.sub(r"\b(%s)(?:[- ](%s))?\b" % ("|".join(TENS), "|".join(list(SMALL.values())[1:])), lambda m: TENS[m.group(1)] + " " + (m.group(2) or "zero"), text)
    # names that it does not know
    text = re.sub(r"\b(?:holler|hollar|howler|hauling|haller)\b", "hauler", text)
    text = re.sub(r"\b(?:held in|hold in|hal den|h[ao]l[dt][aeiou]n|hauled in|all done|halden's)\b", "halden", text)
    text = re.sub(r"\bdoc\b", "dock", text)
    text = re.sub(r"\b(dock|lane) (?:too|to)\b", r"\1 two", text)
    text = re.sub(r"\b(dock|lane) for\b(?! (?:us|you))", r"\1 four", text)
    # two thousand nine hundred is 2900, and fourteen is 14
    digit = "|".join(SMALL.values())
    text = re.sub(r"\b(%s) thousand(?:,? (?:and )?(%s) hundred)?\b" % (digit, digit), lambda m: "%s %s zero zero" % (m.group(1), m.group(2) or "zero"), text)
    text = re.sub(r"\b(%s) hundred\b" % digit, r"\1 zero zero", text)
    text = re.sub(r"\b(%s)\b" % "|".join(TEENS), lambda m: "one " + TEENS[m.group(1)], text)
    text = re.sub(r"\d", lambda m: " %s " % SMALL[m.group()], text)
    text = text.replace("kilometers", "kilometres").replace("meters", "metres").replace("tonnes", "tons").replace("breaking", "braking")
    return re.findall(r"[a-z']+", text)


def alike(wanted, heard):
    return difflib.SequenceMatcher(None, words(wanted), words(heard), autojunk=False).ratio()


def numbers(text):
    """All digits that one hears, in their order. The recognition writes "dock once free" for "dock one's free"."""
    return [w for w in words(re.sub(r"\bonce\b", "one is", text.lower())) if w in SMALL.values()]


def aloud(text):
    """For the voice: numbers digit by digit, and a small pause in the name, or nobody understands the word Hauler."""
    text = re.sub(r"\b(Hauler|Courier|Passenger ship) (?=[A-Z])", r"\1, ", text)
    return re.sub(r"\d+", lambda m: " ".join(SMALL[d] for d in m.group()), text)


def best_of(found):
    """Each one is: how much is right, whether all numbers are, melody, what was heard, file. Never a wrong number. Then those that are understood, and of them the liveliest that does not sing."""
    true = [f for f in found if f[1]]
    fine = [f for f in true if f[0] >= GOOD]
    return max(fine, key=lambda f: f[2] if f[2] <= LIVELY else 0) if fine else max(true, key=lambda f: f[0], default=None)


def melody(path):
    """How much the voice goes up and down, in half tones. Who reads from a sheet has about 2, who talks to somebody 3 and more."""
    import librosa
    import numpy
    wav = librosa.load(path, sr=16000)[0]
    pitch = librosa.yin(wav, fmin=70, fmax=400, sr=16000, frame_length=1024, hop_length=256)
    loud = librosa.feature.rms(y=wav, frame_length=1024, hop_length=256)[0][:len(pitch)]
    pitch = 12 * numpy.log2(pitch[:len(loud)][loud > loud.max() * 0.15])
    pitch = pitch[numpy.abs(pitch - numpy.median(pitch)) < 9]  # the others are mistakes of an octave
    return float(pitch.std())


def listen_first():
    global EARS
    from faster_whisper import WhisperModel
    EARS = WhisperModel("small.en", device="cpu", compute_type="int8", cpu_threads=2, download_root=os.path.join(RAW, "ears"))


def judge(path, text):
    """In another process, for best_of."""
    import librosa
    heard = " ".join(s.text for s in EARS.transcribe(librosa.load(path, sr=16000)[0], language="en", beam_size=3)[0]).strip()
    return alike(text, heard), numbers(text) == numbers(heard), melody(path), heard, path


def pool():
    from concurrent.futures import ProcessPoolExecutor
    # the listeners inherit this; otherwise each one takes all cores and the voice has to wait
    os.environ.update(OMP_NUM_THREADS="2", OPENBLAS_NUM_THREADS="2", MKL_NUM_THREADS="2", NUMBA_NUM_THREADS="2")
    return ProcessPoolExecutor(5, initializer=listen_first)


class Voice:
    def __init__(self):
        from voxcpm import VoxCPM
        began = time.time()
        os.makedirs(TAKES, exist_ok=True)
        self.model = VoxCPM.from_pretrained(os.path.join(RAW, "vox", "model"), load_denoiser=False)
        print("VOICES ready after %.0f s" % (time.time() - began), flush=True)

    def say(self, text, how, seed, name, sample=None):
        """How: a direction, or a description of somebody when there is no sample."""
        import soundfile
        import torch
        torch.manual_seed(seed)
        path = os.path.join(TAKES, name + ".wav")
        soundfile.write(path, self.model.generate(text="(%s)%s" % (how, text), cfg_value=2.0, inference_timesteps=10, **({"reference_wav_path": sample} if sample else {})), self.model.tts_model.sample_rate)
        return path


def load(*path):
    with open(os.path.join(ROOT, *path), encoding="utf-8") as f:
        return json.load(f)


def sample_of(who):
    return os.path.join(ROOT, "Voices", "People", who + ".flac")


def people(voice=None):
    import soundfile
    missing = [p for p in load("Data", "people.json")["people"] if not os.path.exists(sample_of(p["id"]))]
    if not missing:
        return print("VOICES everybody has a sample")
    os.makedirs(os.path.dirname(sample_of("")), exist_ok=True)
    voice = voice or Voice()
    with pool() as ears:
        for p in missing:
            files = [voice.say(SAMPLE, p["is"] + QUIET, hash_of(p["id"]) + k, "%s-%d" % (p["id"], k)) for k in range(4)]
            best = best_of(list(ears.map(judge, files, [SAMPLE] * 4)))
            if not best:
                print("VOICE MISSING %s, no take had the right numbers" % p["id"], flush=True)
                continue
            soundfile.write(sample_of(p["id"]), *soundfile.read(best[4]))
            print("VOICE new: %s, %.0f %%, melody %.1f" % (p["id"], best[0] * 100, best[2]), flush=True)


def sheet():
    import librosa
    import numpy
    import soundfile
    out, at = [], 0
    for p in load("Data", "people.json")["people"]:
        if os.path.exists(sample_of(p["id"])):
            w = librosa.load(sample_of(p["id"]), sr=24000)[0]
            out += [w * 0.08 / numpy.sqrt(numpy.mean(w ** 2)), numpy.zeros(24000, "float32")]
            print("VOICE at %d:%02d %s" % (at // 24000 // 60, at // 24000 % 60, p["id"]))
            at += len(w) + 24000
    soundfile.write(os.path.join(ROOT, "Saved", "Voices", "people.wav"), numpy.clip(numpy.concatenate(out), -1, 1), 24000)


def night(first=()):
    """One ship after the other. A mistake with one does not stop the others."""
    import ctypes
    import traceback
    if os.name == "nt":
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000001)  # no sleep as long as this program runs; the screen may go off
    # the lists are read only once, so that one can write new sentences meanwhile; the ships in the order of the cast
    lists = load("Saved", "Voices", "wanted.json"), load("Data", "radio.json")["calls"]
    there = {w["ship"] for w in lists[0]}
    voice, ships = Voice(), [s for s in dict.fromkeys([*first, *load("Data", "people.json")["cast"]]) if s in there]
    people(voice)
    began, left = time.time(), 3600 * float(os.environ.get("HOURS", 1000))
    for n, ship in enumerate(ships, 1):
        if time.time() - began + 2700 > left:  # one ship needs about 40 minutes
            print("VOICES %s, no time left for %s" % (time.strftime("%H:%M"), ", ".join(ships[n - 1:])), flush=True)
            break
        print("VOICES %s, ship %d of %d: %s" % (time.strftime("%H:%M"), n, len(ships), ship), flush=True)
        try:
            record(ship, voice, lists)
        except Exception:
            print("VOICE Error with %s: %s" % (ship, traceback.format_exc().replace("\n", " | ")), flush=True)
    print("VOICES night done %s" % time.strftime("%H:%M"), flush=True)


def record(ship, voice=None, lists=None):
    import soundfile
    from say import Speaker, plain
    began = time.time()
    data = load("Data", "people.json")
    wanted, calls = lists or (load("Saved", "Voices", "wanted.json"), load("Data", "radio.json")["calls"])
    person = {p["id"]: p for p in data["people"]}
    done = load("Data", "voices.json") if os.path.exists(os.path.join(ROOT, "Data", "voices.json")) else []
    have = set() if os.environ.get("AGAIN") else {(d["who"], d["text"], d["often"] > 0) for d in done if "mood" in d}
    jobs = []
    for w in wanted:
        if w["ship"] != ship:
            continue
        p = person[data["cast"][w["who"]]]
        mood = calls[w["call"]]["moods"][w["words"]]
        name = re.sub(r"[^a-z0-9]+", "-", (w["who"] + " " + w["text"]).lower()).strip("-")[:60].strip("-") + "-%05d" % hash_of(w["who"] + w["text"])
        places = len(re.findall("[~^]", w["marked"]))
        if (w["who"], w["text"], False) not in have:
            jobs.append((p["id"], name, w, plain(w["marked"]), 0, mood))
        if places and (w["who"], w["text"], True) not in have:
            said = Speaker(dict(p, often=1), random.Random(hash_of(name))).say(w["marked"])
            jobs.append((p["id"], name + "-b", w, said, round(1 - (1 - p["often"]) ** places, 3), mood))
    print("VOICES %d recordings are missing" % len(jobs), flush=True)
    if not jobs:
        return
    voice, found, new = voice or Voice(), {j[1]: [] for j in jobs}, []
    with pool() as ears:
        for first, last in ((0, FIRST), (FIRST, MORE)):
            heard = []
            for who, name, w, said, _, mood in jobs:
                best = best_of(found[name])
                if best and best[0] >= GOOD:
                    continue
                for k in range(first, last):
                    heard.append((name, ears.submit(judge, voice.say(aloud(said), MOODS[mood], hash_of(name) + k, "%s-%d" % (name, k), sample_of(who)), aloud(said))))
            for name, result in heard:
                found[name].append(result.result())
            print("VOICES %d takes done after %.0f s" % (sum(map(len, found.values())), time.time() - began), flush=True)
    for who, name, w, said, often, mood in jobs:
        best = best_of(found[name])
        if not best:
            print("VOICE MISSING %s, a number was wrong in every take: %s | %s" % (w["who"], said, found[name][0][3]), flush=True)
            continue
        out = "Voices/%s.ogg" % name
        finish(best[4], os.path.join(ROOT, out))
        new.append({"who": w["who"], "text": w["text"], "file": out, "seconds": round(soundfile.info(os.path.join(ROOT, out)).duration, 2), "often": often, "mood": mood})
        print("VOICE %s %3.0f %%, melody %.1f, %s: %s%s" % ("fine " if best[0] >= GOOD else "CHECK", best[0] * 100, best[2], mood, said, "" if best[0] >= GOOD else " | " + best[3]), flush=True)
    files = {n["file"] for n in new}
    done = [d for d in done if d["file"] not in files] + new
    with open(os.path.join(ROOT, "Data", "voices.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write("[\n" + ",\n".join(json.dumps(d, ensure_ascii=False) for d in sorted(done, key=lambda d: d["file"])) + "\n]\n")
    print("VOICES record done after %.0f s" % (time.time() - began), flush=True)


def radio(low=350, high=3000):
    """The filter for ffmpeg: narrow, pressed together, a little broken."""
    return "highpass=f={0},highpass=f={0},lowpass=f={1},lowpass=f={1},acompressor=threshold=-24dB:ratio=6:attack=3:release=80:makeup=3,asoftclip=type=tanh:threshold=0.6,volume=0.9".format(low, high)


def finish(path, into):
    """Without silence at both ends, through the radio, and all equally loud."""
    import numpy
    import soundfile
    w, rate = soundfile.read(path, dtype="float32")
    on = numpy.flatnonzero(numpy.abs(w) > 0.01)
    w = w[max(0, on[0] - rate // 20):on[-1] + rate // 10]
    soundfile.write(path + ".cut.wav", w * 0.1 / numpy.sqrt(numpy.mean(w[numpy.abs(w) > 0.01] ** 2)), rate, subtype="FLOAT")
    subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", path + ".cut.wav", "-af", radio(), "-ar", "16000", "-ac", "1", "-c:a", "libvorbis", "-q:a", "4", into], check=True)
    os.remove(path + ".cut.wav")


def hash_of(name):
    return sum(ord(c) * 31 ** i for i, c in enumerate(name)) % 100000


if __name__ == "__main__":
    if sys.argv[1:] == ["people"]:
        people()
    elif sys.argv[1:] == ["sheet"]:
        sheet()
    elif sys.argv[1:2] == ["parts"]:
        import join_voices
        join_voices.record(sys.argv[2:])
    elif sys.argv[1:2] == ["talk"] and len(sys.argv) == 7:
        import join_voices
        join_voices.talk(*sys.argv[2:])
    elif sys.argv[1:2] == ["night"]:
        night(sys.argv[2:])
    elif sys.argv[1:2] == ["record"] and len(sys.argv) > 2:
        for one in sys.argv[2:]:
            record(one)
    else:
        sys.exit("error: " + __doc__)
