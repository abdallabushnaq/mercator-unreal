"""Cuts the close pictures of Tools/build.sh closeups for the document about the components: Screenshots/Studio/ForTheDocument, _all.jpg shows them together."""
import glob
import os

from PIL import Image

SOURCE, TARGET, IN_ROW = "Screenshots/Studio/Components/c-*.png", "Screenshots/Studio/ForTheDocument", 7
WIDER = ("position_lamp",)  # its light sticks out of the usual cut

os.makedirs(TARGET, exist_ok=True)
files = sorted(glob.glob(SOURCE))
sheet = Image.new("RGB", (IN_ROW * 270, -(-len(files) // IN_ROW) * 203))
for i, path in enumerate(files):
    cut = (240, 0, 1680, 1080) if any(w in path for w in WIDER) else (400, 120, 1520, 960)
    picture = Image.open(path).convert("RGB")
    picture = picture.crop([round(c * picture.width / 1920) for c in cut]).resize((1024, 768), Image.LANCZOS)
    picture.save("%s/%s.jpg" % (TARGET, os.path.basename(path)[2:-4]), quality=88)
    sheet.paste(picture.resize((268, 201)), (i % IN_ROW * 270, i // IN_ROW * 203))
sheet.save(TARGET + "/_all.jpg")
print("%d pictures in %s" % (len(files), TARGET))
