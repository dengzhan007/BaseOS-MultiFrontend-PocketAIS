#!/usr/bin/env python3
"""
Generate FluxUI Editorial Dark power-off charging BMP frames for Pocket AIS (RK3562).

Outputs 7 x 24-bit uncompressed BMP files (420x280, pure #000000 matte) matching
U-Boot drivers/power/charge_animation.c frame names:
  battery_0.bmp (soc=5), battery_1.bmp (soc=20), battery_2.bmp (soc=40),
  battery_3.bmp (soc=60), battery_4.bmp (soc=80), battery_5.bmp (soc=100),
  battery_fail.bmp (soc=-1)

Usage:
  python3 tools/gen_charge_bmp.py --out-dir work/pocket-ais/charge-bmp
"""

from __future__ import annotations

import argparse
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

# FluxUI Editorial Dark Palette
BLACK = (0, 0, 0)              # Seamless U-Boot DRM outer matte
TEXT_SUBTLE = (155, 165, 183)  # #9BA5B7
TEXT_MUTED = (139, 150, 172)   # #8B96AC
OUTLINE_IDLE = (100, 114, 134) # Calm hairline slate
ACCENT_BLUE = (56, 189, 248)   # #38BDF8 FluxUI accent sky blue
LIVE_GREEN = (34, 197, 94)     # #22C55E FluxUI live/full green
ERR_RED = (239, 68, 68)        # #EF4444 FluxUI low/error red

# Frame specifications matching U-Boot drivers/power/charge_animation.c
FRAMES = [
    ("battery_0.bmp", 0.08, "charging"),
    ("battery_1.bmp", 0.22, "charging"),
    ("battery_2.bmp", 0.42, "charging"),
    ("battery_3.bmp", 0.62, "charging"),
    ("battery_4.bmp", 0.82, "charging"),
    ("battery_5.bmp", 1.00, "full"),
    ("battery_fail.bmp", 0.12, "fail"),
]

# Output BMP dimensions (1:1 pixel centered on 1024x768 4:3 IPS screen)
W, H = 420, 280
S = 4  # 4x supersampling for crisp anti-aliased geometry & typography

FONT_SEARCH_DIRS = [
    Path("/usr/share/fonts/opentype/inter"),
    Path("/usr/share/fonts/truetype/inter"),
    Path("/usr/share/fonts/truetype/dejavu"),
    Path("/usr/share/fonts/truetype/liberation"),
    Path("/usr/share/fonts/truetype/noto"),
]

FONT_CANDIDATES = [
    "Inter-Medium.otf",
    "Inter-Medium.ttf",
    "Inter-Regular.otf",
    "Inter-Regular.ttf",
    "InterVariable.ttf",
    "DejaVuSans.ttf",
    "LiberationSans-Regular.ttf",
    "NotoSans-Regular.ttf",
]


def load_font(size: int) -> ImageFont.FreeTypeFont:
    for d in FONT_SEARCH_DIRS:
        if not d.exists():
            continue
        for name in FONT_CANDIDATES:
            p = d / name
            if p.exists():
                return ImageFont.truetype(str(p), size)
    # Fallback recursive search under /usr/share/fonts for any Inter or DejaVuSans
    fonts_root = Path("/usr/share/fonts")
    if fonts_root.exists():
        for pattern in ("*Inter*Medium*", "*Inter*Regular*", "*DejaVuSans.ttf"):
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
) -> None:
    advs = [draw.textlength(ch, font=font) for ch in text]
    total_w = sum(advs) + tracking * max(0, len(text) - 1)
    bbox = draw.textbbox((0, 0), "Ag", font=font)
    text_h = bbox[3] - bbox[1]
    x = cx - total_w / 2.0
    y = cy - text_h / 2.0 - bbox[1]
    for ch, adv in zip(text, advs):
        draw.text((x, y), ch, font=font, fill=fill)
        x += adv + tracking


def draw_lightning(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    size: float,
    color: tuple[int, int, int],
) -> None:
    s = size
    pts = [
        (cx + s * 0.10, cy - s * 0.56),
        (cx - s * 0.34, cy + s * 0.05),
        (cx - s * 0.02, cy + s * 0.05),
        (cx - s * 0.14, cy + s * 0.56),
        (cx + s * 0.34, cy - s * 0.08),
        (cx + s * 0.02, cy - s * 0.08),
    ]
    draw.polygon(pts, fill=color)


def draw_check(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    size: float,
    color: tuple[int, int, int],
    width: int,
) -> None:
    s = size
    pts = [
        (cx - s * 0.42, cy + s * 0.02),
        (cx - s * 0.12, cy + s * 0.32),
        (cx + s * 0.44, cy - s * 0.28),
    ]
    draw.line(pts, fill=color, width=width, joint="curve")


def draw_alert_icon(
    draw: ImageDraw.ImageDraw,
    cx: float,
    cy: float,
    size: float,
    color: tuple[int, int, int],
    width: int,
) -> None:
    r = size * 0.50
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), outline=color, width=width)
    draw.line((cx, cy - r * 0.46, cx, cy + r * 0.10), fill=color, width=width)
    dot_r = max(1.0, width * 0.58)
    draw.ellipse(
        (cx - dot_r, cy + r * 0.34 - dot_r, cx + dot_r, cy + r * 0.34 + dot_r),
        fill=color,
    )


