#!/usr/bin/env python3
"""
Generate FluxOS Editorial Dark bootlogo and USB Mass Storage BMP assets
for Pocket AIS (RK3562, 1024x768 4:3 IPS).

Outputs 24-bit uncompressed BMP files on pure #000000 matte:
  - logo.bmp         (520x220, ~335 KiB)  U-Boot distro boot logo on p1 (BASEOS_BOOT)
  - usb_storage.bmp  (560x340, ~558 KiB)  Exclusive USB Mass Storage mode screen in rootfs

Usage:
  python3 tools/gen_bootlogo.py --out-dir work/pocket-ais/bootlogo
"""

from __future__ import annotations

import argparse
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

# FluxOS Editorial Dark Palette (aligned with tools/gen_charge_bmp.py)
BLACK = (0, 0, 0)              # Seamless U-Boot DRM & fb0 outer matte
SURFACE = (14, 18, 24)         # #0E1218 subtle card surface
BORDER = (58, 69, 86)          # #3A4556 hairline border
TEXT_PRIMARY = (238, 243, 249) # #EEF3F9 crisp headline
TEXT_SUBTLE = (155, 165, 183)  # #9BA5B7 secondary text
TEXT_MUTED = (122, 134, 154)   # #7A869A muted metadata
ACCENT_CYAN = (56, 189, 248)   # #38BDF8 FluxOS cyan
ACCENT_INDIGO = (99, 102, 241) # #6366F1 mid-fold indigo
ACCENT_VIOLET = (139, 92, 246) # #8B5CF6 FluxOS violet
ACCENT_DIM = (24, 62, 84)      # #183E54 soft accent backing

S = 4  # 4x supersampling for crisp anti-aliased geometry & typography

FONT_SEARCH_DIRS = [
    Path("/usr/share/fonts/opentype/inter"),
    Path("/usr/share/fonts/truetype/inter"),
    Path("/usr/share/fonts/truetype/dejavu"),
    Path("/usr/share/fonts/truetype/liberation"),
    Path("/usr/share/fonts/truetype/noto"),
]

FONT_CANDIDATES_MEDIUM = [
    "Inter-SemiBold.otf",
    "Inter-SemiBold.ttf",
    "Inter-Medium.otf",
    "Inter-Medium.ttf",
    "Inter-Regular.otf",
    "Inter-Regular.ttf",
    "DejaVuSans-Bold.ttf",
    "DejaVuSans.ttf",
    "LiberationSans-Bold.ttf",
    "LiberationSans-Regular.ttf",
    "NotoSans-Regular.ttf",
]

FONT_CANDIDATES_REGULAR = [
    "Inter-Regular.otf",
    "Inter-Regular.ttf",
    "Inter-Medium.otf",
    "Inter-Medium.ttf",
    "DejaVuSans.ttf",
    "LiberationSans-Regular.ttf",
    "NotoSans-Regular.ttf",
]


def load_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = FONT_CANDIDATES_MEDIUM if bold else FONT_CANDIDATES_REGULAR
    for d in FONT_SEARCH_DIRS:
        if not d.exists():
            continue
        for name in candidates:
            p = d / name
            if p.exists():
                return ImageFont.truetype(str(p), size)
    fonts_root = Path("/usr/share/fonts")
    if fonts_root.exists():
        patterns = (
            ("*Inter*SemiBold*", "*Inter*Medium*", "*DejaVuSans-Bold.ttf", "*DejaVuSans.ttf")
            if bold
            else ("*Inter*Regular*", "*DejaVuSans.ttf")
        )
        for pattern in patterns:
            for p in fonts_root.rglob(pattern):
                if p.suffix.lower() in (".otf", ".ttf"):
                    return ImageFont.truetype(str(p), size)
    return ImageFont.load_default()


