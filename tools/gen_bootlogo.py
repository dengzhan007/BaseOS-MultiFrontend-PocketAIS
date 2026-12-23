#!/usr/bin/env python3
"""
Generate FluxUI Editorial Dark bootlogo and USB Mass Storage BMP assets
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

# FluxUI Editorial Dark Palette (aligned with tools/gen_charge_bmp.py)
BLACK = (0, 0, 0)              # Seamless U-Boot DRM & fb0 outer matte
SURFACE = (14, 18, 24)         # #0E1218 subtle card surface
BORDER = (58, 69, 86)          # #3A4556 hairline border
TEXT_PRIMARY = (234, 240, 246) # #EAF0F6 crisp headline
TEXT_SUBTLE = (155, 165, 183)  # #9BA5B7 secondary text
TEXT_MUTED = (122, 134, 154)   # #7A869A muted metadata
ACCENT_BLUE = (56, 189, 248)   # #38BDF8 FluxUI sky blue accent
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


def draw_tracked_text(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    text: str,
    font: ImageFont.FreeTypeFont,
    fill: tuple[int, int, int],
    tracking: float = 0.0,
) -> float:
    advs = [draw.textlength(ch, font=font) for ch in text]
    total_w = sum(advs) + tracking * max(0, len(text) - 1)
    bbox = draw.textbbox((0, 0), "Ag", font=font)
    text_h = bbox[3] - bbox[1]
    x = cx - total_w / 2.0
    y = cy - text_h / 2.0 - bbox[1]
    for ch, adv in zip(text, advs):
        draw.text((x, y), ch, font=font, fill=fill)
        x += adv + tracking
    return total_w


def render_bootlogo() -> Image.Image:
    w, h = 520, 220
    cw, ch = w * S, h * S
    img = Image.new("RGB", (cw, ch), BLACK)
    draw = ImageDraw.Draw(img)

    cx = cw / 2.0
    cy = ch / 2.0

    # 1. Primary Flux wordmark with signature sky-blue dot
    title_font = load_font(54 * S, bold=True)
    title_text = "Flux"
    title_tracking = 2.0 * S
    advs = [draw.textlength(ch, font=title_font) for ch in title_text]
    title_w = sum(advs) + title_tracking * max(0, len(title_text) - 1)

    dot_r = 7.5 * S
    dot_gap = 16 * S
    total_w = dot_r * 2 + dot_gap + title_w
    start_x = cx - total_w / 2.0
    title_y = cy - 20 * S

    halo_r = dot_r + 4.5 * S
    draw.ellipse(
        (start_x + dot_r - halo_r, title_y - halo_r, start_x + dot_r + halo_r, title_y + halo_r),
        fill=ACCENT_DIM,
    )
    draw.ellipse(
        (start_x, title_y - dot_r, start_x + dot_r * 2, title_y + dot_r),
        fill=ACCENT_BLUE,
    )

    bbox = draw.textbbox((0, 0), "Ag", font=title_font)
    th = bbox[3] - bbox[1]
    tx = start_x + dot_r * 2 + dot_gap
    ty = title_y - th / 2.0 - bbox[1]
    for ch, adv in zip(title_text, advs):
        draw.text((tx, ty), ch, font=title_font, fill=TEXT_PRIMARY)
        tx += adv + title_tracking

    # 2. Subtle hairline divider
    line_y = cy + 28 * S
    line_half = 44 * S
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

    # 1. Understated Flux brand mark at top
    brand_font = load_font(13 * S, bold=False)
    brand_y = cy - 102 * S
    dot_r = 3.2 * S
    brand_text = "Flux"
    brand_w = draw.textlength(brand_text, font=brand_font)
    gap = 6.5 * S
    bx = cx - (dot_r * 2 + gap + brand_w) / 2.0
    draw.ellipse((bx, brand_y - dot_r, bx + dot_r * 2, brand_y + dot_r), fill=ACCENT_BLUE)
    bbox = draw.textbbox((0, 0), brand_text, font=brand_font)
    bh = bbox[3] - bbox[1]
    draw.text(
        (bx + dot_r * 2 + gap, brand_y - bh / 2.0 - bbox[1]),
        brand_text,
        font=brand_font,
        fill=TEXT_MUTED,
    )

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
        draw.line((px, drv_y + 11 * S, px, drv_y + 22 * S), fill=ACCENT_BLUE, width=int(2.4 * S))
    draw.rounded_rectangle(
        (drv_x + 11 * S, drv_y + drv_h - 16 * S, drv_x + drv_w - 11 * S, drv_y + drv_h - 10 * S),
        radius=2.5 * S,
        fill=ACCENT_BLUE,
    )

    # Bidirectional transfer arrows in center
    arr_x1 = cx + 6 * S
    arr_x2 = cx + 22 * S
    ay1 = ic_cy - 9 * S
    draw.line((arr_x1, ay1, arr_x2, ay1), fill=ACCENT_BLUE, width=int(2.5 * S))
    draw.line(
        [(arr_x2 - 5 * S, ay1 - 5 * S), (arr_x2, ay1), (arr_x2 - 5 * S, ay1 + 5 * S)],
        fill=ACCENT_BLUE,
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
        "BASEOS-AIS  ·  TF CARD",
        sub_font,
        TEXT_MUTED,
        tracking=2.4 * S,
    )

    return img.resize((w, h), Image.Resampling.LANCZOS)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Generate FluxUI Editorial Dark bootlogo and USB storage BMP assets."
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
