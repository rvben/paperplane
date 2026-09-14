"""Native four-pigment NOTE4C renderer: 00 black, 01 white, 10 yellow, 11 red."""

import json
import math
from datetime import datetime
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parents[1]
COLORS = [(0, 0, 0), (255, 255, 255), (255, 210, 0), (202, 28, 36)]
B, W, Y, R = range(4)


def font(size, regular=False):
    return ImageFont.truetype(
        str(
            ROOT
            / "assets"
            / ("Barlow-Regular.ttf" if regular else "BarlowCondensed-SemiBold.ttf")
        ),
        size,
    )


def canvas():
    im = Image.new("P", (400, 300), W)
    im.putpalette([channel for color in COLORS for channel in color] + [0] * 756)
    return im, ImageDraw.Draw(im)


def text(d, xy, s, size=16, color=B, regular=False):
    # Draw into a binary mask so type never introduces spurious pigment colors.
    mask = Image.new("1", (400, 300))
    ImageDraw.Draw(mask).text(
        xy, str(s), font=font(size, regular), fill=1, stroke_width=0
    )
    d.bitmap((0, 0), mask, fill=color)


def footer(d, label, page):
    d.line((16, 273, 384, 273), fill=B, width=1)
    text(d, (16, 279), label, 12, regular=True)
    text(d, (352, 277), f"{page}/8", 16)


def pack(im):
    if im.size != (400, 300):
        raise ValueError("Frame must be 400 x 300")
    p = list(im.getdata())
    if any(v not in range(4) for v in p):
        raise ValueError("Invalid pigment index")
    return bytes(
        (p[i] << 6) | (p[i + 1] << 4) | (p[i + 2] << 2) | p[i + 3]
        for i in range(0, len(p), 4)
    )


def unpack(data):
    if len(data) != 30000:
        raise ValueError("Frame must contain 30000 bytes")
    im, _ = canvas()
    im.putdata([(b >> s) & 3 for b in data for s in (6, 4, 2, 0)])
    return im


def condition(code):
    if code == 0:
        return "Clear skies"
    if code in (1, 2):
        return "Partly cloudy"
    if code == 3:
        return "Cloudy"
    if code in (45, 48):
        return "Fog"
    if code >= 95:
        return "Thunderstorms"
    if code in (71, 73, 75, 77, 85, 86):
        return "Snow"
    return "Rain / showers"


def weather_icon(d, x, y, code):
    if code <= 2:
        d.ellipse((x + 20, y + 5, x + 78, y + 63), fill=Y)
        for a in range(0, 360, 45):
            a = math.radians(a)
            d.line(
                (
                    x + 49 + 38 * math.cos(a),
                    y + 34 + 38 * math.sin(a),
                    x + 49 + 47 * math.cos(a),
                    y + 34 + 47 * math.sin(a),
                ),
                fill=B,
                width=3,
            )
    if code > 0:
        d.ellipse((x + 7, y + 43, x + 53, y + 79), fill=W, outline=B, width=3)
        d.ellipse((x + 31, y + 27, x + 83, y + 79), fill=W, outline=B, width=3)
        d.ellipse((x + 61, y + 47, x + 105, y + 79), fill=W, outline=B, width=3)
        d.rectangle((x + 24, y + 53, x + 86, y + 77), fill=W)
        d.line((x + 25, y + 79, x + 86, y + 79), fill=B, width=3)
    if code >= 51:
        for dx in (29, 54, 79):
            d.line((x + dx, y + 89, x + dx - 6, y + 100), fill=R, width=3)


def weather_pages(data, location="Local weather", source="Open-Meteo forecast"):
    c = data["current"]
    h = data["hourly"]
    daily = data["daily"]
    now = datetime.fromisoformat(c["time"])
    start = next((i for i, t in enumerate(h["time"]) if t >= c["time"]), 0)
    idx = list(range(start, min(start + 8, len(h["time"]))))
    im, d = canvas()
    text(d, (16, 8), location, 35, R)
    text(d, (17, 47), now.strftime("%A %d %B").upper(), 13, regular=True)
    d.line((16, 70, 384, 70), fill=B, width=2)
    d.rectangle((16, 82, 224, 173), fill=Y)
    text(d, (23, 68), f"{c['temperature_2m']:.0f}°", 101)
    weather_icon(d, 254, 85, c["weather_code"])
    text(d, (18, 179), condition(c["weather_code"]), 25)
    text(d, (18, 216), f"FEELS {c['apparent_temperature']:.0f}°", 15)
    text(d, (158, 216), f"WIND {c['wind_speed_10m']:.0f} km/h", 15)
    text(
        d,
        (18, 242),
        f"H {daily['temperature_2m_max'][0]:.0f}°   L {daily['temperature_2m_min'][0]:.0f}°",
        15,
    )
    text(d, (220, 242), "SUNSET " + daily["sunset"][0][11:16], 15)
    footer(d, source + " · " + now.strftime("%d %b %H:%M"), 1)
    out = [im]
    im, d = canvas()
    text(d, (16, 8), "A little fresh air.", 39)
    text(d, (17, 55), location.upper() + " / NEXT 8 HOURS", 13, regular=True)
    d.line((16, 79, 384, 79), fill=B, width=2)
    wet = [i for i in idx if h["precipitation_probability"][i] >= 50]
    text(
        d,
        (17, 88),
        ("Rain likely from " + h["time"][wet[0]][11:16])
        if wet
        else "Low rain risk ahead",
        26,
        R if wet else B,
    )
    text(d, (17, 121), "Chance of rain (%)", 13, regular=True)
    for j, i in enumerate(idx):
        x = 20 + j * 46
        p = h["precipitation_probability"][i]
        height = round(p * 0.7)
        d.rectangle((x, 225 - max(2, height), x + 29, 225), fill=R if p >= 50 else Y)
        text(d, (x + 3, 202 - height), str(p), 14)
        text(d, (x, 232), h["time"][i][11:13] + ":00", 12, regular=True)
    footer(d, source + " · " + now.strftime("%d %b %H:%M"), 2)
    out.append(im)
    return out


def art(seed=0):
    im, d = canvas()
    d.rectangle((0, 0, 399, 299), fill=Y)
    # Parametric op-art: mathematically exact interleaved curves, four pigments.
    d.ellipse((210, -40, 470, 220), fill=R)
    for i in range(28):
        pts = []
        for x in range(-5, 405, 2):
            y = (
                100
                + i * 5
                + 26 * math.sin(x / 70 + i * 0.12 + seed * 0.35)
                + 12 * math.sin(x / 31 + seed)
            )
            pts.append((x, y))
        d.line(pts, fill=B if i % 3 else W, width=2)
    d.rectangle((12, 10, 203, 78), fill=W)
    text(d, (20, 8), "PAPERPLANE", 35)
    text(d, (21, 49), "FOUR PIGMENTS. ENDLESS FORMS.", 10, regular=True)
    d.rectangle((12, 264, 388, 290), fill=W)
    text(
        d,
        (20, 269),
        "Generative print · turn the page, change the rhythm",
        12,
        regular=True,
    )
    return im


def convert_image(source):
    rgb = ImageOps.fit(
        ImageOps.exif_transpose(source).convert("RGB"),
        (400, 300),
        method=Image.Resampling.LANCZOS,
    )
    pal = Image.new("P", (1, 1))
    pal.putpalette(
        [channel for color in COLORS for channel in color] + list(COLORS[0]) * 252
    )
    im = rgb.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG)
    # Duplicate palette entries can have higher indices; normalize them.
    im.putdata([v if v < 4 else 0 for v in im.getdata()])
    return im
