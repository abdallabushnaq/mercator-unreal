"""Makes the music of the ships: make_music.py FOLDER reads albums of mp3 files and writes them to Music/ as small ogg files, and the list Data/music.json.

They sound like the small loudspeaker of a cabin, in mono and without bass, because that is how one hears them in the game. Every album is a folder FOLDER/NN-Name,
with its tracks NN-title.mp3 in it or in folders inside. Needs ffmpeg.
"""
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys

OUT, LIST = "Music", "Data/music.json"
LEFT_OUT = ("00-The_Lost_Tapes",)
DRAFT = re.compile(r"new.project", re.I)  # tracks that have no name yet
LOUDSPEAKER = ("aformat=channel_layouts=mono:sample_rates=48000,loudnorm=I=-18:TP=-2,highpass=f=190,highpass=f=190,lowpass=f=6500,equalizer=f=420:t=q:w=1.5:g=4,"
               "equalizer=f=2400:t=q:w=2:g=3,acompressor=threshold=-20dB:ratio=3:attack=10:release=200,loudnorm=I=-18:TP=-2,aresample=16000")


def run(*command):
    done = subprocess.run(command, capture_output=True, stdin=subprocess.DEVNULL)
    if done.returncode:
        raise RuntimeError(done.stderr.decode("utf-8", "replace")[:400])
    return done.stdout.decode("utf-8", "replace").strip()


def title_of(path):
    """The title in the file without its number, or else the name of the file."""
    title = run("ffprobe", "-v", "error", "-show_entries", "format_tags=title", "-of", "default=nk=1:nw=1", path)
    return re.sub(r"^\d+\s*-\s*", "", title or os.path.basename(path)[:-4].replace("_", " ")).strip()


def plain(name):
    for a, b in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        name = name.lower().replace(a, b)
    return re.sub(r"[^a-z0-9]+", "-", name).strip("-")


def convert(job):
    source, target = job
    run("ffmpeg", "-nostdin", "-v", "error", "-y", "-threads", "1", "-i", source, "-map", "0:a:0", "-map_metadata", "-1", "-af", LOUDSPEAKER, "-c:a", "libvorbis", "-q:a", "2", "-fflags", "+bitexact", "-flags:a", "+bitexact", target)
    return {"title": title_of(source), "file": target.replace(os.sep, "/"), "seconds": round(float(run("ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", target)), 2)}


def main(folder):
    albums, jobs = [], []
    for album in sorted(os.listdir(folder)):
        if album in LEFT_OUT or not os.path.isdir(os.path.join(folder, album)):
            continue
        name = re.sub(r"^\d+-", "", album).replace("_", " ")
        files = sorted(os.path.join(where, f) for where, _, names in os.walk(os.path.join(folder, album)) for f in names if f.lower().endswith(".mp3") and not DRAFT.search(f))
        into = os.path.join(OUT, plain(name))
        albums.append((name, into, len(jobs), len(files)))
        jobs += [(f, os.path.join(into, "%02d-%s.ogg" % (i + 1, plain(re.sub(r"^\d+-", "", os.path.basename(f)[:-4]))))) for i, f in enumerate(files)]
    for _, into, _, _ in albums:
        shutil.rmtree(into, ignore_errors=True)
        os.makedirs(into)
    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 4) * 3 // 4)) as pool:
        tracks = list(pool.map(convert, jobs))
    with open(LIST, "w", encoding="utf-8", newline="\n") as f:
        json.dump([{"album": name, "tracks": tracks[first:first + count]} for name, _, first, count in albums if count], f, ensure_ascii=False, indent=1)
        f.write("\n")
    print("MUSIC %d tracks, %.1f hours, %.0f MB" % (len(tracks), sum(t["seconds"] for t in tracks) / 3600, sum(os.path.getsize(t["file"]) for t in tracks) / 1e6))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
