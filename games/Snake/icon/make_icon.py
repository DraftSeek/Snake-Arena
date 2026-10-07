#!/usr/bin/env python3
"""
make_icon.py — 程序化生成 SNAKE ARENA 图标。

设计沿用游戏本体自己的视觉语言（见 src/part03_world.h）：
  - 一节一节的蛇身沿路径盘绕（游戏的核心视觉特征）
  - 蛇头带白底黑瞳的眼睛
  - NEON GREEN 皮肤配色 body=#5BE84A accent=#B6FF7A dark=#1E6B1E
  - 深色圆形底盘，呼应游戏里昏暗的竞技场
无需任何外部素材，全部用代码画出来。
"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))

# 游戏 skin 0 "NEON GREEN": body / accent / dark
BODY   = (0x5B, 0xE8, 0x4A)
ACCENT = (0xB6, 0xFF, 0x7A)
DARK   = (0x1E, 0x6B, 0x1E)

BG_OUT = (0x08, 0x0C, 0x18)
BG_IN  = (0x18, 0x26, 0x40)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def draw_icon(size):
    """在 4x 超采样下绘制，最后缩回目标尺寸。"""
    S = size * 4
    cx = cy = S / 2.0
    R = S * 0.5

    base = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(base)

    # ---- 1. 圆形底盘（由外到内叠同心圆做出径向渐变）----
    steps = 72
    for i in range(steps, 0, -1):
        t = i / steps
        r = R * t
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=lerp(BG_IN, BG_OUT, t) + (255,))

    edge = R * 0.97
    d.ellipse([cx - edge, cy - edge, cx + edge, cy + edge],
              outline=(0x2E, 0x52, 0x40, 255), width=max(2, int(S * 0.011)))

    # ---- 2. 蛇身路径：一条 S 形曲线，从右下绕到左上 ----
    # 参数化：角度从 -55° 扫到 200°，半径先收后放，形成盘绕感
    segs = 26
    pts = []
    for i in range(segs):
        t = i / (segs - 1.0)
        ang = math.radians(-58 + t * 268)
        rad = R * (0.52 + 0.20 * math.sin(t * math.pi * 1.15) - t * 0.13)
        x = cx + math.cos(ang) * rad
        y = cy + math.sin(ang) * rad
        pts.append((x, y, t))

    # 每一节是一个独立的圆 —— 这样才看得出「一节一节」的蛇身
    head_t = 1.0
    body_r_max = S * 0.062
    body_r_min = S * 0.040

    def seg_radius(t):
        # 靠近蛇头处更粗（游戏里蛇身随路径渐细）
        return body_r_max - (body_r_max - body_r_min) * t

    # 深色描边层（整体外扩后合成为轮廓）
    outline = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    od = ImageDraw.Draw(outline)
    for (x, y, t) in pts:
        r = seg_radius(t) + S * 0.013
        od.ellipse([x - r, y - r, x + r, y + r], fill=DARK + (255,))

    body = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(body)
    for (x, y, t) in pts:
        r = seg_radius(t)
        bd.ellipse([x - r, y - r, x + r, y + r], fill=BODY + (255,))

    # 蛇身上的高光（accent），偏左上，模拟顶光
    sheen = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sheen)
    for (x, y, t) in pts:
        r = seg_radius(t) * 0.44
        ox, oy = x - r * 0.42, y - r * 0.52
        sd.ellipse([ox - r, oy - r, ox + r, oy + r], fill=ACCENT + (120,))
    sheen = sheen.filter(ImageFilter.GaussianBlur(S * 0.006))

    base.alpha_composite(outline)
    base.alpha_composite(body)
    base.alpha_composite(sheen)

    # ---- 3. 蛇头：独立、更大、位于曲线末端（左上方向）----
    # 末端点在 pts[-1]，朝外再推一点，避免和身体糊在一起
    hx, hy, _ = pts[-1]
    # 让蛇头稍微离开身体末节
    vx, vy = hx - cx, hy - cy
    n = math.hypot(vx, vy) or 1.0
    hx += vx / n * S * 0.045
    hy += vy / n * S * 0.045

    head_r = S * 0.135

    d2 = ImageDraw.Draw(base)
    d2.ellipse([hx - head_r - S * 0.014, hy - head_r - S * 0.014,
                hx + head_r + S * 0.014, hy + head_r + S * 0.014], fill=DARK + (255,))
    d2.ellipse([hx - head_r, hy - head_r, hx + head_r, hy + head_r], fill=BODY + (255,))

    # 头部高光：沿头部左上缘的一小段圆弧，而不是一整块
    hl = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hl)
    arc_r = head_r * 0.60
    hd.ellipse([hx - arc_r, hy - arc_r, hx + arc_r, hy + arc_r],
               fill=ACCENT + (150,))
    # 用蒙版把这块高光裁成「上缘一牙」，避免糊成不规则色块
    mask = Image.new("L", (S, S), 0)
    md = ImageDraw.Draw(mask)
    md.pieslice([hx - arc_r * 1.25, hy - arc_r * 1.25,
                 hx + arc_r * 1.25, hy + arc_r * 1.25],
                start=196, end=286, fill=255)
    hl.putalpha(Image.composite(hl.getchannel("A"),
                                Image.new("L", (S, S), 0), mask))
    hl = hl.filter(ImageFilter.GaussianBlur(S * 0.011))
    base.alpha_composite(hl)

    d3 = ImageDraw.Draw(base)

    # ---- 4. 眼睛：白底黑瞳，朝向蛇头前进方向 ----
    going = math.atan2(hy - cy, hx - cx)          # 蛇头朝外的方向
    perp = going + math.pi / 2

    eye_r = head_r * 0.325
    pupil_r = eye_r * 0.50
    for sx in (-1, 1):
        ex = hx + math.cos(perp) * sx * head_r * 0.46 + math.cos(going) * head_r * 0.12
        ey = hy + math.sin(perp) * sx * head_r * 0.46 + math.sin(going) * head_r * 0.12
        d3.ellipse([ex - eye_r, ey - eye_r, ex + eye_r, ey + eye_r], fill=(255, 255, 255, 255))
        # 瞳孔往前看
        px = ex + math.cos(going) * eye_r * 0.32
        py = ey + math.sin(going) * eye_r * 0.32
        d3.ellipse([px - pupil_r, py - pupil_r, px + pupil_r, py + pupil_r],
                   fill=(0x08, 0x0C, 0x16, 255))

    # ---- 5. 外发光 ----
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for (x, y, t) in pts:
        r = seg_radius(t) * 1.6
        gd.ellipse([x - r, y - r, x + r, y + r], fill=BODY + (46,))
    gd.ellipse([hx - head_r * 1.55, hy - head_r * 1.55,
                hx + head_r * 1.55, hy + head_r * 1.55], fill=BODY + (86,))
    glow = glow.filter(ImageFilter.GaussianBlur(S * 0.045))

    out = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    out.alpha_composite(glow)
    out.alpha_composite(base)

    return out.resize((size, size), Image.LANCZOS)


def main():
    sizes = [256, 128, 64, 48, 32, 24, 16]
    imgs = {s: draw_icon(s) for s in sizes}

    imgs[256].save(os.path.join(HERE, "snake_icon.png"))

    ico_path = os.path.join(HERE, "snake.ico")
    imgs[256].save(ico_path, format="ICO",
                   sizes=[(s, s) for s in sizes],
                   append_images=[imgs[s] for s in sizes if s != 256])

    print("wrote snake.ico  sizes=%s" % sizes)
    print("wrote snake_icon.png")


if __name__ == "__main__":
    main()
