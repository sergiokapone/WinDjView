#!/usr/bin/env python3
"""
Generate crisp 24x24 and 32x32 32-bit RGBA toolbar icon strips for WinDjView
matching the classic 28 main toolbar icons and 4 dictionary bar icons.

Output format: Windows 32-bit BGRA BMP (BITMAPINFOHEADER, BI_RGB, straight alpha)
matching res/Toolbar.bmp for MFC CImageList (ILC_COLOR32) and DarkMode::LoadUiBitmap.
"""

import math
import os
import struct
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))

# Supersampling factor for smooth antialiased edges
SS = 8


def rgba(hex_or_tuple, a=255):
    if isinstance(hex_or_tuple, str):
        h = hex_or_tuple.lstrip("#")
        return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)
    if len(hex_or_tuple) == 3:
        return (*hex_or_tuple, a)
    return hex_or_tuple


def lerp_color(c1, c2, t):
    return tuple(int(round(c1[i] + (c2[i] - c1[i]) * t)) for i in range(4))


def make_canvas(sz):
    return Image.new("RGBA", (sz * SS, sz * SS), (0, 0, 0, 0))


def composite_layer(base, draw_fn):
    layer = Image.new("RGBA", base.size, (0, 0, 0, 0))
    draw_fn(layer, ImageDraw.Draw(layer))
    return Image.alpha_composite(base, layer)


def fill_vgrad_mask(size, mask, top_col, bot_col):
    """Fill a vertical gradient clipped by an L-mode mask."""
    w, h = size
    grad = Image.new("RGBA", (1, h))
    px = grad.load()
    for y in range(h):
        t = y / max(1, h - 1)
        px[0, y] = lerp_color(top_col, bot_col, t)
    grad = grad.resize((w, h), Image.BILINEAR)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste(grad, (0, 0), mask)
    return out


def rounded_rect_grad(base, box, radius, top_col, bot_col, outline=None, width=0):
    w, h = base.size
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle(box, radius=radius, fill=255)
    grad = fill_vgrad_mask((w, h), mask, top_col, bot_col)
    base = Image.alpha_composite(base, grad)
    if outline and width > 0:
        d = ImageDraw.Draw(base)
        d.rounded_rectangle(box, radius=radius, outline=outline, width=width)
    return base


def poly_grad(base, pts, top_col, bot_col, outline=None, width=0):
    w, h = base.size
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    md.polygon(pts, fill=255)
    ys = [p[1] for p in pts]
    y0, y1 = min(ys), max(ys)
    grad = Image.new("RGBA", (1, h), (0, 0, 0, 0))
    px = grad.load()
    for y in range(h):
        t = 0.0 if y1 <= y0 else max(0.0, min(1.0, (y - y0) / (y1 - y0)))
        px[0, y] = lerp_color(top_col, bot_col, t)
    grad = grad.resize((w, h), Image.BILINEAR)
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    layer.paste(grad, (0, 0), mask)
    base = Image.alpha_composite(base, layer)
    if outline and width > 0:
        layer2 = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer2)
        d.line(pts + [pts[0]], fill=outline, width=width, joint="curve")
        base = Image.alpha_composite(base, layer2)
    return base


def ellipse_grad(base, box, top_col, bot_col, outline=None, width=0):
    w, h = base.size
    mask = Image.new("L", (w, h), 0)
    md = ImageDraw.Draw(mask)
    md.ellipse(box, fill=255)
    y0, y1 = box[1], box[3]
    grad = Image.new("RGBA", (1, h), (0, 0, 0, 0))
    px = grad.load()
    for y in range(h):
        t = 0.0 if y1 <= y0 else max(0.0, min(1.0, (y - y0) / (y1 - y0)))
        px[0, y] = lerp_color(top_col, bot_col, t)
    grad = grad.resize((w, h), Image.BILINEAR)
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    layer.paste(grad, (0, 0), mask)
    base = Image.alpha_composite(base, layer)
    if outline and width > 0:
        layer2 = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(layer2)
        d.ellipse(box, outline=outline, width=width)
        base = Image.alpha_composite(base, layer2)
    return base


