#!/usr/bin/env python3
"""Malt die Bilder fuer Menues und Anzeige nach Content/OWG/UI. Braucht: pip install numpy pillow

  Tools/ui/paint.py                alles
  Tools/ui/paint.py scenes parts   nur diese Teile (scenes, parts, emblems, effects)

Ein Bild gleichen Namens aus ComfyUI ersetzt das gemalte: Epoch_Roman.png, Epoch_Medieval.png, Epoch_Norse.png,
Button_Normal.png und so weiter. Einfach in den Ordner legen und den Client neu packen.
"""
import json, math, sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Content/OWG/UI"
W, H = 2112, 1188  # 10 Prozent groesser als Full HD, damit sich die Ebenen gegeneinander verschieben koennen


# ---------------------------------------------------------------- Werkzeug
def noise(rng, width, height, cell, octaves=5, stretch=1.0, wrap=False, gain=0.5):
    """Weiches Rauschen von 0 bis 1. wrap: links und rechts sowie oben und unten passen aneinander."""
    total, weight, amplitude = np.zeros((height, width)), 0.0, 1.0
    for _ in range(octaves):
        nx, ny = max(2, int(width / (cell * stretch))), max(2, int(height / cell))
        grid = rng.random((ny, nx)).astype(np.float32)
        if wrap:
            grid = np.pad(grid, 2, mode="wrap")
            scale = (nx / width, ny / height)
            image = Image.fromarray(grid).resize((width, height), Image.BICUBIC,
                                                 box=(2, 2, 2 + scale[0] * width, 2 + scale[1] * height))
        else:
            image = Image.fromarray(grid).resize((width, height), Image.BICUBIC)
        total += np.asarray(image) * amplitude
        weight += amplitude
        amplitude *= gain
        cell = max(2.0, cell / 2)
    return np.clip(total / weight, 0, 1)


def rgb(text):
    return np.array([int(text[i:i + 2], 16) / 255 for i in (0, 2, 4)])


def gradient(stops, height=H, width=W):
    """stops: [(Hoehe 0 bis 1, Farbe)]"""
    y = np.linspace(0, 1, height)
    columns = [np.interp(y, [s[0] for s in stops], [rgb(s[1])[c] for s in stops]) for c in range(3)]
    return np.repeat(np.stack(columns, -1)[:, None], width, 1)


def blend(image, color, alpha):
    return image * (1 - alpha[..., None]) + np.asarray(color) * alpha[..., None]


def smooth(value, low, high):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def ridge(rng, base, height, cell, octaves=7, gain=0.5):
    """Hoehenlinie eines Bergrueckens in Bildpunkten von oben"""
    line = np.zeros(W)
    amplitude = 1.0
    for _ in range(octaves):
        count = max(3, int(W / cell) + 2)
        line += np.interp(np.linspace(0, count - 1, W), np.arange(count), rng.random(count)) * amplitude
        amplitude *= gain
        cell /= 2
    line = (line - line.min()) / (line.max() - line.min())
    return base - line * height


YY, XX = np.mgrid[0:H, 0:W].astype(np.float32)


def below(line):
    return np.clip(YY - line[None, :] + 0.5, 0, 1)


def shape(draw_function, scale=2, blur=0.0):
    """Zeichnet mit doppelter Aufloesung und liefert die Deckkraft"""
    image = Image.new("L", (W * scale, H * scale), 0)
    draw_function(ImageDraw.Draw(image), scale)
    image = image.resize((W, H), Image.LANCZOS)
    if blur:
        image = image.filter(ImageFilter.GaussianBlur(blur))
    return np.asarray(image) / 255.0