def lerp_rgb(c0: tuple[int, int, int], c1: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    t = max(0.0, min(1.0, t))
    return (
        int(round(c0[0] + (c1[0] - c0[0]) * t)),
        int(round(c0[1] + (c1[1] - c0[1]) * t)),
        int(round(c0[2] + (c1[2] - c0[2]) * t)),
    )


def make_cyan_violet_gradient(w: int, h: int) -> Image.Image:
    grad = Image.new("RGB", (max(1, w), max(1, h)), ACCENT_CYAN)
    gdraw = ImageDraw.Draw(grad)
    span = max(1, w - 1)
    for x in range(w):
        t = x / span
        if t < 0.5:
            col = lerp_rgb(ACCENT_CYAN, ACCENT_INDIGO, t * 2.0)
        else:
            col = lerp_rgb(ACCENT_INDIGO, ACCENT_VIOLET, (t - 0.5) * 2.0)
        gdraw.line((x, 0, x, h), fill=col)
    return grad


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    text: str,
    font: ImageFont.FreeTypeFont,
    fill: tuple[int, int, int],
    tracking: float = 0.0,
) -> float:
    advs = [draw.textlength(char, font=font) for char in text]
    total_w = sum(advs) + tracking * max(0, len(text) - 1)
    bbox = draw.textbbox((0, 0), "Ag", font=font)
    text_h = bbox[3] - bbox[1]
    x = cx - total_w / 2.0
    y = cy - text_h / 2.0 - bbox[1]
    for char, adv in zip(text, advs):
        draw.text((x, y), char, font=font, fill=fill)
        x += adv + tracking
    return total_w


def draw_fluxos_emblem(img: Image.Image, left: float, top: float, size: float) -> None:
    """Draw the folded geometric F-ribbon FluxOS emblem (white spine + cyan-violet fold)."""
    draw = ImageDraw.Draw(img)
    u = size / 100.0  # Normalized 0..100 emblem coordinate space

    # 1. White vertical spine + top bar (beveled architectural F silhouette)
    stem_top = [
        (left + 14 * u, top + 6 * u),
        (left + 90 * u, top + 6 * u),
        (left + 80 * u, top + 25 * u),
        (left + 35 * u, top + 25 * u),
        (left + 35 * u, top + 94 * u),
        (left + 14 * u, top + 94 * u),
    ]
    draw.polygon(stem_top, fill=TEXT_PRIMARY)

    # 2. Folded diagonal mid-ribbon filled with smooth cyan -> indigo -> violet gradient
    ribbon_pts = [
        (left + 26 * u, top + 43 * u),
        (left + 77 * u, top + 43 * u),
        (left + 66 * u, top + 63 * u),
        (left + 15 * u, top + 63 * u),
    ]
    mask = Image.new("L", img.size, 0)
    mdraw = ImageDraw.Draw(mask)
    mdraw.polygon(ribbon_pts, fill=255)

    rx0 = int(left + 14 * u)
    ry0 = int(top + 42 * u)
    rx1 = int(left + 79 * u) + 1
    ry1 = int(top + 64 * u) + 1
    grad = make_cyan_violet_gradient(rx1 - rx0, ry1 - ry0)
    img.paste(grad, (rx0, ry0), mask.crop((rx0, ry0, rx1, ry1)))

    # 3. Subtle dark crease highlight where the ribbon wraps across the white spine
    draw.line(
        [(left + 35 * u, top + 43 * u), (left + 29 * u, top + 63 * u)],
        fill=(18, 28, 42),
        width=max(2, int(2.2 * u)),
    )


