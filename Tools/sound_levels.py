"""How loud the recordings of Tools/build.sh listen are, and how high: sound_levels.py FOLDER [PICTURE.png]. A picture shows every one over time (ffmpeg).

peak and mean in dB, 0 is the loudest that there is. heard: the mean as ears hear it, they nearly miss deep notes, so compare this one. loud: the same for the loudest 0.4 seconds, to compare blows with what goes on all the time. Parts of the energy: below 60 Hz a small loudspeaker plays nothing.
"""
import glob
import os
import subprocess
import sys
import wave

import numpy as np

files = sorted(glob.glob(os.path.join(sys.argv[1], "*.wav")))
if not files:
    sys.exit("no recordings in " + sys.argv[1])
def ears(f):
    """How much of the energy of a note people hear, the A curve: little below 200 Hz."""
    f2 = np.maximum(f, 1.0) ** 2
    return (1.2589 * 12194 ** 2 * f2 ** 2 / ((f2 + 20.6 ** 2) * np.sqrt((f2 + 107.7 ** 2) * (f2 + 737.9 ** 2)) * (f2 + 12194 ** 2))) ** 2


EDGES = (0, 60, 250, 1000, 4000, 24000)
print("%-34s %7s %6s %6s %6s %6s %6s   %s" % ("", "seconds", "peak", "mean", "heard", "loud", "jump", "  ".join("<%d" % e for e in EDGES[1:])))
silent = []
for f in files:
    with wave.open(f) as w:
        rate, data = w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, w.getnchannels()) / 32768
    one = data.mean(1)
    power = np.abs(np.fft.rfft(one * np.hanning(len(one)))) ** 2
    hertz = np.fft.rfftfreq(len(one), 1 / rate)
    parts = [power[(hertz >= a) & (hertz < b)].sum() / max(power.sum(), 1e-12) for a, b in zip(EDGES, EDGES[1:])]
    dB = lambda v: 20 * np.log10(max(v, 1e-6))
    name = os.path.basename(f)[:-4]
    mean = dB(np.sqrt((data ** 2).mean()))
    weighted = np.fft.irfft(np.fft.rfft(one) * np.sqrt(ears(hertz)), len(one))
    total, part = np.concatenate(([0], np.cumsum(weighted ** 2))), int(rate * .4)
    moments = (total[part:] - total[:-part]) / part
    heard, loud = (10 * np.log10(max(v, 1e-12)) for v in ((weighted ** 2).mean(), moments.max()))
    print("%-34s %7.1f %6.1f %6.1f %6.1f %6.1f %6.2f   %s" % (name, len(data) / rate, dB(np.abs(data).max()), mean, heard, loud, np.abs(np.diff(data, axis=0)).max(), "  ".join("%3.0f%%" % (100 * p) for p in parts)))
    if mean < -70:
        silent.append(name)
if len(sys.argv) > 2:
    chain = "".join("[%d:a]aformat=channel_layouts=mono,showspectrumpic=s=900x260:legend=0:scale=log:stop=6000[s%d];" % (i, i) for i in range(len(files)))
    subprocess.run(["ffmpeg", "-v", "error", "-y", *sum((["-i", f] for f in files), []), "-filter_complex", chain + "".join("[s%d]" % i for i in range(len(files))) + ("vstack=inputs=%d" % len(files) if len(files) > 1 else "null"), "-frames:v", "1", sys.argv[2]], check=True)
if silent:
    sys.exit("silent: " + ", ".join(silent))
