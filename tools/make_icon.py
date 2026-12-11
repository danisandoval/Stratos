"""Draws Stratos's own icon and writes src/app/stratos.ico (original art: no game data, no sponsor logos).

A bold slanted "S" in rally livery colours, after the game's Lancia Stratos and Toyota Celica: a white body with a
green and a red stripe sweeping across it, on a dark graphite tile. Drawn at 1024 px with Windows' Arial Black (the
glyph only; the font is not shipped) and reduced to each Windows icon size.
Usage: py -I tools/make_icon.py [--preview out.png]
"""
import argparse
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "app", "stratos.ico")
FONT = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts", "ariblk.ttf")
SIZES = [256, 128, 64, 48, 32, 24, 16]
N = 1024

WHITE = (246, 246, 240, 255)
GREEN = (0, 140, 72, 255)
RED = (214, 30, 38, 255)
INK = (16, 20, 34, 255)


def s_mask():
    """The S as a mask, slanted forward like a racing number."""
    font = ImageFont.truetype(FONT, 940)
    m = Image.new("L", (N, N), 0)
    d = ImageDraw.Draw(m)
    l, t, r, b = d.textbbox((0, 0), "S", font=font)
    d.text(((N - (r - l)) / 2 - l, (N - (b - t)) / 2 - t), "S", font=font, fill=255)
    k = 0.20  # x' = x + k * (y - centre): a forward slant
    m = m.transform((N, N), Image.AFFINE, (1, k, -k * N / 2, 0, 1, 0), resample=Image.BICUBIC)
    box = m.getbbox()
    out = Image.new("L", (N, N), 0)
    w, h = box[2] - box[0], box[3] - box[1]
    scale = 0.80 * N / max(w, h)
    glyph = m.crop(box).resize((round(w * scale), round(h * scale)), Image.LANCZOS)
    out.paste(glyph, ((N - glyph.width) // 2, (N - glyph.height) // 2))
    return out


def livery():
    """White body with a green and a red stripe rising left to right across the middle."""
    img = Image.new("RGBA", (N, N), WHITE)
    d = ImageDraw.Draw(img)

    def band(y_left, y_right, width, colour):
        d.polygon([(0, y_left), (N, y_right), (N, y_right + width), (0, y_left + width)], fill=colour)

    band(N * 0.50, N * 0.26, N * 0.11, GREEN)
    band(N * 0.635, N * 0.395, N * 0.11, RED)
    return img


def tile():
    """Dark graphite rounded tile with a soft top light and a thin rim."""
    bg = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    grad = Image.new("RGBA", (N, N))
    gd = ImageDraw.Draw(grad)
    for y in range(N):
        t = y / (N - 1)
        c = tuple(round(a + (b - a) * t) for a, b in zip((58, 64, 80), (20, 22, 30)))
        gd.line([(0, y), (N, y)], fill=c + (255,))
    mask = Image.new("L", (N, N), 0)
    r = int(N * 0.19)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, N - 1, N - 1), radius=r, fill=255)
    bg.paste(grad, (0, 0), mask)
    rim = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ImageDraw.Draw(rim).rounded_rectangle((4, 4, N - 5, N - 5), radius=r, outline=(255, 255, 255, 60),
                                          width=int(N * 0.012))
    return Image.alpha_composite(bg, rim)


def draw_master(stroke_px):
    s = s_mask()
    out = tile()
    # Drop shadow, then a dark outline (wider for the small sizes), then the livery inside the S.
    shadow = s.filter(ImageFilter.MaxFilter(stroke_px | 1)).filter(ImageFilter.GaussianBlur(N * 0.015))
    sh = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    sh.paste((0, 0, 0, 150), (int(N * 0.012), int(N * 0.02)), shadow)
    out = Image.alpha_composite(out, sh)
    outline = s.filter(ImageFilter.MaxFilter(stroke_px | 1))
    ol = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    ol.paste(INK, (0, 0), outline)
    out = Image.alpha_composite(out, ol)
    body = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    body.paste(livery(), (0, 0), s)
    return Image.alpha_composite(out, body)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview")
    args = ap.parse_args()
    big = draw_master(stroke_px=int(N * 0.028))
    small = draw_master(stroke_px=int(N * 0.05))
    images = []
    for s in SIZES:
        im = (big if s >= 48 else small).resize((s, s), Image.LANCZOS)
        if s <= 32:
            im = im.filter(ImageFilter.UnsharpMask(radius=1, percent=50, threshold=2))
        images.append(im)
    images[0].save(OUT, format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[1:])
    print(f"wrote {OUT} ({os.path.getsize(OUT)} bytes, sizes {SIZES})")
    if args.preview:
        sheet = Image.new("RGBA", (sum(SIZES) + 16 * (len(SIZES) + 1), 272), (40, 40, 44, 255))
        x = 16
        for im in images:
            sheet.paste(im, (x, 8), im)
            x += im.width + 16
        sheet.save(args.preview)
        print(f"preview {args.preview}")


if __name__ == "__main__":
    main()