def render_bootlogo() -> Image.Image:
    w, h = 520, 220
    cw, ch = w * S, h * S
    img = Image.new("RGB", (cw, ch), BLACK)
    draw = ImageDraw.Draw(img)

    cx = cw / 2.0
    cy = ch / 2.0

    # 1. FluxOS emblem + wordmark ("Flux" white + "OS" cyan-to-violet gradient)
    title_font = load_font(54 * S, bold=True)
    flux_text = "Flux"
    os_text = "OS"
    title_tracking = 1.6 * S

    flux_advs = [draw.textlength(char, font=title_font) for char in flux_text]
    os_advs = [draw.textlength(char, font=title_font) for char in os_text]
    flux_w = sum(flux_advs) + title_tracking * max(0, len(flux_text) - 1)
    os_w = sum(os_advs) + title_tracking * max(0, len(os_text) - 1)
    word_gap = 2.5 * S

    emblem_size = 54 * S
    emblem_gap = 18 * S
    total_w = emblem_size + emblem_gap + flux_w + word_gap + os_w
    start_x = cx - total_w / 2.0
    title_y = cy - 20 * S

    draw_fluxos_emblem(img, start_x, title_y - emblem_size / 2.0, emblem_size)

    bbox = draw.textbbox((0, 0), "Ag", font=title_font)
    th = bbox[3] - bbox[1]
    tx = start_x + emblem_size + emblem_gap
    ty = title_y - th / 2.0 - bbox[1]
    for char, adv in zip(flux_text, flux_advs):
        draw.text((tx, ty), char, font=title_font, fill=TEXT_PRIMARY)
        tx += adv + title_tracking

    # Gradient-filled "OS" suffix
    os_x0 = tx + word_gap - title_tracking
    os_mask = Image.new("L", (cw, ch), 0)
    os_mdraw = ImageDraw.Draw(os_mask)
    ox = os_x0
    for char, adv in zip(os_text, os_advs):
        os_mdraw.text((ox, ty), char, font=title_font, fill=255)
        ox += adv + title_tracking
    gx0 = max(0, int(os_x0) - 2)
    gy0 = max(0, int(title_y - th / 2.0) - 6 * S)
    gx1 = min(cw, int(ox) + 4 * S)
    gy1 = min(ch, int(title_y + th / 2.0) + 6 * S)
    os_grad = make_cyan_violet_gradient(gx1 - gx0, gy1 - gy0)
    img.paste(os_grad, (gx0, gy0), os_mask.crop((gx0, gy0, gx1, gy1)))

    # 2. Subtle hairline divider
    line_y = cy + 28 * S
    line_half = 52 * S
    draw.line((cx - line_half, line_y, cx + line_half, line_y), fill=BORDER, width=int(1.6 * S))

    # 3. Quiet editorial subtitle
    sub_font = load_font(13 * S, bold=False)
    draw_tracked_text(
        draw,
        cx,
        cy + 52 * S,
        "POCKET AIS",
        sub_font,
        TEXT_MUTED,
        tracking=5.5 * S,
    )

    return img.resize((w, h), Image.Resampling.LANCZOS)