def render_frame(fill_ratio: float, state: str) -> Image.Image:
    cw, ch = W * S, H * S
    img = Image.new("RGB", (cw, ch), BLACK)
    draw = ImageDraw.Draw(img)

    cx = cw / 2.0
    cy = ch / 2.0

    if state == "charging":
        accent = ACCENT_BLUE
        outline_col = OUTLINE_IDLE
        label_text = "CHARGING"
        label_col = TEXT_SUBTLE
    elif state == "full":
        accent = LIVE_GREEN
        outline_col = (74, 150, 108)
        label_text = "FULL"
        label_col = LIVE_GREEN
    else:
        accent = ERR_RED
        outline_col = ERR_RED
        label_text = "LOW BATTERY"
        label_col = ERR_RED

    # 1. Understated Flux brand mark (accent dot + "Flux")
    brand_font = load_font(13 * S)
    brand_y = cy - 66 * S
    dot_r = 3.2 * S
    brand_text = "Flux"
    brand_w = draw.textlength(brand_text, font=brand_font)
    gap = 6.5 * S
    total_brand_w = dot_r * 2 + gap + brand_w
    bx = cx - total_brand_w / 2.0
    draw.ellipse((bx, brand_y - dot_r, bx + dot_r * 2, brand_y + dot_r), fill=accent)
    bbox = draw.textbbox((0, 0), brand_text, font=brand_font)
    bh = bbox[3] - bbox[1]
    draw.text(
        (bx + dot_r * 2 + gap, brand_y - bh / 2.0 - bbox[1]),
        brand_text,
        font=brand_font,
        fill=TEXT_MUTED,
    )

    # 2. FluxUI-proportioned horizontal battery outline
    bat_w = 186 * S
    bat_h = 84 * S
    bat_r = 13 * S
    stroke = int(2.6 * S)

    cap_w = 8 * S
    cap_h = 30 * S
    cap_gap = 6 * S
    total_w = bat_w + cap_gap + cap_w

    left = cx - total_w / 2.0
    top = cy - bat_h / 2.0 - 2 * S
    right = left + bat_w
    bottom = top + bat_h

    draw.rounded_rectangle(
        (left, top, right, bottom),
        radius=bat_r,
        fill=(8, 10, 14),
        outline=outline_col,
        width=stroke,
    )

    cap_left = right + cap_gap
    cap_top = top + (bat_h - cap_h) / 2.0
    draw.rounded_rectangle(
        (cap_left, cap_top, cap_left + cap_w, cap_top + cap_h),
        radius=3.5 * S,
        fill=outline_col,
    )

    # 3. Crisp flat inner progress fill
    pad = 10 * S
    inner_left = left + pad
    inner_top = top + pad
    inner_right = right - pad
    inner_bottom = bottom - pad
    inner_max_w = inner_right - inner_left
    inner_r = 6.5 * S

    track_col = (20, 25, 34) if state != "fail" else (32, 18, 22)
    draw.rounded_rectangle(
        (inner_left, inner_top, inner_right, inner_bottom),
        radius=inner_r,
        fill=track_col,
    )

    fill_w = max(14 * S, inner_max_w * fill_ratio)
    fill_right = min(inner_right, inner_left + fill_w)
    draw.rounded_rectangle(
        (inner_left, inner_top, fill_right, inner_bottom),
        radius=inner_r,
        fill=accent,
    )

    # 4. Minimal status row below battery
    status_y = bottom + 36 * S
    status_font = load_font(12 * S)
    tracking = 2.6 * S

    advs = [draw.textlength(ch, font=status_font) for ch in label_text]
    text_w = sum(advs) + tracking * max(0, len(label_text) - 1)
    icon_sz = 13 * S
    icon_gap = 7 * S
    row_w = icon_sz + icon_gap + text_w
    rx = cx - row_w / 2.0

    icx = rx + icon_sz / 2.0
    if state == "charging":
        draw_lightning(draw, icx, status_y, icon_sz * 0.95, ACCENT_BLUE)
    elif state == "full":
        draw_check(draw, icx, status_y, icon_sz * 0.92, LIVE_GREEN, width=int(2.1 * S))
    else:
        draw_alert_icon(draw, icx, status_y, icon_sz * 0.92, ERR_RED, width=int(1.6 * S))

    draw_tracked_text(
        draw,
        rx + icon_sz + icon_gap + text_w / 2.0,
        status_y,
        label_text,
        status_font,
        label_col,
        tracking=tracking,
    )

    return img.resize((W, H), Image.Resampling.LANCZOS)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Generate FluxUI Editorial Dark power-off charging BMP frames."
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        required=True,
        help="Destination directory for battery_*.bmp files",
    )
    args = parser.parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)

    for fname, ratio, state in FRAMES:
        out_path = args.out_dir / fname
        render_frame(ratio, state).save(out_path, format="BMP")
        print(f"generated {out_path} ({out_path.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
