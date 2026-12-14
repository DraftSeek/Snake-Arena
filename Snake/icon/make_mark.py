#!/usr/bin/env python3
"""
make_mark.py — 生成一个「小尺寸优先」的简化标志（网站导航栏 / favicon 用）。

为什么需要它：完整的游戏图标在 256px 很好看，但缩到 30px 时，
蛇身的圆环和两只眼睛会糊成一个绿点。所以这里单独画一个
笔画更粗、元素更少的版本：
  - 更粗的蛇身环（减少分节数，增大每节半径）
  - 只保留一只更大的眼睛（或干脆省略）
  - 更高的对比度
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))

BODY   = (0x5B, 0xE8, 0x4A)
ACCENT = (0xB6, 0xFF, 0x7A)
DARK   = (0x1E, 0x6B, 0x1E)
BG     = (0x0A, 0x10, 0x1E)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def draw_mark(size, oversample=8):
    S = size * oversample
    cx = cy = S / 2.0
    R = S * 0.5

    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # ---- 底盘 ----
    for i in range(40, 0, -1):
        t = i / 40.0
        r = R * t
        d.ellipse([cx - r, cy - r, cx + r, cy + r],
                  fill=lerp((0x14, 0x1E, 0x33), BG, t) + (255,))

    # ---- 简化蛇身：一段粗的开口圆环（约 300°）----
    # 用少量粗圆点组成，保证小尺寸下依然连续有力
    ring_r = R * 0.50
    tube = S * 0.098                      # 管子半径（比完整图标粗）
    start_a, end_a = -50, 190             # 留出缺口给蛇头

    segs = 30
    pts = []
    for i in range(segs + 1):
        t = i / float(segs)
        ang = math.radians(start_a + (end_a - start_a) * t)
        x = cx + math.cos(ang) * ring_r
        y = cy + math.sin(ang) * ring_r
        # 尾端略微收细
        r = tube * (0.62 + 0.38 * t)
        pts.append((x, y, r))

    # 深色描边
    ol = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    od = ImageDraw.Draw(ol)
    for (x, y, r) in pts:
        rr = r + S * 0.020
        od.ellipse([x - rr, y - rr, x + rr, y + rr], fill=DARK + (255,))
    img.alpha_composite(ol)

    # 绿色本体
    bl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(bl)
    for (x, y, r) in pts:
        bd.ellipse([x - r, y - r, x + r, y + r], fill=BODY + (255,))
    img.alpha_composite(bl)

    # ---- 蛇头：大而实，位于环的缺口处 ----
    hx, hy = pts[-1][0], pts[-1][1]
    head_r = S * 0.175

    od2 = ImageDraw.Draw(img)
    od2.ellipse([hx - head_r - S * 0.020, hy - head_r - S * 0.020,
                 hx + head_r + S * 0.020, hy + head_r + S * 0.020], fill=DARK + (255,))
    od2.ellipse([hx - head_r, hy - head_r, hx + head_r, hy + head_r], fill=BODY + (255,))

    # 头部高光
    hl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hl)
    arc = head_r * 0.58
    hd.ellipse([hx - arc, hy - arc, hx + arc, hy + arc], fill=ACCENT + (150,))
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)
    md.pieslice([hx - arc * 1.3, hy - arc * 1.3, hx + arc * 1.3, hy + arc * 1.3],
                start=200, end=290, fill=255)
    hl.putalpha(Image.composite(hl.getchannel("A"), Image.new("L", (S, S), 0), mask))
    hl = hl.filter(ImageFilter.GaussianBlur(S * 0.012))
    img.alpha_composite(hl)

    # ---- 眼睛：只画一只，但更大更清楚（小尺寸可读性优先）----
    d3 = ImageDraw.Draw(img)
    eye_r = head_r * 0.40
    ex = hx + head_r * 0.22
    ey = hy - head_r * 0.16
    d3.ellipse([ex - eye_r, ey - eye_r, ex + eye_r, ey + eye_r], fill=(255, 255, 255, 255))
    pr = eye_r * 0.52
    d3.ellipse([ex - pr + eye_r * 0.18, ey - pr - eye_r * 0.06,
                ex + pr + eye_r * 0.18, ey + pr - eye_r * 0.06],
               fill=(0x08, 0x0C, 0x16, 255))

    # ---- 发光 ----
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for (x, y, r) in pts:
        rr = r * 1.9
        gd.ellipse([x - rr, y - rr, x + rr, y + rr], fill=BODY + (40,))
    gd.ellipse([hx - head_r * 1.7, hy - head_r * 1.7,
                hx + head_r * 1.7, hy + head_r * 1.7], fill=BODY + (80,))
    glow = glow.filter(ImageFilter.GaussianBlur(S * 0.05))

    out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    out.alpha_composite(glow)
    out.alpha_composite(img)
    return out.resize((size, size), Image.LANCZOS)


def main():
    # 网站用：导航栏显示 30px，2x 屏需要 60px，取 128 足够清晰
    for s in (128, 64, 32):
        draw_mark(s).save(os.path.join(HERE, "mark_%d.png" % s))
    draw_mark(128).save(os.path.join(HERE, "mark.png"))

    # 拼一张对比图：小尺寸下 mark vs 完整图标
    sizes = [16, 24, 32, 48, 64]
    pad = 12
    W = sum(sizes) + pad * (len(sizes) + 1)
    H = 64 + pad * 3 + 20
    sheet = Image.new("RGBA", (W, H), (16, 20, 32, 255))
    x = pad
    for s in sizes:
        sheet.alpha_composite(draw_mark(s), (x, pad + (64 - s) // 2))
        x += s + pad
    x = pad
    for s in sizes:
        ic = Image.open(os.path.join(HERE, "snake.ico"))
        ic.size = (s, s)
        ic.load()
        sheet.alpha_composite(ic.convert("RGBA"), (x, pad * 2 + 64 + (64 - s) // 2))
        x += s + pad
    sheet.save(os.path.join(HERE, "_mark_cmp.png"))
    print("wrote mark.png / mark_128 / mark_64 / mark_32 与对比图 _mark_cmp.png")


if __name__ == "__main__":
    main()