def render_usb_storage() -> Image.Image:
    w, h = 560, 340
    cw, ch = w * S, h * S
    img = Image.new("RGB", (cw, ch), BLACK)
    draw = ImageDraw.Draw(img)

    cx = cw / 2.0
    cy = ch / 2.0 - 18 * S  # Leave breathing room above fbsplash bottom pill

    # 1. Understated FluxOS brand mark at top
    brand_font = load_font(13 * S, bold=False)
    brand_y = cy - 102 * S
    dot_r = 3.2 * S
    brand_flux = "Flux"
    brand_os = "OS"
    brand_flux_w = draw.textlength(brand_flux, font=brand_font)
    brand_os_w = draw.textlength(brand_os, font=brand_font)
    gap = 6.5 * S
    bx = cx - (dot_r * 2 + gap + brand_flux_w + brand_os_w) / 2.0
    draw.ellipse((bx, brand_y - dot_r, bx + dot_r * 2, brand_y + dot_r), fill=ACCENT_CYAN)
    bbox = draw.textbbox((0, 0), "FluxOS", font=brand_font)
    bh = bbox[3] - bbox[1]
    by = brand_y - bh / 2.0 - bbox[1]
    draw.text((bx + dot_r * 2 + gap, by), brand_flux, font=brand_font, fill=TEXT_SUBTLE)
    draw.text((bx + dot_r * 2 + gap + brand_flux_w, by), brand_os, font=brand_font, fill=ACCENT_CYAN)

    # 2. Stylized TF Card + USB-C transfer badge
    badge_w = 184 * S
    badge_h = 112 * S
    badge_r = 22 * S
    bleft = cx - badge_w / 2.0
    btop = cy - badge_h / 2.0 - 10 * S
    draw.rounded_rectangle(
        (bleft, btop, bleft + badge_w, btop + badge_h),
        radius=badge_r,
        fill=SURFACE,
        outline=BORDER,
        width=int(2.2 * S),
    )

    ic_cy = btop + badge_h / 2.0
    stroke = int(3.0 * S)

    # MicroSD / TF Card silhouette on left
    drv_w = 50 * S
    drv_h = 60 * S
    drv_x = cx - 54 * S
    drv_y = ic_cy - drv_h / 2.0
    cut = 12 * S
    pts = [
        (drv_x + 6 * S, drv_y),
        (drv_x + drv_w - cut, drv_y),
        (drv_x + drv_w, drv_y + cut),
        (drv_x + drv_w, drv_y + drv_h - 6 * S),
        (drv_x + drv_w - 6 * S, drv_y + drv_h),
        (drv_x + 6 * S, drv_y + drv_h),
        (drv_x, drv_y + drv_h - 6 * S),
        (drv_x, drv_y + 6 * S),
    ]
    draw.polygon(pts, fill=(18, 26, 36), outline=TEXT_SUBTLE)
    draw.line(pts + [pts[0]], fill=TEXT_SUBTLE, width=stroke, joint="curve")
    for i in range(3):
        px = drv_x + 11 * S + i * 10 * S
        draw.line((px, drv_y + 11 * S, px, drv_y + 22 * S), fill=ACCENT_CYAN, width=int(2.4 * S))
    draw.rounded_rectangle(
        (drv_x + 11 * S, drv_y + drv_h - 16 * S, drv_x + drv_w - 11 * S, drv_y + drv_h - 10 * S),
        radius=2.5 * S,
        fill=ACCENT_CYAN,
    )

    # Bidirectional transfer arrows in center
    arr_x1 = cx + 6 * S
    arr_x2 = cx + 22 * S
    ay1 = ic_cy - 9 * S
    draw.line((arr_x1, ay1, arr_x2, ay1), fill=ACCENT_CYAN, width=int(2.5 * S))
    draw.line(
        [(arr_x2 - 5 * S, ay1 - 5 * S), (arr_x2, ay1), (arr_x2 - 5 * S, ay1 + 5 * S)],
        fill=ACCENT_CYAN,
        width=int(2.5 * S),
        joint="curve",
    )
    ay2 = ic_cy + 9 * S
    draw.line((arr_x1, ay2, arr_x2, ay2), fill=TEXT_MUTED, width=int(2.5 * S))
    draw.line(
        [(arr_x1 + 5 * S, ay2 - 5 * S), (arr_x1, ay2), (arr_x1 + 5 * S, ay2 + 5 * S)],
        fill=TEXT_MUTED,
        width=int(2.5 * S),
        joint="curve",
    )

    # USB-C plug icon on right
    plug_x = cx + 34 * S
    plug_w = 24 * S
    plug_h = 34 * S
    plug_y = ic_cy - plug_h / 2.0 + 4 * S
    tip_w = 14 * S
    tip_h = 12 * S
    tip_x = plug_x + (plug_w - tip_w) / 2.0
    tip_y = plug_y - tip_h + 2 * S
    draw.rounded_rectangle(
        (tip_x, tip_y, tip_x + tip_w, tip_y + tip_h),
        radius=3 * S,
        fill=(24, 34, 46),
        outline=TEXT_SUBTLE,
        width=int(2.2 * S),
    )
    draw.rounded_rectangle(
        (plug_x, plug_y, plug_x + plug_w, plug_y + plug_h),
        radius=6 * S,
        fill=(24, 34, 46),
        outline=TEXT_SUBTLE,
        width=stroke,
    )
    draw.line(
        (plug_x + plug_w / 2.0, plug_y + plug_h, plug_x + plug_w / 2.0, plug_y + plug_h + 12 * S),
        fill=TEXT_SUBTLE,
        width=int(3.4 * S),
    )

    # 3. Title & subtitle below badge
    head_font = load_font(24 * S, bold=True)
    draw_tracked_text(
        draw,
        cx,
        btop + badge_h + 38 * S,
        "USB STORAGE",
        head_font,
        TEXT_PRIMARY,
        tracking=4.0 * S,
    )

    sub_font = load_font(13 * S, bold=False)
    draw_tracked_text(
        draw,
        cx,
        btop + badge_h + 68 * S,
        "FLUXOS  ·  TF CARD",
        sub_font,
        TEXT_MUTED,
        tracking=2.4 * S,
    )

    return img.resize((w, h), Image.Resampling.LANCZOS)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Generate FluxOS Editorial Dark bootlogo and USB storage BMP assets."
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        required=True,
        help="Destination directory for logo.bmp and usb_storage.bmp",
    )
    args = parser.parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)

    logo_path = args.out_dir / "logo.bmp"
    render_bootlogo().save(logo_path, format="BMP")
    print(f"generated {logo_path} ({logo_path.stat().st_size} bytes)")

    ums_path = args.out_dir / "usb_storage.bmp"
    render_usb_storage().save(ums_path, format="BMP")
    print(f"generated {ums_path} ({ums_path.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
