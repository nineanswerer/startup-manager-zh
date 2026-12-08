"""Rebuild the multi-resolution Windows icon from the flat SVG (Python + Pillow)."""
from io import BytesIO
from pathlib import Path
from struct import pack
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw

assets = Path(__file__).resolve().parent
svg = ET.parse(assets / "startup.svg").getroot()
scale = 16
canvas = Image.new("RGBA", (64 * scale, 64 * scale))
draw = ImageDraw.Draw(canvas)
for node in svg:
    kind = node.tag.split("}")[-1]
    if kind == "title":
        continue
    color = node.attrib["fill"]
    if kind == "rect":
        x, y, w, h, radius = (int(node.attrib[key]) * scale for key in ("x", "y", "width", "height", "rx"))
        draw.rounded_rectangle((x, y, x + w - 1, y + h - 1), radius, fill=color)
    elif kind == "polygon":
        points = [tuple(int(t) * scale for t in pair.split(",")) for pair in node.attrib["points"].split()]
        draw.polygon(points, fill=color)
    else:
        raise ValueError("Unsupported SVG shape: " + kind)

sizes = (16, 20, 24, 32, 40, 48, 64, 128, 256)
frames = []
for size in sizes:
    image = canvas.resize((size, size), Image.Resampling.LANCZOS)
    stream = BytesIO()
    if size >= 64:
        image.save(stream, format="PNG")
    else:
        # BGRA bitmap and transparent AND mask, bottom row first.
        stream.write(pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, size * size * 4, 0, 0, 0, 0))
        stream.write(image.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA"))
        stride = ((size + 31) // 32) * 4
        for y in reversed(range(size)):
            mask = bytearray(stride)
            for x in range(size):
                if image.getpixel((x, y))[3] == 0:
                    mask[x // 8] |= 128 >> (x % 8)
            stream.write(mask)
    frames.append(stream.getvalue())
with (assets / "startup.ico").open("wb") as out:
    out.write(pack("<HHH", 0, 1, len(sizes)))
    offset = 6 + 16 * len(sizes)
    for size, frame in zip(sizes, frames):
        out.write(pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(frame), offset))
        offset += len(frame)
    out.write(b"".join(frames))
