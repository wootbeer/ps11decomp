#!/usr/bin/env python3
"""Draws the program's icon (its own, not the game's art) into res/ and android/. Needs Pillow."""
import os

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHIP = [(50, 14), (57, 40), (60, 48), (86, 66), (86, 76), (60, 70), (57, 82), (43, 82), (40, 70), (14, 76), (14, 66),
        (40, 48), (43, 40)]


def draw(size, back, front, zoom=1.0):
    n = size * 4
    image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(image)

    def at(points):
        return [((x - 50) * zoom * n / 100 + n / 2, (y - 50) * zoom * n / 100 + n / 2) for x, y in points]
    if back:
        d.rounded_rectangle([0, 0, n - 1, n - 1], 0 if back == "full" else n // 6, fill=(18, 24, 44, 255))
        for x, y, r in ((18, 22, 1.4), (76, 18, 1.8), (28, 50, 1.0), (82, 44, 1.2), (12, 88, 1.6), (70, 90, 1.2), (36, 12, 1.0)):
            d.ellipse([(x - r) * n / 100, (y - r) * n / 100, (x + r) * n / 100, (y + r) * n / 100], fill=(170, 190, 230, 255))
    if front:
        d.polygon(at([(45, 82), (55, 82), (50, 97)]), fill=(255, 170, 40, 255))
        d.polygon(at(SHIP), fill=(196, 40, 44, 255))
        d.polygon(at([(50, 14), (57, 40), (60, 48), (60, 70), (57, 82), (50, 82)]), fill=(150, 26, 34, 255))
        d.polygon(at([(50, 34), (54, 48), (50, 58), (46, 48)]), fill=(150, 220, 255, 255))
    return image.resize((size, size), Image.LANCZOS)


def main():
    res = os.path.join(ROOT, "res")
    os.makedirs(res, exist_ok=True)
    draw(256, True, True).save(os.path.join(res, "ps11.png"))
    draw(256, True, True).save(os.path.join(res, "ps11.ico"), sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])
    for name, scale in (("mdpi", 1), ("hdpi", 1.5), ("xhdpi", 2), ("xxhdpi", 3), ("xxxhdpi", 4)):
        folder = os.path.join(ROOT, "android", "app", "src", "main", "res", "mipmap-" + name)
        os.makedirs(folder, exist_ok=True)
        draw(int(48 * scale), True, True).save(os.path.join(folder, "ic_launcher.png"))
        draw(int(108 * scale), "full", False).save(os.path.join(folder, "ic_launcher_background.png"))
        draw(int(108 * scale), False, True, 0.6).save(os.path.join(folder, "ic_launcher_foreground.png"))


if __name__ == "__main__":
    main()