def downsample_premul(img, target_w, target_h):
    """Premultiply -> resize with LANCZOS -> unpremultiply back to straight alpha."""
    w, h = img.size
    src = img.tobytes()
    pm = bytearray(w * h * 4)
    for i in range(0, len(src), 4):
        r, g, b, a = src[i], src[i + 1], src[i + 2], src[i + 3]
        if a == 255:
            pm[i] = r
            pm[i + 1] = g
            pm[i + 2] = b
            pm[i + 3] = 255
        elif a > 0:
            pm[i] = (r * a + 127) // 255
            pm[i + 1] = (g * a + 127) // 255
            pm[i + 2] = (b * a + 127) // 255
            pm[i + 3] = a
    pm_img = Image.frombytes("RGBA", (w, h), bytes(pm))
    # Use BOX / HAMMING / LANCZOS: BICUBIC or LANCZOS is crisp; BOX avoids ringing.
    # Two-stage (BOX to 2x, then LANCZOS to 1x) gives crisp edges with minimal ringing.
    mid = pm_img.resize((target_w * 2, target_h * 2), Image.BOX)
    small = mid.resize((target_w, target_h), Image.LANCZOS)
    sb = small.tobytes()
    out = bytearray(target_w * target_h * 4)
    for i in range(0, len(sb), 4):
        r, g, b, a = sb[i], sb[i + 1], sb[i + 2], sb[i + 3]
        if a == 0:
            continue
        elif a == 255:
            out[i] = r
            out[i + 1] = g
            out[i + 2] = b
            out[i + 3] = 255
        else:
            out[i] = min(255, (r * 255 + a // 2) // a)
            out[i + 1] = min(255, (g * 255 + a // 2) // a)
            out[i + 2] = min(255, (b * 255 + a // 2) // a)
            out[i + 3] = a
    return Image.frombytes("RGBA", (target_w, target_h), bytes(out))


def load_font(px_size, bold=True):
    candidates = [
        r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf",
        r"C:\Windows\Fonts\tahomabd.ttf" if bold else r"C:\Windows\Fonts\tahoma.ttf",
    ]
    for path in candidates:
        if os.path.exists(path):
            return ImageFont.truetype(path, px_size)
    return ImageFont.load_default()


# Palette matching classic WinDjView
BLUE_OUTLINE = rgba("#3558B8")
BLUE_DARK = rgba("#22409A")
BLUE_MID = rgba("#3A6AD4")
BLUE_LIGHT = rgba("#6394F2")
SKY_TOP = rgba("#8AD8FF")
SKY_BOT = rgba("#2892DC")
SKY_OUTLINE = rgba("#1E6EA8")
PAGE_TOP = rgba("#F4FAFF")
PAGE_BOT = rgba("#C7E2F7")
PAGE_FOLD = rgba("#8DB4E2")
DARK_GRAY = rgba("#484C52")
MID_GRAY = rgba("#70757D")
LIGHT_GRAY = rgba("#C6CBD2")


def draw_page_sheet(im, x0, y0, x1, y1, fold, sw, outline=BLUE_OUTLINE,
                    top_col=PAGE_TOP, bot_col=PAGE_BOT, fold_corner="tr"):
    """Draw a classic WinDjView page sheet with folded corner."""
    if fold_corner == "tr":
        pts = [(x0, y0), (x1 - fold, y0), (x1, y0 + fold), (x1, y1), (x0, y1)]
        fold_pts = [(x1 - fold, y0), (x1, y0 + fold), (x1 - fold, y0 + fold)]
    else:  # tl
        pts = [(x0 + fold, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0 + fold)]
        fold_pts = [(x0 + fold, y0), (x0, y0 + fold), (x0 + fold, y0 + fold)]

    im = poly_grad(im, pts, top_col, bot_col)
    def _outline(layer, d):
        d.polygon(fold_pts, fill=PAGE_FOLD)
        d.line(pts + [pts[0]], fill=outline, width=sw, joint="curve")
        if fold_corner == "tr":
            d.line([(x1 - fold, y0), (x1 - fold, y0 + fold), (x1, y0 + fold)],
                   fill=outline, width=max(1, int(sw * 0.8)))
        else:
            d.line([(x0 + fold, y0), (x0 + fold, y0 + fold), (x0, y0 + fold)],
                   fill=outline, width=max(1, int(sw * 0.8)))
    return composite_layer(im, _outline)


# ==============================================================================
# 28 MAIN TOOLBAR ICONS (coordinates normalized to [0..1] * S)
# ==============================================================================

def icon_00_open(sz):
    """Golden open folder with small curved open arrow at top-right."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))

    # Back folder body + tab
    back_pts = [
        (S * 0.08, S * 0.24),
        (S * 0.14, S * 0.17),
        (S * 0.40, S * 0.17),
        (S * 0.47, S * 0.26),
        (S * 0.76, S * 0.26),
        (S * 0.76, S * 0.84),
        (S * 0.08, S * 0.84),
    ]
    im = poly_grad(im, back_pts, rgba("#FBE293"), rgba("#D79E32"),
                   outline=rgba("#9B6C1E"), width=sw)

    # Front open flap (tilted trapezoid)
    flap_pts = [
        (S * 0.20, S * 0.46),
        (S * 0.92, S * 0.46),
        (S * 0.78, S * 0.86),
        (S * 0.08, S * 0.86),
    ]
    im = poly_grad(im, flap_pts, rgba("#FFE88A"), rgba("#D8931E"),
                   outline=rgba("#8F5D12"), width=sw)

    # Highlight on front flap top edge
    def _hl(layer, d):
        d.line([(S * 0.22, S * 0.50), (S * 0.88, S * 0.50)],
               fill=rgba("#FFF6C4", 200), width=max(1, int(sw * 0.7)))
        # Curved open arrow at top-right
        arrow_col = rgba("#587DB5")
        d.arc([S * 0.56, S * 0.08, S * 0.90, S * 0.38], start=210, end=20,
              fill=arrow_col, width=max(2, int(S * 0.06)))
        # Arrowhead pointing down-right
        ax, ay = S * 0.88, S * 0.26
        d.polygon([
            (ax + S * 0.04, ay - S * 0.09),
            (ax + S * 0.04, ay + S * 0.08),
            (ax - S * 0.13, ay + S * 0.06),
        ], fill=arrow_col)
    return composite_layer(im, _hl)


def icon_01_print(sz):
    """Classic printer with paper on top, dark body, green LED, bottom tray."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))

    # Top paper sheet
    im = draw_page_sheet(im, S * 0.24, S * 0.06, S * 0.76, S * 0.44,
                         S * 0.11, sw, outline=rgba("#6E88A8"),
                         top_col=rgba("#FFFFFF"), bot_col=rgba("#E4EFF8"))

    # Printer body
    im = rounded_rect_grad(im, [S * 0.08, S * 0.36, S * 0.92, S * 0.80],
                           radius=S * 0.08,
                           top_col=rgba("#8A9099"), bot_col=rgba("#4C515A"),
                           outline=rgba("#30343B"), width=sw)

    # Dark inner front panel + paper output tray + green LED
    def _details(layer, d):
        # Dark recessed center
        d.rounded_rectangle([S * 0.20, S * 0.44, S * 0.80, S * 0.66],
                            radius=S * 0.04, fill=rgba("#32363D"))
        # Top slot highlight
        d.line([(S * 0.22, S * 0.42), (S * 0.78, S * 0.42)],
               fill=rgba("#BFC5CE"), width=max(1, int(sw * 0.7)))
        # Green power LED
        r = S * 0.048
        cx, cy = S * 0.83, S * 0.56
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=rgba("#36D854"),
                  outline=rgba("#186E28"), width=max(1, int(sw * 0.5)))
        # Output paper / tray at bottom
        d.rectangle([S * 0.22, S * 0.70, S * 0.78, S * 0.93],
                    fill=rgba("#EEF6FC"), outline=rgba("#4B6484"), width=sw)
        # Small color accent lines on printed sheet
        ly = S * 0.81
        d.line([(S * 0.30, ly), (S * 0.46, ly)], fill=rgba("#2D76D6"), width=max(2, int(S * 0.05)))
        d.line([(S * 0.50, ly), (S * 0.70, ly)], fill=rgba("#48A858"), width=max(2, int(S * 0.05)))
    return composite_layer(im, _details)


def icon_02_find(sz):
    """Dark grey binoculars."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))

    # Bridge between barrels
    im = rounded_rect_grad(im, [S * 0.36, S * 0.30, S * 0.64, S * 0.56],
                           radius=S * 0.04,
                           top_col=rgba("#7E838B"), bot_col=rgba("#4F535A"),
                           outline=rgba("#32353B"), width=sw)

    # Left and right barrels (eyepiece top + objective bottom)
    for sign in (-1, 1):
        cx = S * (0.30 if sign < 0 else 0.70)
        # Eyepiece
        im = rounded_rect_grad(
            im,
            [cx - S * 0.11, S * 0.10, cx + S * 0.11, S * 0.34],
            radius=S * 0.04,
            top_col=rgba("#90969F"), bot_col=rgba("#585D65"),
            outline=rgba("#32353B"), width=sw,
        )
        # Main lower tube
        pts = [
            (cx - S * 0.13, S * 0.28),
            (cx + S * 0.13, S * 0.28),
            (cx + S * 0.19, S * 0.86),
            (cx - S * 0.19, S * 0.86),
        ]
        im = poly_grad(im, pts, rgba("#868C95"), rgba("#494E55"),
                       outline=rgba("#2D3036"), width=sw)

    # Specular highlights + bottom lenses
    def _hl(layer, d):
        for cx in (S * 0.30, S * 0.70):
            d.line([(cx - S * 0.04, S * 0.36), (cx - S * 0.06, S * 0.74)],
                   fill=rgba("#CFD5DE", 160), width=max(2, int(S * 0.045)))
            d.rounded_rectangle([cx - S * 0.19, S * 0.78, cx + S * 0.19, S * 0.90],
                                radius=S * 0.04, fill=rgba("#5B6068"),
                                outline=rgba("#2D3036"), width=sw)
    return composite_layer(im, _hl)


def icon_03_metadata(sz):
    """Document sheet with '01' header and red metadata badge + gold tag."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))

    im = draw_page_sheet(im, S * 0.22, S * 0.07, S * 0.88, S * 0.93,
                         S * 0.17, sw, outline=BLUE_OUTLINE)

    # "01" text on top half + red badge + gold tag on left
    def _meta(layer, d):
        # Clean geometric "0" and "1" (deep navy so anti-aliased pixels stay crisp in dark mode too)
        t_col = rgba("#122B7A")
        t_sw = max(2, int(S * 0.065))
        d.rounded_rectangle([S * 0.34, S * 0.19, S * 0.52, S * 0.43],
                            radius=S * 0.06, outline=t_col, width=t_sw)
        d.line([(S * 0.65, S * 0.19), (S * 0.65, S * 0.43)],
               fill=t_col, width=t_sw)
        d.line([(S * 0.59, S * 0.24), (S * 0.65, S * 0.19)],
               fill=t_col, width=max(2, int(t_sw * 0.8)))

        # Red label banner across lower half
        d.rounded_rectangle([S * 0.26, S * 0.52, S * 0.90, S * 0.84],
                            radius=S * 0.07, fill=rgba("#CC1E1E"),
                            outline=rgba("#8E1010"), width=max(2, int(sw * 0.8)))
        # White lines inside red badge
        lsw = max(2, int(S * 0.055))
        d.line([(S * 0.38, S * 0.63), (S * 0.78, S * 0.63)], fill=rgba("#FFF0F0"), width=lsw)
        d.line([(S * 0.38, S * 0.74), (S * 0.68, S * 0.74)], fill=rgba("#FFD0D0"), width=lsw)

        # Gold tag/seal on left side
        d.ellipse([S * 0.07, S * 0.54, S * 0.33, S * 0.80],
                  fill=rgba("#F7B831"), outline=rgba("#B37610"), width=max(2, int(sw * 0.8)))
        d.ellipse([S * 0.16, S * 0.63, S * 0.24, S * 0.71], fill=rgba("#FFF5D0"))
    return composite_layer(im, _meta)


def icon_04_drag_hand(sz):
    """Classic crisp white open hand cursor with dark grey outline."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    outline = rgba("#3A3E44")
    fill = rgba("#FFFFFF")

    # Build smooth hand silhouette from rounded fingers + palm
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)

    # Palm
    md.rounded_rectangle([S * 0.28, S * 0.44, S * 0.84, S * 0.84], radius=S * 0.16, fill=255)
    md.polygon([(S * 0.32, S * 0.78), (S * 0.78, S * 0.78),
                (S * 0.72, S * 0.93), (S * 0.38, S * 0.93)], fill=255)

    # Thumb (angled left)
    md.line([(S * 0.31, S * 0.72), (S * 0.14, S * 0.54)], fill=255, width=int(S * 0.15))
    r_t = S * 0.075
    md.ellipse([S * 0.14 - r_t, S * 0.54 - r_t, S * 0.14 + r_t, S * 0.54 + r_t], fill=255)

    # 4 upright fingers: index, middle, ring, pinky
    fingers = [
        (0.32, 0.16, 0.48),
        (0.47, 0.09, 0.48),
        (0.62, 0.13, 0.48),
        (0.77, 0.24, 0.52),
    ]
    fw = S * 0.135
    for fx, fy0, fy1 in fingers:
        md.rounded_rectangle([S * fx - fw / 2, S * fy0, S * fx + fw / 2, S * fy1],
                             radius=fw / 2, fill=255)

    # Draw outline by dilating mask slightly via offset draws
    outline_layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    od = ImageDraw.Draw(outline_layer)
    # Create clean thick outline using circular kernel offsets
    steps = 16
    for k in range(steps):
        ang = 2 * math.pi * k / steps
        dx = int(round(math.cos(ang) * sw))
        dy = int(round(math.sin(ang) * sw))
        outline_layer.paste(outline, (dx, dy), mask)

    # Inner white fill with subtle bottom shading
    inner = fill_vgrad_mask((S, S), mask, rgba("#FFFFFF"), rgba("#E8EDF2"))
    im = Image.alpha_composite(outline_layer, inner)

    # Finger divider lines
    def _dividers(layer, d):
        dsw = max(2, int(sw * 0.72))
        d.line([(S * 0.395, S * 0.24), (S * 0.395, S * 0.47)], fill=outline, width=dsw)
        d.line([(S * 0.545, S * 0.20), (S * 0.545, S * 0.47)], fill=outline, width=dsw)
        d.line([(S * 0.695, S * 0.25), (S * 0.695, S * 0.49)], fill=outline, width=dsw)
        # Thumb crease
        d.line([(S * 0.26, S * 0.56), (S * 0.34, S * 0.66)], fill=outline, width=dsw)
    return composite_layer(im, _dividers)


def icon_05_select_text(sz):
    """Text I-beam cursor + small dark selection arrow with blue highlight."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.068)))
    col = rgba("#585D64")

    def _draw(layer, d):
        cx = S * 0.34
        # Vertical stem
        d.line([(cx, S * 0.12), (cx, S * 0.88)], fill=col, width=sw)
        # Top and bottom serifs
        cap = S * 0.16
        d.line([(cx - cap, S * 0.12), (cx + cap, S * 0.12)], fill=col, width=sw)
        d.line([(cx - cap, S * 0.88), (cx + cap, S * 0.88)], fill=col, width=sw)

        # Selection triangle/arrow pointing right with blue accent
        tri = [(S * 0.56, S * 0.30), (S * 0.88, S * 0.54), (S * 0.56, S * 0.78)]
        d.polygon(tri, fill=rgba("#30353D"))
        # Blue highlight edge along top-right of arrow (matching original!)
        d.line([tri[0], tri[1]], fill=rgba("#3B78E7"), width=max(2, int(S * 0.06)))
    return composite_layer(im, _draw)


def icon_06_select_rect(sz):
    """Dashed selection rectangle with crosshair '+' at bottom-right corner."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.068)))
    col = rgba("#555A62")

    def _draw(layer, d):
        x0, y0, x1, y1 = S * 0.12, S * 0.12, S * 0.84, S * 0.84
        # Draw dashed perimeter
        n_dash = 4
        for i in range(n_dash):
            t0 = i / n_dash
            t1 = (i + 0.58) / n_dash
            # Top
            d.line([(x0 + (x1 - x0) * t0, y0), (x0 + (x1 - x0) * t1, y0)], fill=col, width=sw)
            # Left
            d.line([(x0, y0 + (y1 - y0) * t0), (x0, y0 + (y1 - y0) * t1)], fill=col, width=sw)
            if i < n_dash - 1:
                # Bottom
                d.line([(x0 + (x1 - x0) * t0, y1), (x0 + (x1 - x0) * t1, y1)], fill=col, width=sw)
                # Right
                d.line([(x1, y0 + (y1 - y0) * t0), (x1, y0 + (y1 - y0) * t1)], fill=col, width=sw)
        # Clean top-right and bottom-left corners
        d.line([(x1 - S * 0.08, y0), (x1, y0), (x1, y0 + S * 0.08)], fill=col, width=sw)
        d.line([(x0, y1 - S * 0.08), (x0, y1), (x0 + S * 0.08, y1)], fill=col, width=sw)

        # Crosshair '+' at bottom-right corner
        cx, cy = S * 0.82, S * 0.82
        arm = S * 0.13
        d.line([(cx - arm, cy), (cx + arm, cy)], fill=rgba("#3A3F47"), width=sw)
        d.line([(cx, cy - arm), (cx, cy + arm)], fill=rgba("#3A3F47"), width=sw)
    return composite_layer(im, _draw)


def _draw_magnifier(sz, inner_fn=None):
    """Shared crisp magnifying glass base for icon 7 and icon 8."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.068)))

    # Handle (bottom-left to lens rim)
    def _handle(layer, d):
        d.line([(S * 0.14, S * 0.86), (S * 0.42, S * 0.58)],
               fill=rgba("#525862"), width=int(S * 0.15))
        d.line([(S * 0.15, S * 0.85), (S * 0.41, S * 0.59)],
               fill=rgba("#9CA3AE"), width=int(S * 0.06))
        r = S * 0.075
        d.ellipse([S * 0.14 - r, S * 0.86 - r, S * 0.14 + r, S * 0.86 + r],
                  fill=rgba("#525862"))
    im = composite_layer(im, _handle)

    # Lens circle (top-right)
    lbox = [S * 0.28, S * 0.08, S * 0.90, S * 0.70]
    im = ellipse_grad(im, lbox, rgba("#F4FAFF"), rgba("#C9E2F8"),
                      outline=BLUE_OUTLINE, width=sw)

    # Subtle glass glint
    def _glint(layer, d):
        d.arc([S * 0.36, S * 0.16, S * 0.82, S * 0.62], start=205, end=275,
              fill=rgba("#FFFFFF", 210), width=max(2, int(S * 0.045)))
        if inner_fn:
            inner_fn(d, S)
    return composite_layer(im, _glint)


def icon_07_magnify(sz):
    return _draw_magnifier(sz)


def icon_08_zoom_rect(sz):
    def _inner(d, S):
        # Blue corner brackets inside the lens
        x0, y0, x1, y1 = S * 0.46, S * 0.26, S * 0.72, S * 0.52
        arm = S * 0.085
        bw = max(2, int(S * 0.055))
        c = BLUE_DARK
        d.line([(x0, y0 + arm), (x0, y0), (x0 + arm, y0)], fill=c, width=bw)
        d.line([(x1 - arm, y0), (x1, y0), (x1, y0 + arm)], fill=c, width=bw)
        d.line([(x0, y1 - arm), (x0, y1), (x0 + arm, y1)], fill=c, width=bw)
        d.line([(x1 - arm, y1), (x1, y1), (x1, y1 - arm)], fill=c, width=bw)
    return _draw_magnifier(sz, _inner)


def _draw_nav_arrow(sz, direction="left", with_bar=False):
    """Sky-blue navigation arrows for First/Prev/Next/Last page."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))

    if with_bar:
        # Bar on left (for first) or right (for last)
        if direction == "left":
            im = rounded_rect_grad(im, [S * 0.08, S * 0.14, S * 0.22, S * 0.86],
                                   radius=S * 0.03, top_col=SKY_TOP, bot_col=SKY_BOT,
                                   outline=SKY_OUTLINE, width=sw)
            ax0, ax1 = S * 0.28, S * 0.92
            head_x = S * 0.58
        else:
            im = rounded_rect_grad(im, [S * 0.78, S * 0.14, S * 0.92, S * 0.86],
                                   radius=S * 0.03, top_col=SKY_TOP, bot_col=SKY_BOT,
                                   outline=SKY_OUTLINE, width=sw)
            ax0, ax1 = S * 0.08, S * 0.72
            head_x = S * 0.42
    else:
        ax0, ax1 = S * 0.10, S * 0.90
        head_x = S * 0.48 if direction == "left" else S * 0.52

    if direction == "left":
        pts = [
            (ax0, S * 0.50),
            (head_x, S * 0.16),
            (head_x, S * 0.35),
            (ax1, S * 0.35),
            (ax1, S * 0.65),
            (head_x, S * 0.65),
            (head_x, S * 0.84),
        ]
    else:
        pts = [
            (ax1, S * 0.50),
            (head_x, S * 0.16),
            (head_x, S * 0.35),
            (ax0, S * 0.35),
            (ax0, S * 0.65),
            (head_x, S * 0.65),
            (head_x, S * 0.84),
        ]

    im = poly_grad(im, pts, SKY_TOP, SKY_BOT, outline=SKY_OUTLINE, width=sw)
    return im


def icon_09_first_page(sz):
    return _draw_nav_arrow(sz, "left", with_bar=True)


def icon_10_prev_page(sz):
    return _draw_nav_arrow(sz, "left", with_bar=False)


def icon_11_next_page(sz):
    return _draw_nav_arrow(sz, "right", with_bar=False)


def icon_12_last_page(sz):
    return _draw_nav_arrow(sz, "right", with_bar=True)


def _draw_history_circle(sz, direction="left"):
    """Royal-blue circular badge with crisp white arrow (Back / Forward)."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))

    im = ellipse_grad(im, [S * 0.08, S * 0.08, S * 0.92, S * 0.92],
                      rgba("#5A88F0"), rgba("#274BB3"),
                      outline=rgba("#1D388A"), width=sw)

    def _arrow(layer, d):
        if direction == "left":
            pts = [
                (S * 0.24, S * 0.50),
                (S * 0.50, S * 0.26),
                (S * 0.50, S * 0.40),
                (S * 0.76, S * 0.40),
                (S * 0.76, S * 0.60),
                (S * 0.50, S * 0.60),
                (S * 0.50, S * 0.74),
            ]
        else:
            pts = [
                (S * 0.76, S * 0.50),
                (S * 0.50, S * 0.26),
                (S * 0.50, S * 0.40),
                (S * 0.24, S * 0.40),
                (S * 0.24, S * 0.60),
                (S * 0.50, S * 0.60),
                (S * 0.50, S * 0.74),
            ]
        d.polygon(pts, fill=rgba("#FFFFFF"))
    return composite_layer(im, _arrow)


def icon_13_back(sz):
    return _draw_history_circle(sz, "left")


def icon_14_forward(sz):
    return _draw_history_circle(sz, "right")


def icon_15_continuous(sz):
    """Two stacked vertical page sheets (Continuous layout)."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    # Top partial page (cropped at top)
    im = draw_page_sheet(im, S * 0.20, S * 0.04, S * 0.80, S * 0.44,
                         S * 0.01, sw, outline=BLUE_OUTLINE)
    # Bottom page with folded top-right corner
    im = draw_page_sheet(im, S * 0.20, S * 0.56, S * 0.80, S * 0.96,
                         S * 0.14, sw, outline=BLUE_OUTLINE)
    return im


def icon_16_facing(sz):
    """Two side-by-side page sheets (Facing layout)."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))
    im = draw_page_sheet(im, S * 0.07, S * 0.16, S * 0.46, S * 0.84,
                         S * 0.12, sw, outline=BLUE_OUTLINE, fold_corner="tl")
    im = draw_page_sheet(im, S * 0.54, S * 0.16, S * 0.93, S * 0.84,
                         S * 0.12, sw, outline=BLUE_OUTLINE, fold_corner="tr")
    return im


def _draw_zoom_circle(sz, is_plus):
    """Blue-rimmed light circle with crisp dark-blue minus or plus."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.068)))
    im = ellipse_grad(im, [S * 0.10, S * 0.10, S * 0.90, S * 0.90],
                      rgba("#FFFFFF"), rgba("#DCEBFA"),
                      outline=BLUE_OUTLINE, width=sw)

    def _sym(layer, d):
        bw = max(3, int(round(S * 0.115)))
        c = BLUE_DARK
        d.line([(S * 0.29, S * 0.50), (S * 0.71, S * 0.50)], fill=c, width=bw)
        if is_plus:
            d.line([(S * 0.50, S * 0.29), (S * 0.50, S * 0.71)], fill=c, width=bw)
    return composite_layer(im, _sym)


def icon_17_zoom_out(sz):
    return _draw_zoom_circle(sz, False)


def icon_18_zoom_in(sz):
    return _draw_zoom_circle(sz, True)


def icon_19_zoom_100(sz):
    """Page sheet with 4 blue tick/caliper marks on all 4 sides (100%)."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.24, S * 0.18, S * 0.76, S * 0.82,
                         S * 0.14, sw, outline=BLUE_OUTLINE)

    def _ticks(layer, d):
        tw = max(2, int(round(S * 0.06)))
        c = BLUE_DARK
        # Left T-bracket
        d.line([(S * 0.09, S * 0.38), (S * 0.09, S * 0.62)], fill=c, width=tw)
        d.line([(S * 0.09, S * 0.50), (S * 0.24, S * 0.50)], fill=c, width=tw)
        # Right T-bracket
        d.line([(S * 0.91, S * 0.38), (S * 0.91, S * 0.62)], fill=c, width=tw)
        d.line([(S * 0.76, S * 0.50), (S * 0.91, S * 0.50)], fill=c, width=tw)
        # Top T-bracket
        d.line([(S * 0.38, S * 0.06), (S * 0.62, S * 0.06)], fill=c, width=tw)
        d.line([(S * 0.50, S * 0.06), (S * 0.50, S * 0.18)], fill=c, width=tw)
        # Bottom T-bracket
        d.line([(S * 0.38, S * 0.94), (S * 0.62, S * 0.94)], fill=c, width=tw)
        d.line([(S * 0.50, S * 0.82), (S * 0.50, S * 0.94)], fill=c, width=tw)
    return composite_layer(im, _ticks)


def icon_20_fit_page(sz):
    """Page sheet framed by 4 blue corner triangles/brackets."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.24, S * 0.18, S * 0.76, S * 0.82,
                         S * 0.14, sw, outline=BLUE_OUTLINE)

    def _corners(layer, d):
        c = BLUE_DARK
        m = S * 0.07
        k = S * 0.23
        d.polygon([(m, m), (k, m), (m, k)], fill=c)
        d.polygon([(S - m, m), (S - k, m), (S - m, k)], fill=c)
        d.polygon([(m, S - m), (k, S - m), (m, S - k)], fill=c)
        d.polygon([(S - m, S - m), (S - k, S - m), (S - m, S - k)], fill=c)
    return composite_layer(im, _corners)


def icon_21_fit_width(sz):
    """Page sheet with left/right outward blue arrows."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.24, S * 0.14, S * 0.76, S * 0.86,
                         S * 0.14, sw, outline=BLUE_OUTLINE)

    def _arrows(layer, d):
        c = BLUE_DARK
        # Left triangle arrow pointing left
        d.polygon([(S * 0.05, S * 0.50), (S * 0.19, S * 0.36), (S * 0.19, S * 0.64)], fill=c)
        # Right triangle arrow pointing right
        d.polygon([(S * 0.95, S * 0.50), (S * 0.81, S * 0.36), (S * 0.81, S * 0.64)], fill=c)
    return composite_layer(im, _arrows)


def _draw_rotate(sz, right=False):
    """Classic rotate 90 deg left/right (upright triangle + rotated ghost + curved arrow)."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))

    # Upright vertical triangle on left (for CCW) or right (for CW),
    # horizontal ghost triangle on opposite side, curved arrow above.
    def _mirror_x(pts):
        return [(S - x, y) if right else (x, y) for (x, y) in pts]

    # Ghost horizontal triangle (before/after)
    ghost = _mirror_x([(S * 0.54, S * 0.84), (S * 0.92, S * 0.84), (S * 0.54, S * 0.52)])
    im = poly_grad(im, ghost, rgba("#E4EFFA", 200), rgba("#BCD4EE", 200),
                   outline=rgba("#7E9AC8"), width=max(2, int(sw * 0.85)))

    # Solid upright triangle
    solid = _mirror_x([(S * 0.10, S * 0.84), (S * 0.44, S * 0.84), (S * 0.44, S * 0.18)])
    im = poly_grad(im, solid, PAGE_TOP, PAGE_BOT, outline=BLUE_OUTLINE, width=sw)

    # Curved blue arrow at top
    def _arc(layer, d):
        c = BLUE_DARK
        aw = max(2, int(S * 0.068))
        if not right:
            # Counter-clockwise arrow curving from right-down to left-up
            d.arc([S * 0.36, S * 0.16, S * 0.88, S * 0.68], start=270, end=355, fill=c, width=aw)
            # Arrowhead pointing left at top
            d.polygon([
                (S * 0.50, S * 0.18),
                (S * 0.67, S * 0.08),
                (S * 0.67, S * 0.28),
            ], fill=c)
        else:
            d.arc([S * 0.12, S * 0.16, S * 0.64, S * 0.68], start=185, end=270, fill=c, width=aw)
            # Arrowhead pointing right at top
            d.polygon([
                (S * 0.50, S * 0.18),
                (S * 0.33, S * 0.08),
                (S * 0.33, S * 0.28),
            ], fill=c)
    return composite_layer(im, _arc)


def icon_22_rotate_left(sz):
    return _draw_rotate(sz, right=False)


def icon_23_rotate_right(sz):
    return _draw_rotate(sz, right=True)


def icon_24_display_color(sz):
    """Color display mode: page with red top block containing white 'C' + blue lines."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.14, S * 0.06, S * 0.86, S * 0.94,
                         S * 0.17, sw, outline=BLUE_OUTLINE,
                         top_col=rgba("#FFFFFF"), bot_col=rgba("#DDF0FF"))

    def _color(layer, d):
        # Red banner box inside top half
        d.rectangle([S * 0.25, S * 0.17, S * 0.72, S * 0.60], fill=rgba("#E03A3A"))
        # Crisp white 'C'
        fnt = load_font(int(S * 0.42), bold=True)
        d.text((S * 0.485, S * 0.38), "C", fill=rgba("#FFFFFF"), font=fnt, anchor="mm")
        # Blue text lines at bottom
        lsw = max(2, int(S * 0.06))
        d.line([(S * 0.26, S * 0.71), (S * 0.58, S * 0.71)], fill=rgba("#2956D6"), width=lsw)
        d.line([(S * 0.65, S * 0.71), (S * 0.75, S * 0.71)], fill=rgba("#2956D6"), width=lsw)
        d.line([(S * 0.26, S * 0.83), (S * 0.44, S * 0.83)], fill=rgba("#2956D6"), width=lsw)
        d.line([(S * 0.52, S * 0.83), (S * 0.75, S * 0.83)], fill=rgba("#2956D6"), width=lsw)
    return composite_layer(im, _color)


def icon_25_display_bw(sz):
    """B&W display mode: white page sheet with crisp black 'BW'."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.14, S * 0.06, S * 0.86, S * 0.94,
                         S * 0.17, sw, outline=BLUE_OUTLINE,
                         top_col=rgba("#FFFFFF"), bot_col=rgba("#E6ECF2"))

    def _bw(layer, d):
        fnt = load_font(int(S * 0.36), bold=True)
        # Deep navy-black so anti-aliased pixels stay crisp on white sheet in dark mode too
        d.text((S * 0.50, S * 0.65), "BW", fill=rgba("#122B7A"), font=fnt, anchor="mm")
    return composite_layer(im, _bw)


def icon_26_display_bg(sz):
    """Background layer: page with red top half and green 'B' + cyan 'g'."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.14, S * 0.06, S * 0.86, S * 0.94,
                         S * 0.17, sw, outline=BLUE_OUTLINE,
                         top_col=rgba("#FFFFFF"), bot_col=rgba("#C5E2F6"))

    def _bg(layer, d):
        # Red upper background block (clipped inside page borders)
        d.rectangle([S * 0.18, S * 0.14, S * 0.82, S * 0.66], fill=rgba("#E64A4A"))
        fnt = load_font(int(S * 0.40), bold=True)
        d.text((S * 0.37, S * 0.40), "B", fill=rgba("#0E6E24"), font=fnt, anchor="mm")
        d.text((S * 0.64, S * 0.43), "g", fill=rgba("#4FF0F5"), font=fnt, anchor="mm")
    im = composite_layer(im, _bg)
    # Re-draw crisp page corner fold & border over red block
    im = draw_page_sheet(im, S * 0.14, S * 0.06, S * 0.86, S * 0.94,
                         S * 0.17, sw, outline=BLUE_OUTLINE,
                         top_col=rgba("#FFFFFF", 0), bot_col=rgba("#FFFFFF", 0))
    return im


def icon_27_display_fg(sz):
    """Foreground layer: page sheet with magenta 'F' + blue 'g'."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    im = draw_page_sheet(im, S * 0.14, S * 0.06, S * 0.86, S * 0.94,
                         S * 0.17, sw, outline=BLUE_OUTLINE,
                         top_col=rgba("#FFFFFF"), bot_col=rgba("#E2EAF2"))

    def _fg(layer, d):
        fnt = load_font(int(S * 0.42), bold=True)
        d.text((S * 0.37, S * 0.62), "F", fill=rgba("#D91BD9"), font=fnt, anchor="mm")
        d.text((S * 0.64, S * 0.64), "g", fill=rgba("#1838F0"), font=fnt, anchor="mm")
    return composite_layer(im, _fg)


# ==============================================================================
# 4 DICTIONARY BAR ICONS
# ==============================================================================

def dict_00_lookup(sz):
    """Sky-blue right-pointing lookup triangle."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.055)))
    pts = [(S * 0.24, S * 0.14), (S * 0.82, S * 0.50), (S * 0.24, S * 0.86)]
    return poly_grad(im, pts, SKY_TOP, SKY_BOT, outline=SKY_OUTLINE, width=sw)


def _draw_dict_books(sz, direction="left"):
    """Stacked blue dictionary books with cyan left/right arrow."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.048)))

    # 3 stacked books back-to-front
    for idx in (2, 1, 0):
        ox = idx * S * 0.12
        oy = (2 - idx) * S * 0.09
        x0, y0 = S * 0.10 + ox, S * 0.08 + oy
        x1, y1 = x0 + S * 0.54, y0 + S * 0.68
        im = rounded_rect_grad(im, [x0, y0, x1, y1], radius=S * 0.04,
                               top_col=rgba("#6694D4"), bot_col=rgba("#3860A0"),
                               outline=rgba("#244278"), width=sw)
        # White pages edge along top of book
        def _edge(layer, d, a=x0, b=y0, c=x1):
            d.line([(a + S * 0.05, b + S * 0.05), (c - S * 0.05, b + S * 0.05)],
                   fill=rgba("#EEF5FC"), width=max(2, int(S * 0.045)))
        im = composite_layer(im, _edge)

    # Bright cyan arrow at bottom-center
    if direction == "left":
        pts = [
            (S * 0.24, S * 0.72),
            (S * 0.46, S * 0.54),
            (S * 0.46, S * 0.64),
            (S * 0.74, S * 0.64),
            (S * 0.74, S * 0.80),
            (S * 0.46, S * 0.80),
            (S * 0.46, S * 0.90),
        ]
    else:
        pts = [
            (S * 0.78, S * 0.72),
            (S * 0.56, S * 0.54),
            (S * 0.56, S * 0.64),
            (S * 0.28, S * 0.64),
            (S * 0.28, S * 0.80),
            (S * 0.56, S * 0.80),
            (S * 0.56, S * 0.90),
        ]
    im = poly_grad(im, pts, rgba("#9CE8FF"), rgba("#32B8F0"),
                   outline=rgba("#185C96"), width=max(2, int(sw * 0.85)))
    return im


def dict_01_prev(sz):
    return _draw_dict_books(sz, "left")


def dict_02_next(sz):
    return _draw_dict_books(sz, "right")


def dict_03_info(sz):
    """Royal-blue info circle with crisp white 'i'."""
    S = sz * SS
    im = make_canvas(sz)
    sw = max(2, int(round(S * 0.052)))
    im = ellipse_grad(im, [S * 0.08, S * 0.08, S * 0.92, S * 0.92],
                      rgba("#5A88F0"), rgba("#274BB3"),
                      outline=rgba("#1D388A"), width=sw)

    def _info(layer, d):
        # Dot
        r = S * 0.075
        d.ellipse([S * 0.50 - r, S * 0.26 - r, S * 0.50 + r, S * 0.26 + r], fill=rgba("#FFFFFF"))
        # Stem
        d.rounded_rectangle([S * 0.43, S * 0.42, S * 0.57, S * 0.78],
                            radius=S * 0.03, fill=rgba("#FFFFFF"))
    return composite_layer(im, _info)


MAIN_ICONS = [
    icon_00_open,
    icon_01_print,
    icon_02_find,
    icon_03_metadata,
    icon_04_drag_hand,
    icon_05_select_text,
    icon_06_select_rect,
    icon_07_magnify,
    icon_08_zoom_rect,
    icon_09_first_page,
    icon_10_prev_page,
    icon_11_next_page,
    icon_12_last_page,
    icon_13_back,
    icon_14_forward,
    icon_15_continuous,
    icon_16_facing,
    icon_17_zoom_out,
    icon_18_zoom_in,
    icon_19_zoom_100,
    icon_20_fit_page,
    icon_21_fit_width,
    icon_22_rotate_left,
    icon_23_rotate_right,
    icon_24_display_color,
    icon_25_display_bw,
    icon_26_display_bg,
    icon_27_display_fg,
]

DICT_ICONS = [
    dict_00_lookup,
    dict_01_prev,
    dict_02_next,
    dict_03_info,
]


def make_grayed(img):
    """Create disabled/grayed version matching classic WinDjView appearance."""
    w, h = img.size
    src = img.tobytes()
    dst = bytearray(len(src))
    for i in range(0, len(src), 4):
        r, g, b, a = src[i], src[i + 1], src[i + 2], src[i + 3]
        if a == 0:
            continue
        luma = int(0.299 * r + 0.587 * g + 0.114 * b)
        # Soft neutral grey with reduced alpha so it looks muted in both light & dark modes
        gv = min(235, int(132 + luma * 0.40))
        ga = int(a * 0.58)
        dst[i] = gv
        dst[i + 1] = gv
        dst[i + 2] = gv
        dst[i + 3] = ga
    return Image.frombytes("RGBA", (w, h), bytes(dst))


def save_bmp32(img, path):
    """Save RGBA Pillow image as Windows 32-bit BGRA BMP (BI_RGB, bottom-up, straight alpha)."""
    w, h = img.size
    raw = img.tobytes()
    row_bytes = w * 4
    img_size = row_bytes * h
    bfOffBits = 54
    bfSize = bfOffBits + img_size

    header = struct.pack(
        "<2sIHHI",
        b"BM",
        bfSize,
        0,
        0,
        bfOffBits,
    )
    dib = struct.pack(
        "<IiiHHIIiiII",
        40,         # biSize (BITMAPINFOHEADER)
        w,          # biWidth
        h,          # biHeight (positive = bottom-up)
        1,          # biPlanes
        32,         # biBitCount
        0,          # biCompression = BI_RGB
        img_size,   # biSizeImage
        2835,       # biXPelsPerMeter (~72 dpi)
        2835,       # biYPelsPerMeter
        0,          # biClrUsed
        0,          # biClrImportant
    )

    pixels = bytearray(img_size)
    for y in range(h):
        src_row = (h - 1 - y) * row_bytes
        dst_row = y * row_bytes
        for x in range(w):
            si = src_row + x * 4
            di = dst_row + x * 4
            r, g, b, a = raw[si], raw[si + 1], raw[si + 2], raw[si + 3]
            if a == 0:
                pixels[di:di + 4] = b"\x00\x00\x00\x00"
            else:
                pixels[di] = b
                pixels[di + 1] = g
                pixels[di + 2] = r
                pixels[di + 3] = a

    with open(path, "wb") as f:
        f.write(header)
        f.write(dib)
        f.write(pixels)


def build_strip(icons, sz):
    strip = Image.new("RGBA", (sz * len(icons), sz), (0, 0, 0, 0))
    for i, fn in enumerate(icons):
        hi = fn(sz)
        tile = downsample_premul(hi, sz, sz)
        strip.paste(tile, (i * sz, 0))
    return strip


def main():
    for sz in (24, 32):
        main_strip = build_strip(MAIN_ICONS, sz)
        save_bmp32(main_strip, os.path.join(SCRIPT_DIR, f"Toolbar_{sz}.bmp"))
        save_bmp32(make_grayed(main_strip), os.path.join(SCRIPT_DIR, f"Toolbar_{sz}_grayed.bmp"))

        dict_strip = build_strip(DICT_ICONS, sz)
        save_bmp32(dict_strip, os.path.join(SCRIPT_DIR, f"dictbar_{sz}.bmp"))
        save_bmp32(make_grayed(dict_strip), os.path.join(SCRIPT_DIR, f"dictbar_{sz}_grayed.bmp"))
        print(f"Generated {sz}x{sz} strips ({len(MAIN_ICONS)} main + {len(DICT_ICONS)} dict)")


if __name__ == "__main__":
    main()
