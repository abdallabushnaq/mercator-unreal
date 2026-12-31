"""Joins the scenes that the game has recorded, for Tools/build.sh film. In the order of Data/film.json:
film.py join FOLDER OUT.mp4     all scenes one after the other, nothing is encoded again; and a small copy OUT-small.mp4
film.py sheet FOLDER OUT.jpg    three pictures of every scene, to look at them quickly; film.py sheet FOLDER OUT.jpg dock map: only these
"""
import json
import os
import subprocess
import sys

what, folder, out = sys.argv[1:4]
scenes = json.load(open("Data/film.json", encoding="utf-8"))["scenes"]
names = [s["name"] for s in scenes if not sys.argv[4:] or s["name"] in sys.argv[4:]]
missing = [n for n in names if not os.path.exists(os.path.join(folder, n + ".mp4"))]
if what == "join":
    if missing:
        sys.exit("FILM not recorded yet: " + " ".join(missing))
    listed = os.path.join(folder, "scenes.txt")
    with open(listed, "w", encoding="utf-8") as f:
        f.writelines("file '%s.mp4'\n" % n for n in names)
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-i", listed, "-c", "copy", "-movflags", "+faststart", out], check=True)
    seconds = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", out], check=True, capture_output=True, text=True).stdout)
    small = out[:-4] + "-small.mp4"  # to send it to somebody
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", out, "-vf", "scale=1920:1080:flags=lanczos,fps=30", "-c:v", "libx264", "-preset", "slow", "-crf", "24", "-aq-mode", "3", "-movflags", "+faststart", small], check=True)
    for f in (out, small):
        print("FILM %s: %d scenes, %d:%02d, %.0f MB" % (f, len(names), seconds // 60, seconds % 60, os.path.getsize(f) / 1e6))
else:
    from PIL import Image
    rows = []
    for s in scenes:
        if s["name"] not in names or s["name"] in missing:
            continue
        for part in (0.15, 0.5, 0.85):
            raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", "%.2f" % (s["seconds"] * part), "-i", os.path.join(folder, s["name"] + ".mp4"), "-frames:v", "1", "-vf", "scale=800:450", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
            rows.append(Image.frombytes("RGB", (800, 450), raw) if len(raw) == 800 * 450 * 3 else Image.new("RGB", (800, 450), "red"))
    sheet = Image.new("RGB", (2400, 450 * (len(rows) // 3)))
    for i, p in enumerate(rows):
        sheet.paste(p, (i % 3 * 800, i // 3 * 450))
    sheet.save(out, quality=88)
    print("SHEET", out, " ".join(n for n in names if n not in missing))