def soften(alpha, radius):
    return np.asarray(Image.fromarray((np.clip(alpha, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius))) / 255.0


def save(name, color, alpha=None):
    OUT.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(1)
    color = np.clip(color + (rng.random(color.shape[:2])[..., None] - 0.5) / 128, 0, 1)  # gegen Streifen in dunklen Verlaeufen
    pixels = (color * 255 + 0.5).astype(np.uint8)
    if alpha is None:
        Image.fromarray(pixels).save(OUT / f"{name}.jpg", quality=90)
    else:
        image = np.dstack((pixels, (np.clip(alpha, 0, 1) * 255 + 0.5).astype(np.uint8)))
        image[image[..., 3] == 0] = 0
        Image.fromarray(image, "RGBA").save(OUT / f"{name}.png", optimize=True)


def conifers(rng, line, count, low, high, seed_x=(0, W)):
    """Nadelbaeume, die auf der Linie stehen"""
    trees = [(rng.uniform(*seed_x), rng.uniform(low, high)) for _ in range(count)]

    def paint(draw, s):
        for x, size in trees:
            foot = float(line[int(np.clip(x, 0, W - 1))]) + 8
            draw.polygon([((x - size * .02) * s, foot * s), ((x + size * .02) * s, foot * s), (x * s, (foot - size) * s)], fill=255)
            levels = max(6, int(size / 9))
            for level in range(levels):
                t = level / levels
                y = foot - size * (0.08 + 0.92 * t)
                half = size * 0.23 * (1 - t) ** 0.85 * (0.8 + 0.4 * rng.random())
                drop = size * 0.10 * (1 - t * 0.6)
                draw.polygon([(x * s, (y - drop) * s), ((x - half) * s, (y + drop * .55) * s), ((x - half * .45) * s, (y + drop * .15) * s),
                              (x * s, (y + drop * .4) * s), ((x + half * .45) * s, (y + drop * .15) * s), ((x + half) * s, (y + drop * .6) * s)], fill=255)
    return shape(paint)


def cypress(draw, s, x, foot, size, rng):
    points = []
    for i in range(41):
        t = i / 40
        half = size * 0.085 * math.sin(math.pi * min(1, t * 0.93 + 0.07)) ** 0.6 * (1 - t * 0.25) * (0.88 + 0.24 * rng.random())
        points.append((x - half, foot - size * t))
    right = [(2 * x - px + rng.uniform(-1.5, 1.5), py) for px, py in reversed(points)]
    draw.polygon([(px * s, py * s) for px, py in points + right], fill=255)


# ---------------------------------------------------------------- Landschaften
def sky_clouds(rng, image, light, dark, cover, top=0.0, bottom=0.6, stretch=5.0):
    field = noise(rng, W, H, 150, 6, stretch)
    field = (field - field.mean()) / field.std()
    alpha = smooth(field, 1.1 - cover * 2, 2.2 - cover * 1.2) * smooth(YY / H, top, top + .12) * (1 - smooth(YY / H, bottom - .22, bottom))
    lit = np.clip((np.roll(field, -10, 0) - field) * 1.6 + .5, 0, 1)[..., None]
    return image * (1 - alpha[..., None]) + (np.asarray(light) * lit + np.asarray(dark) * (1 - lit)) * alpha[..., None]


def mountains(rng, image, line, dark, lit, haze, haze_amount, light_x, snow=None, snow_line=0.0):
    """Schattierter Bergruecken: Licht von der Seite light_x, unten im Dunst"""
    mask = below(line)
    depth = YY - line[None, :]
    rock = noise(rng, W, H, 90, 7, 1.3, gain=.62)
    # Grate: laufen schraeg vom Gipfel nach unten, eine Seite hell, eine dunkel
    folds = np.abs(noise(rng, W, H, 150, 6, .75, gain=.55) - .5) * 2
    slope = np.gradient(np.convolve(np.pad(line, 6, "edge"), np.ones(13) / 13, "valid"))
    ribs = np.sin(XX / 21 + rock * 26 + depth / 60) * .5 + .5
    shade = np.clip(.42 + slope[None, :] * .35 * light_x + (rock - .5) * 1.7 + (ribs - .5) * .28, 0, 1)
    color = np.asarray(dark) * (1 - shade[..., None]) + np.asarray(lit) * shade[..., None]
    if snow is not None:
        crest = np.roll(folds, -7, 1) - np.roll(folds, 7, 1)
        shade = np.clip(.5 + crest * 2.6 * light_x + (rock - .5) * .7, 0, 1)
        color = np.asarray(dark) * (1 - shade[..., None]) + np.asarray(lit) * shade[..., None]
        cover = smooth(snow_line - depth - (line[None, :] - line.min()) * .55 + (folds - .25) * 330, -60, 90) * smooth(shade, .18, .62)
        color = blend(color, snow, cover * (.55 + .45 * shade))
    fade = haze_amount * smooth(depth, 0, 330)
    color = blend(color, haze, np.clip(fade + haze_amount * .35, 0, 1))
    return blend(image, 0, mask * 0) * (1 - mask[..., None]) + color * mask[..., None]


def ground(rng, line, dark, light, cell=26):
    """Boden der vorderen Ebene mit etwas Struktur"""
    texture = noise(rng, W, H, cell, 6, 2.2, gain=.6)
    edge = np.exp(-np.clip(YY - line[None, :], 0, None) / 26)
    shade = np.clip((texture - .38) * 1.6 + edge * .55, 0, 1)[..., None]
    return np.asarray(dark) * (1 - shade) + np.asarray(light) * shade, below(line)


def grass(rng, line, count, low, high):
    blades = [(rng.uniform(0, W), rng.uniform(low, high), rng.uniform(-.35, .35)) for _ in range(count)]

    def paint(draw, s):
        for x, size, lean in blades:
            foot = float(line[int(np.clip(x, 0, W - 1))]) + 5
            draw.polygon([((x - 1.6) * s, foot * s), ((x + 1.6) * s, foot * s), ((x + lean * size) * s, (foot - size) * s)], fill=255)
    return shape(paint)


def layer(parts):
    """Setzt Teile (Farbe, Deckkraft) von hinten nach vorn zu einer durchsichtigen Ebene zusammen"""
    color, alpha = np.zeros((H, W, 3)), np.zeros((H, W))
    for part, cover in parts:
        part = np.broadcast_to(np.asarray(part, float), (H, W, 3))
        total = cover + alpha * (1 - cover)
        color = np.where(total[..., None] > 1e-4, (part * cover[..., None] + color * (alpha * (1 - cover))[..., None]) / np.maximum(total, 1e-4)[..., None], 0)
        alpha = total
    return color, alpha


def roman():
    rng = np.random.default_rng(11)
    sun_x, sun_y = W * .68, H * .50
    image = gradient([(0, "241a3c"), (.18, "56305a"), (.34, "a84f52"), (.46, "e98a4e"), (.56, "ffc777"), (.7, "ffd79a"), (1, "e0a070")])
    image = sky_clouds(rng, image, rgb("ffb072"), rgb("6b3550"), .52, .02, .56)
    away = np.hypot(XX - sun_x, (YY - sun_y) * 1.05)
    image = image + rgb("ffb45a") * (np.exp(-away / 260) * .40)[..., None] + rgb("ff8a3c") * (np.exp(-away / 760) * .30)[..., None]
    image = blend(image, rgb("fff3cf"), smooth(-away, -60, -52))
    for base, height, dark, lit, amount in ((.63, 120, "8a5064", "d08870", .72), (.70, 100, "643c50", "b26a58", .55)):
        image = mountains(rng, image, ridge(rng, H * base, height, 620, 7, .47), rgb(dark), rgb(lit), rgb("f0a878"), amount, -1)
    save("Layer_Roman_0", image)

    # Aquaedukt und Tempel auf einem Huegel
    hill = ridge(rng, H * .80, 60, 900, 5, .38) + 30 * np.sin(np.linspace(-.4, 2.8, W))
    top, tier, foot = H * .475, H * .555, H * .86

    def aqueduct(draw, s):
        draw.rectangle([0, top * s, W * 1.0 * s, (top + 15) * s], fill=255)
        draw.rectangle([0, (top + 15) * s, W * s, (tier + 12) * s], fill=255)
        draw.rectangle([0, tier * s, W * s, foot * s], fill=255)
        for i in range(-1, 60):  # kleine Boegen oben
            x = i * 47 + 8
            draw.rectangle([x * s, (top + 45) * s, (x + 29) * s, (tier - 6) * s], fill=0)
            draw.pieslice([x * s, (top + 30) * s, (x + 29) * s, (top + 60) * s], 180, 360, fill=0)
        for i in range(-1, 20):  # grosse Boegen unten
            x = i * 141 + 16
            draw.rectangle([x * s, (tier + 85) * s, (x + 101) * s, foot * s], fill=0)
            draw.pieslice([x * s, (tier + 34) * s, (x + 101) * s, (tier + 136) * s], 180, 360, fill=0)
    ruin = shape(aqueduct)
    broken = ridge(rng, H * .60, 1, 60, 5) * 0 + np.where(np.arange(W) < W * .47, -1, np.interp(np.arange(W), [W * .47, W * .52, W * .56], [top - 5, tier + 30, H]))
    broken = broken + (noise(rng, W, 2, 20, 4)[0] - .5) * 90 * (np.arange(W) > W * .46)
    ruin = ruin * below(broken)
    stone = noise(rng, W, H, 34, 6, 1.6, gain=.65)
    courses = (np.mod(YY, 15) < 1.4) * .22 + (np.mod(XX + (YY // 15 % 2) * 21, 42) < 1.4) * .16
    glow = np.exp(-np.abs(XX - sun_x) / 900)
    wall = rgb("4a2c38") * (1 - .55 * stone[..., None]) + rgb("d98c5c") * (np.clip(stone * 1.3 - .3 - courses, 0, 1) * (.35 + .5 * glow))[..., None]

    tx, ty = W * .83, float(hill[int(W * .83)]) + 6

    def temple(draw, s):
        for step in range(4):
            draw.rectangle([(tx - 178 + step * 9) * s, (ty - 9 * step - 9) * s, (tx + 178 - step * 9) * s, (ty - 9 * step + 6) * s], fill=255)
        for i in range(8):
            x = tx - 138 + i * 39.4
            draw.polygon([((x - 9) * s, (ty - 36) * s), ((x + 9) * s, (ty - 36) * s), ((x + 7) * s, (ty - 160) * s), ((x - 7) * s, (ty - 160) * s)], fill=255)
            draw.rectangle([(x - 12) * s, (ty - 167) * s, (x + 12) * s, (ty - 158) * s], fill=255)
        draw.rectangle([(tx - 156) * s, (ty - 186) * s, (tx + 156) * s, (ty - 166) * s], fill=255)
        draw.polygon([((tx - 166) * s, (ty - 186) * s), ((tx + 166) * s, (ty - 186) * s), (tx * s, (ty - 240) * s)], fill=255)
    temple_mask = shape(temple)
    flutes = np.sin((XX - tx) * 1.55) * .5 + .5
    temple_color = rgb("3a2230") * (1 - .3 * flutes[..., None]) + rgb("e89058") * (np.clip((XX - tx) * -.0022 + .22 + (stone - .5) * .5, 0, 1) * .6)[..., None]
    earth, earth_mask = ground(rng, hill, rgb("33202a"), rgb("a8604a"))
    trees = shape(lambda d, s: [cypress(d, s, x, float(hill[int(x)]) + 8, size, rng) for x, size in
                                ((W * .60, 190), (W * .625, 235), (W * .647, 170), (W * .945, 250), (W * .972, 200), (W * .10, 180), (W * .125, 220))])
    save("Layer_Roman_1", *layer([(wall, ruin), (temple_color, temple_mask), (rgb("2a1a26"), trees), (earth, earth_mask)]))

    # Vordergrund: Saeulen, Graeser
    front = ridge(rng, H * .955, 40, 700, 6, .42)

    def columns(draw, s):
        for x, size, wide, whole in ((W * .055, 760, 44, True), (W * .165, 420, 40, False), (W * .955, 600, 42, False)):
            base = float(front[int(x)]) + 12
            draw.rectangle([(x - wide * 1.35) * s, (base - 26) * s, (x + wide * 1.35) * s, base * s], fill=255)
            draw.rounded_rectangle([(x - wide * 1.2) * s, (base - 50) * s, (x + wide * 1.2) * s, (base - 24) * s], 12 * s, fill=255)
            head = base - size
            draw.polygon([((x - wide) * s, (base - 48) * s), ((x + wide) * s, (base - 48) * s), ((x + wide * .86) * s, head * s), ((x - wide * .86) * s, head * s)], fill=255)
            if whole:
                draw.polygon([((x - wide * .86) * s, (head + 2) * s), ((x + wide * .86) * s, (head + 2) * s), ((x + wide * 1.45) * s, (head - 58) * s), ((x - wide * 1.45) * s, (head - 58) * s)], fill=255)
                draw.rectangle([(x - wide * 1.6) * s, (head - 84) * s, (x + wide * 1.6) * s, (head - 56) * s], fill=255)
            else:
                draw.polygon([((x - wide) * s, (head - 1) * s), ((x - wide * .2) * s, (head + 48) * s), ((x + wide * .3) * s, (head + 14) * s), ((x + wide) * s, (head + 74) * s), ((x + wide * 1.2) * s, (head - 9) * s)], fill=0)
    column_mask = shape(columns)
    column_shade = np.zeros((H, W))
    for x, wide in ((W * .055, 44), (W * .165, 40), (W * .955, 42)):
        u = (XX - x) / wide
        near = np.abs(u) < 1.7
        column_shade = np.where(near, np.clip(.24 + .55 * np.exp(-((u - .72) / .34) ** 2) + .15 * np.sin(np.arcsin(np.clip(u, -1, 1)) * 11), 0, 1), column_shade)
    column_color = rgb("20131c") * (1 - column_shade[..., None]) + rgb("c9784e") * (column_shade * (.65 + .5 * stone))[..., None]
    earth, earth_mask = ground(rng, front, rgb("140d14"), rgb("5a3430"))
    save("Layer_Roman_2", *layer([(column_color, column_mask), (earth, earth_mask), (rgb("1a1016"), grass(rng, front, 1500, 14, 62))]))


def medieval():
    rng = np.random.default_rng(23)
    moon_x, moon_y = W * .27, H * .20
    image = gradient([(0, "0a1226"), (.25, "1b2c4c"), (.45, "41557a"), (.60, "8d8296"), (.68, "c79a88"), (1, "8a7688")])
    stars = rng.random((H, W))
    image = image + (np.asarray(Image.fromarray(((stars > .99965) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.8))) / 90 * np.clip(1 - YY / H * 2.2, 0, 1))[..., None]
    away = np.hypot(XX - moon_x, YY - moon_y)
    image = image + rgb("b8c8f0") * (np.exp(-away / 150) * .5 + np.exp(-away / 480) * .16)[..., None]
    craters = noise(rng, W, H, 26, 4)
    image = blend(image, rgb("f4f0e2"), smooth(-away, -47, -44) * 1.0) - (smooth(-away, -47, -44) * smooth(craters, .5, .75) * .16)[..., None]
    image = sky_clouds(rng, image, rgb("9fb0d4"), rgb("2c3654"), .50, .04, .62)
    for base, height, dark, lit, amount in ((.66, 170, "39486c", "7f8cb0", .66), (.73, 130, "26344f", "5d6c8c", .5)):
        image = mountains(rng, image, ridge(rng, H * base, height, 560, 7, .5), rgb(dark), rgb(lit), rgb("9a94ac"), amount, 1)
    save("Layer_Medieval_0", image)

    x_axis = np.arange(W)
    hill = ridge(rng, H * .86, 34, 420, 6, .45) - 210 * np.exp(-((x_axis - W * .66) / 330) ** 2) - 60 * np.exp(-((x_axis - W * .2) / 420) ** 2)
    cx, cy = W * .66, H * .665
    towers = [(-262, 200, 34, True), (-160, 262, 30, False), (-74, 330, 42, True), (52, 290, 36, False), (128, 390, 46, True), (232, 230, 32, False), (300, 170, 28, True)]

    def castle(draw, s):
        def box(x1, y1, x2, y2):
            draw.rectangle([(cx + x1) * s, (cy - y2) * s, (cx + x2) * s, (cy - y1) * s], fill=255)

        def battlements(x1, x2, y, step=15):
            position = x1
            while position < x2 - 4:
                box(position, y, min(position + step * .56, x2), y + 13)
                position += step
        box(-290, -120, 320, 118)
        battlements(-290, 320, 118)
        box(-120, 60, 190, 206)
        battlements(-120, 190, 206)
        for x, height, half, roof in towers:
            box(x - half, -110, x + half, height)
            box(x - half - 6, height - 16, x + half + 6, height + 2)
            if roof:
                draw.polygon([((cx + x - half - 10) * s, (cy - height) * s), ((cx + x + half + 10) * s, (cy - height) * s), ((cx + x) * s, (cy - height - half * 2.9) * s)], fill=255)
                draw.line([((cx + x) * s, (cy - height - half * 2.9) * s), ((cx + x) * s, (cy - height - half * 2.9 - 34) * s)], fill=255, width=2 * s)
                draw.polygon([((cx + x) * s, (cy - height - half * 2.9 - 34) * s), ((cx + x + 36) * s, (cy - height - half * 2.9 - 25) * s), ((cx + x) * s, (cy - height - half * 2.9 - 15) * s)], fill=255)
            else:
                battlements(x - half - 6, x + half + 6, height + 2, 13)
    castle_mask = shape(castle)
    stone = noise(rng, W, H, 24, 6, 1.5, gain=.65)
    shade = np.full((H, W), .34)
    for x, height, half, _ in towers:  # Runde Tuerme: vom Mond links beleuchtet
        u = (XX - cx - x) / (half + 8)
        shade = np.where((np.abs(u) < 1) & (YY > cy - height - half * 3), np.clip(.62 - .5 * u - .32 * u * u, 0, 1), shade)
    courses = (np.mod(YY, 11) < 1.2) * .16 + (np.mod(XX + (YY // 11 % 2) * 11, 22) < 1.2) * .10
    castle_color = rgb("161c2e") * (1 - shade[..., None]) + rgb("7d8bb2") * (np.clip(shade * (.6 + .8 * stone) - courses, 0, 1))[..., None]
    windows = [(x + dx, y) for x, height, half, _ in towers for dx in (-half * .4, half * .4) for y in range(40, height - 24, 52) if rng.random() < .62]

    def lights(draw, s):
        for x, y in windows:
            draw.rectangle([(cx + x - 3.6) * s, (cy - y - 8) * s, (cx + x + 3.6) * s, (cy - y + 6) * s], fill=255)
            draw.pieslice([(cx + x - 3.6) * s, (cy - y - 12) * s, (cx + x + 3.6) * s, (cy - y - 4) * s], 180, 360, fill=255)
    window_mask = shape(lights)
    window_glow = soften(window_mask, 11) * 2.4 * castle_mask
    earth, earth_mask = ground(rng, hill, rgb("121a26"), rgb("46546c"))
    forest = conifers(rng, hill + 16, 210, 40, 104)
    keep = soften((np.abs(XX - cx) < 285).astype(float), 26) * .0
    parts = [(castle_color, castle_mask), (rgb("ff9d3c"), np.clip(window_glow, 0, .7)), (rgb("ffdf96"), window_mask), (earth, earth_mask), (rgb("0f1824"), forest * (1 - keep))]
    color, alpha = layer(parts)
    mist = smooth(YY, H * .70, H * .92) * (.35 + .5 * noise(rng, W, H, 120, 4, 4)) * alpha
    save("Layer_Medieval_1", blend(color, rgb("7f86a4"), np.clip(mist, 0, .62)), alpha)

    front = ridge(rng, H * .965, 36, 560, 6, .45)
    trees = conifers(rng, front + 16, 13, 420, 800, (-60, W * .20)) + conifers(rng, front + 16, 10, 360, 700, (W * .84, W + 60)) + conifers(rng, front + 12, 26, 60, 190)
    earth, earth_mask = ground(rng, front, rgb("070b12"), rgb("223042"))
    bark = rgb("0a1018") + rgb("2b3d56") * (np.clip(noise(rng, W, H, 9, 3) - .5, 0, 1) * .9)[..., None]
    save("Layer_Medieval_2", *layer([(bark, np.clip(trees, 0, 1)), (earth, earth_mask), (rgb("080d14"), grass(rng, front, 1500, 12, 48))]))


def norse():
    rng = np.random.default_rng(37)
    shore = H * .735
    image = gradient([(0, "040a18"), (.3, "0a1c34"), (.5, "123a50"), (.62, "2a6470"), (.74, "4c8890"), (1, "4c8890")])
    stars = rng.random((H, W))
    image = image + (np.asarray(Image.fromarray(((stars > .9993) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.8))) / 80 * np.clip(1.1 - YY / H * 2, 0, 1))[..., None]
    # Polarlicht: Vorhaenge entlang geschwungener Linien
    for base, amplitude, tall, color, power, phase in ((.40, 90, 330, "3dffb0", .62, .4), (.33, 120, 380, "33e0c8", .42, 2.3), (.27, 80, 300, "8a6bff", .34, 4.0)):
        line = H * base + amplitude * np.sin(XX[0] / 330 + phase) + amplitude * .5 * np.sin(XX[0] / 137 + phase * 2)
        rays = np.repeat(noise(rng, W, 4, 34, 5, 1.0, gain=.7)[1][None], H, 0) ** 1.6 * 1.9
        height = line[None] - YY
        curtain = np.where(height > 0, np.exp(-height / (tall * (.35 + .5 * rays))), np.exp(height / 14)) * rays
        image = image + rgb(color) * (curtain * power * (.55 + .45 * np.sin(XX / 520 + phase)))[..., None]
    for base, height, cell, dark, lit, amount, snow_line in ((.70, 330, 520, "20384c", "5e8494", .5, 330), (.735, 230, 380, "122838", "3f6272", .3, 210)):
        line = np.minimum(ridge(rng, H * base, height, cell, 8, .52) + 150 * np.exp(-((np.arange(W) - W * .5) / 260) ** 2), shore)
        image = mountains(rng, image, line, rgb(dark), rgb(lit), rgb("4f8a94"), amount, -1, rgb("d4eef0"), snow_line)
    # Fjord: gespiegelter Himmel mit Wellen
    top = int(shore)
    rows = np.arange(H - top)
    ripple = (noise(rng, W, H - top, 7, 4, 14) - .5) * (6 + rows[:, None] * .26)
    source_y = np.clip(top - 1 - rows[:, None] * 1.35 + ripple * 1.6, 0, top - 1).astype(int)
    source_x = np.clip(np.arange(W)[None] + ripple, 0, W - 1).astype(int)
    water = image[source_y, source_x] * .72
    glints = smooth(noise(rng, W, H - top, 6, 3, 22), .66, .80) * .22
    water = water * (1 - .35 * (rows[:, None, None] / (H - top))) + rgb("9fe8dc") * glints[..., None]
    image[top:] = water
    image = blend(image, rgb("8cc4c4"), np.exp(-np.abs(YY - shore) / 22) * .38)
    save("Layer_Norse_0", image)

    # Langschiff
    bx, by, k = W * .60, H * .835, 1.32

    def curve(points, steps=30):
        result = []
        for (ax, ay), (qx, qy), (ex, ey) in points:
            for i in range(steps + 1):
                t = i / steps
                result.append(((1 - t) ** 2 * ax + 2 * t * (1 - t) * qx + t * t * ex, (1 - t) ** 2 * ay + 2 * t * (1 - t) * qy + t * t * ey))
        return result

    def at(points, s):
        return [((bx + x * k) * s, (by + y * k) * s) for x, y in points]
    hull_line = curve([((-262, -150), (-236, -34), (-150, -24)), ((-150, -24), (0, -8), (150, -24)), ((150, -24), (236, -34), (262, -158)),
                       ((262, -158), (252, 10), (120, 34)), ((120, 34), (0, 48), (-120, 34)), ((-120, 34), (-252, 10), (-262, -150))])

    def hull(draw, s):
        draw.polygon(at(hull_line, s), fill=255)
        # Drachenkopf vorn, Schwanz hinten
        draw.line(at(curve([((262, -152), (268, -196), (292, -206))]), s), fill=255, width=int(13 * k * s))
        draw.polygon(at([(278, -218), (300, -224), (332, -206), (338, -196), (306, -194), (290, -188), (276, -196)], s), fill=255)
        draw.polygon(at([(282, -216), (270, -238), (294, -221)], s), fill=255)
        draw.line(at(curve([((-262, -148), (-268, -190), (-240, -200)), ((-240, -200), (-222, -204), (-228, -184))]), s), fill=255, width=int(9 * k * s))

    def rig(draw, s):
        draw.line(at([(0, -20), (0, -330)], s), fill=255, width=int(8 * k * s))
        draw.line(at([(-142, -302), (142, -306)], s), fill=255, width=int(7 * k * s))
        for end in ((-240, -110), (240, -118)):
            draw.line(at([(0, -326), end], s), fill=190, width=int(1.6 * k * s))
        for i in range(9):  # Ruder
            x = -128 + i * 32
            draw.line(at([(x, -14), (x - 34, 58)], s), fill=255, width=int(3 * k * s))
    sail_line = [(-136, -300), (136, -304)] + curve([((136, -304), (172, -200), (128, -92)), ((128, -92), (0, -62), (-122, -90)), ((-122, -90), (-92, -200), (-136, -300))])
    sail_mask = shape(lambda d, s: d.polygon(at(sail_line, s), fill=255))
    u, v = (XX - bx) / k, (YY - by) / k
    stripes = smooth(np.sin((u + 16 * np.sin((v + 90) / 66)) / 13.6), -.12, .12)
    folds = .62 + .3 * np.sin(u / 23 + v / 70) + .22 * np.clip((u + 100) / 240, 0, 1)
    sail_color = (rgb("8e2822") * (1 - stripes[..., None]) + rgb("d8c8a4") * stripes[..., None]) * np.clip(folds, .3, 1.1)[..., None] * .82
    planks = np.clip(.45 + .3 * np.sin((v - u * u * .00045) / 3.3) + (noise(rng, W, H, 16, 4, 5) - .5), 0, 1)
    hull_color = rgb("17110f") * (1 - planks[..., None]) + rgb("6a4630") * planks[..., None]

    shields, bosses, colors = np.zeros((H, W)), np.zeros((H, W)), np.zeros((H, W, 3))
    for i in range(11):
        sx, sy = -152 + i * 30.4, -22 + 10 * (1 - abs(i - 5) / 5)
        away = np.hypot(u - sx, v - sy)
        disc = np.clip(16.5 - away, 0, 1)
        half = ((np.arctan2(v - sy, u - sx) / (math.pi / 2)) % 2 < 1)
        pair = (("a83026", "d9c9a0"), ("26456e", "d9b04c"), ("2f5a3c", "d9c9a0"))[i % 3]
        tone = np.where(half[..., None], rgb(pair[0]), rgb(pair[1])) * np.clip(1.05 - (away / 16.5) ** 4 * .6, 0, 1)[..., None]
        colors = np.where(disc[..., None] > 0, tone, colors)
        shields, bosses = np.maximum(shields, disc), np.maximum(bosses, np.clip(5 - away, 0, 1))
    lantern = np.hypot(u + 196, v + 92)
    parts = [(rgb("1a1210"), shape(rig)), (sail_color, sail_mask), (hull_color, shape(hull)), (colors, shields), (rgb("b8bcc0"), bosses),
             (rgb("ff9a3a"), np.exp(-lantern / 24) * .8), (rgb("ffe9b0"), np.clip(6 - lantern, 0, 1))]
    color, alpha = layer(parts)
    alpha = alpha * (1 - smooth(YY, by + 28 * k, by + 40 * k))
    mirrored_rows = np.clip(2 * (by + 34 * k) - YY, 0, H - 1).astype(int)
    waves = ((noise(rng, W, H, 6, 3, 14) - .5) * 26).astype(int)
    columns = np.clip(np.arange(W)[None] + waves, 0, W - 1)
    mirror = alpha[mirrored_rows, columns] * (YY > by + 26 * k) * np.exp(-np.clip(YY - by - 30 * k, 0, None) / 120) * .6
    save("Layer_Norse_1", *layer([(color[mirrored_rows, columns] * .5, mirror), (color, alpha)]))

    front = ridge(rng, H * .975, 60, 520, 7, .5) - 150 * np.exp(-((np.arange(W) - W * .02) / 300) ** 2) - 120 * np.exp(-((np.arange(W) - W * .98) / 240) ** 2)
    earth, earth_mask = ground(rng, front, rgb("06101a"), rgb("2a4654"), 40)
    snow_cover = smooth(noise(rng, W, H, 60, 5, 2.5), .46, .60) * np.exp(-np.clip(YY - front[None], 0, None) / 46)
    earth = blend(earth, rgb("a9cdd4"), np.clip(snow_cover, 0, .8))
    trees = conifers(rng, front + 18, 9, 380, 760, (-50, W * .17)) + conifers(rng, front + 18, 8, 340, 660, (W * .87, W + 50))
    trees = np.clip(trees, 0, 1)
    frost = np.clip(noise(rng, W, H, 11, 3) - .52, 0, 1) * 1.5 * np.clip(trees - np.roll(trees, 6, 0) + .28, 0, 1)
    save("Layer_Norse_2", *layer([(rgb("07131c") + rgb("9ccad0") * frost[..., None], trees), (earth, earth_mask)]))


# ---------------------------------------------------------------- Rahmen, Knoepfe, Leisten
def materials():
    rng = np.random.default_rng(5)
    size = 512
    y, x = np.mgrid[0:size, 0:size].astype(float)

    def mix(value, *stops):
        points = np.linspace(0, 1, len(stops))
        return np.stack([np.interp(value, points, [rgb(s)[c] for s in stops]) for c in range(3)], -1)
    result = {}
    wave = noise(rng, size, size, 128, 4, 2, True)
    grain = noise(rng, size, size, 5, 4, 26, True, .6)
    rings = .5 + .5 * np.sin((y / size * 8 + wave * 2.2) * 2 * np.pi)
    boards = np.minimum(np.mod(y, 128), 128 - np.mod(y, 128))
    wood = np.clip(grain * .75 + rings * .25, 0, 1) * (.35 + .65 * np.clip(boards / 5, 0, 1))
    result["Wood"] = mix(wood, "120b07", "3a2416", "6b452a")
    scratches = noise(rng, size, size, 6, 4, 9, True, .6)
    patina = noise(rng, size, size, 90, 6, 1, True, .6)
    result["Bronze"] = mix(np.clip(scratches * .6 + patina * .55 - .08, 0, 1), "3a2410", "8a5e26", "d9a94e", "ffe2a0")
    result["Iron"] = mix(np.clip(scratches * .5 + patina * .5, 0, 1), "15171a", "3a3e44", "7c828a")
    pores = noise(rng, size, size, 14, 5, 1, True, .7)
    result["Leather"] = mix(np.clip(pores * .8 + patina * .35 - .1, 0, 1), "1c0f0a", "472a1b", "7a4c30")
    result["Parchment"] = mix(np.clip(patina * .7 + scratches * .3, 0, 1), "9a7f54", "cdb485", "eadbb2")
    cracks = np.abs(noise(rng, size, size, 70, 5, 1, True, .55) - .5)
    result["Stone"] = mix(np.clip(pores * .6 + patina * .4, 0, 1) * (.55 + .45 * smooth(cracks, 0, .03)), "14161a", "3b3f46", "72777f")
    return result


def part(rim, fill, width, height, radius=12, rim_width=12, brightness=1.0, tint="FFFFFF", tint_strength=0.0, glow="", pressed=False, rivets=False):
    """Dieselbe Rechnung wie OWGPart in Tools/comfyui/owg_nodes, nur mit numpy"""
    margin = 8.0 if glow else 1.0
    y, x = np.mgrid[0:height, 0:width] + .5
    y, x = y - height / 2, x - width / 2
    half_x, half_y = width / 2 - margin, height / 2 - margin
    radius = min(radius, half_x, half_y)
    qx, qy = np.abs(x) - half_x + radius, np.abs(y) - half_y + radius
    corner = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))
    dist = corner + np.minimum(np.maximum(qx, qy), 0) - radius
    in_corner = (qx > 0) & (qy > 0)
    gx = np.where(in_corner, qx / np.maximum(corner, 1e-4), qx >= qy) * np.sign(x)
    gy = np.where(in_corner, qy / np.maximum(corner, 1e-4), qx < qy) * np.sign(y)
    light = -(0.6 * gx + 0.8 * gy) * (-1 if pressed else 1)

    def tile(material, size):
        small = np.asarray(Image.fromarray((material * 255).astype(np.uint8)).resize((size, size), Image.LANCZOS)) / 255.0
        return np.tile(small, (-(-height // size), -(-width // size), 1))[:height, :width]
    color, alpha = np.zeros((height, width, 3)), np.zeros((height, width))
    inside = np.clip(.5 - dist, 0, 1)
    if fill is not None:
        shade = 1 - .55 * np.exp(np.minimum(dist + rim_width, 0) / 14)
        if pressed:
            shade = shade * (1 - .3 * np.exp(-np.maximum(y + half_y - rim_width, 0) / 18))
        color, alpha = tile(fill, 512) * shade[..., None], inside
    if rim_width:
        depth = np.clip(-dist / rim_width, 0, 1)
        shade = 1 + .75 * np.cos(np.pi * depth) * light
        shade = shade * (.35 + .65 * np.clip(np.minimum(depth, 1 - depth) * rim_width / 2, 0, 1))
        mask = inside * np.clip(dist + rim_width + .5, 0, 1)
        if rivets:
            size = rim_width * .36
            offset = max(rim_width / 2, radius * .3 + rim_width * .35)
            rx, ry = np.abs(x) - half_x + offset, np.abs(y) - half_y + offset
            away = np.hypot(rx, ry)
            bump = (rx * np.sign(x) * -.6 + ry * np.sign(y) * -.8) / size
            rivet, ring = np.clip(size + .5 - away, 0, 1), np.clip(size * 1.35 + .5 - away, 0, 1)
            shade = shade * (1 - .6 * ring) * (1 - rivet) + (1.25 + .7 * bump) * rivet
            mask = np.maximum(mask, ring)
        color = color * (1 - mask[..., None]) + tile(rim, 256) * shade[..., None] * mask[..., None]
        alpha = np.maximum(alpha, mask)
    if tint_strength:
        gray = color @ np.array([.2126, .7152, .0722])
        level = np.clip(gray / max(gray[alpha > .5].mean(), 1e-3), 0, 2.5)[..., None]
        color = color * (1 - tint_strength) + level * rgb(tint) * tint_strength
    color = np.clip(color * brightness, 0, 1)
    if glow:
        halo = np.exp(-np.maximum(dist, 0) / 3) * (1 - alpha) * np.clip(1 - dist / margin, 0, 1)
        color = np.where((alpha > 0)[..., None], color * alpha[..., None] + rgb(glow) * (1 - alpha[..., None]), rgb(glow))
        alpha = alpha + halo * (dist > 0)
    return color, np.clip(alpha, 0, 1)


def parts():
    settings = json.loads((ROOT / "Tools/comfyui/prompts.json").read_text())["sections"]["UI_Parts"]
    material = materials()
    for name, values in settings["prompts"].items():
        values = dict(values)
        fill = values.pop("fill")
        save(name, *part(material[values.pop("rim", settings["rim"])], material[fill] if fill else None, **values))


def emblems():
    """Ein Schild je Epoche"""
    size = 512
    material = materials()
    y, x = np.mgrid[0:size, 0:size].astype(float)
    x, y = (x - size / 2) / (size / 2), (y - size / 2) / (size / 2)

    def tile(name):
        return np.asarray(Image.fromarray((material[name] * 255).astype(np.uint8)).resize((size, size))) / 255.0

    def paint(name, inside, base, metal):
        """inside: Abstand zum Rand (innen positiv), metal: Deckkraft der Beschlaege"""
        edge = smooth(inside, .0, .012)
        rim = edge * (1 - smooth(inside, .055, .066))
        cover = np.clip(np.maximum(metal, rim), 0, 1)
        height = soften(cover, 5)
        gy, gx = np.gradient(height)
        light = np.clip(.78 - (gx * .6 + gy * .8) * 22, .15, 2.0)
        dome = np.clip(1.12 - .5 * (x * .7 + y * .6) - .35 * (x * x + y * y), .25, 1.5)
        shadow = 1 - .5 * np.clip(soften(cover, 9) - cover, 0, 1)
        color = base * (dome * shadow)[..., None] * (1 - cover[..., None]) + tile("Bronze") * (light * (.55 + .45 * dome))[..., None] * cover[..., None]
        save(name, color, edge)

    def disc(cx, cy, radius):
        return smooth(radius - np.hypot(x - cx, y - cy), 0, .012)

    def band(value, half):
        return smooth(half - np.abs(value), 0, .012)
    leather = tile("Leather").mean(-1, keepdims=True)
    leather = .45 + .55 * leather / leather.mean()

    inside = np.minimum(.60 - np.abs(x), .94 - np.abs(y) - .05 * x * x)  # Scutum
    angle, away = np.arctan2(y, x), np.hypot(x, y)
    wings = np.zeros_like(x)
    for side in (-1, 1):
        for i in range(4):
            wings = np.maximum(wings, band(y - side * (.30 + i * .115 - .55 * np.abs(x) * (.55 + i * .18)), .024) * smooth(np.abs(x), .05, .06) * smooth(.45 - i * .045 - np.abs(x), 0, .02))
        wings = np.maximum(wings, band(x + .06 * np.sin((y - side * .55) * 17), .026) * smooth(side * y, .2, .22) * smooth(.80 - side * y, 0, .02))
    paint("Emblem_Roman", inside, leather * rgb("8e1f1c"), np.maximum(disc(0, 0, .17), wings) * smooth(inside, .08, .10))

    lower = np.clip((y + .1) / 1.0, 0, 1)  # Ritterschild
    inside = np.minimum(np.minimum(.72 * np.sqrt(np.clip(1 - lower ** 2.1, 0, 1)) - np.abs(x), y + .86), .9 - y)
    quarter = (x > 0) ^ (y > -.12)
    base = np.where(quarter[..., None], leather * rgb("1f3f7c"), leather * rgb("c9bfa4") * .9)
    cross = np.maximum(band(x, .055), band(y + .12, .055))
    lily = np.zeros_like(x)
    for cx, cy in ((.34, -.48), (-.31, .18)):
        lily = np.maximum(lily, np.maximum.reduce([smooth(.075 - np.abs(x - cx) - np.abs(y - cy + .02) * .42, 0, .012), disc(cx - .085, cy + .01, .046), disc(cx + .085, cy + .01, .046),
                                                  band(y - cy - .07, .015) * smooth(.10 - np.abs(x - cx), 0, .012), smooth(.045 - np.abs(x - cx) * .7, 0, .012) * smooth(.15 - (y - cy), 0, .02) * smooth(y - cy, .07, .08)]))
    paint("Emblem_Medieval", inside, base, np.maximum(cross, lily) * smooth(inside, .04, .06))

    inside = .92 - away  # Rundschild
    swirl = np.sin(4 * (angle + away * 1.5)) > 0
    boards = .82 + .18 * smooth(np.abs(np.mod(x + 5, .23) - .115), .1, .112) * -1 + .18
    base = np.where(swirl[..., None], leather * rgb("c78f2c"), leather * rgb("23323c")) * boards[..., None]
    studs = np.zeros_like(x)
    for i in range(16):
        studs = np.maximum(studs, disc(math.cos(i * math.pi / 8) * .80, math.sin(i * math.pi / 8) * .80, .024))
    knot = band(away - .37, .017) + band(away - .30 - .035 * np.sin(8 * angle), .014)
    paint("Emblem_Norse", inside, base, np.clip(np.maximum(np.maximum(disc(0, 0, .22), studs), knot), 0, 1))


def effects():
    rng = np.random.default_rng(9)
    fog = noise(rng, 1024, 256, 100, 6, 2.2, True, .55)
    y = np.linspace(-1, 1, 256)[:, None]
    save("Fog", np.ones((256, 1024, 3)), smooth(fog, .36, .78) * np.clip(1 - y * y, 0, 1) ** 1.3)
    y, x = np.mgrid[0:64, 0:64] / 31.5 - 1
    away = np.hypot(x, y)
    save("Spark", np.ones((64, 64, 3)), np.exp(-away ** 2 * 26) + np.clip(1 - away, 0, 1) ** 2 * .35)
    y, x = np.mgrid[0:360, 0:640]
    x, y = x / 320 - 1, y / 180 - 1
    save("Vignette", np.zeros((360, 640, 3)), smooth(np.hypot(x * .82, y * .92), .55, 1.35) * .82)
    y, x = np.mgrid[0:32, 0:512]
    x = np.abs(x / 256 - 1)
    line = np.clip(1 - np.abs(y - 15.5) / (1.6 * (1 - x) + .4), 0, 1) * (1 - x) ** .6
    gem = smooth(9 - np.abs(np.mgrid[0:32, 0:512][1] - 255.5) - np.abs(y - 15.5), 0, 1.5)
    save("Divider", rgb("d9a94e") * (1.15 - .4 * (y / 32))[..., None], np.maximum(line, gem))


STEPS = {"scenes": lambda: [step() for step in (roman, medieval, norse)], "parts": parts, "emblems": emblems, "effects": effects}
if __name__ == "__main__":
    for key in sys.argv[1:] or STEPS:
        STEPS[key]() if key in STEPS else {"roman": roman, "medieval": medieval, "norse": norse}[key]()
