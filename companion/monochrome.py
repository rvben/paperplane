"""NOTE4 wire formats; deliberately separate from the NOTE4C palette."""

import math

from PIL import Image, ImageDraw, ImageOps
from render import font


def monochrome_preview(im):
    if im.mode == "P":
        out = Image.new("L", im.size)
        out.putdata([0 if c in (0, 3) else 255 for c in im.getdata()])
        return out
    return im.convert("1").convert("L")


def gray_image(im):
    out = ImageOps.fit(ImageOps.exif_transpose(im).convert("L"), (400, 300))
    return out.point(lambda p: ((p + 8) // 17) * 17)


def pack_gray(im):
    if im.size != (400, 300):
        raise ValueError("Grayscale frame must be 400 × 300")
    values = list(im.convert("L").getdata())
    return bytes(
        (min(15, (values[i] + 8) // 17) << 4) | min(15, (values[i + 1] + 8) // 17)
        for i in range(0, len(values), 2)
    )


def gray_art(seed=0):
    im = Image.new("L", (400, 300), 255)
    d = ImageDraw.Draw(im)
    d.text((18, 12), "A quieter landscape.", font=font(30), fill=0)
    for layer in range(12):
        points = [(0, 260)]
        for x in range(401):
            y = (
                76
                + layer * 12
                + 20 * math.sin(x / 72 + layer * 0.37 + seed)
                + 9 * math.cos(x / 31 + layer)
            )
            points.append((x, int(y)))
        points.append((400, 260))
        d.polygon(points, fill=(14 - layer) * 17)
    for i in range(16):
        d.rectangle((i * 25, 264, (i + 1) * 25 - 1, 280), fill=i * 17)
    d.text((18, 283), "16 SHADES  /  PAPERPLANE NOTE4", font=font(12), fill=0)
    return gray_image(im)
