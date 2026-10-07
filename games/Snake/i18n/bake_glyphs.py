# -*- coding: utf-8 -*-
"""
把 strings.py 里用到的所有字符烘焙成 4-bit 灰度字形，输出 C++ 头文件。

为什么这么做
------------
游戏原本的字体是自绘 5x7 点阵（part02_font.h），只有大写 ASCII，
小写字母直接镜像大写。要支持中日韩俄就必须自带字形。

嵌入整份字体（Noto Sans SC 未压缩 17 MB）会把 exe 从 600 KB 撑到十几 MB，
所以只烘焙真正用到的那两百多个字符。

为什么是 4-bit 灰度而不是 1-bit
-------------------------------
先试过纯二值点阵：汉字在 12/16 px 下笔画会碎成断点，即使加到 20 px，
'竞'、'语'、'言' 这类多横画的字仍然会断。原因是汉字的横画在点阵里
只有 1 px 宽，二值化后相邻横画之间的空隙被吃掉，结构就散了。

保留 4-bit 灰度（16 级）后，绘制时做 alpha 混合，笔画能连贯可读，
而放大时仍然是硬边缘的像素块 —— 观感接近原来的点阵字体。

字形来源（全部自由许可，允许嵌入再分发）
----------------------------------------
  * 简体中文汉字：Noto Sans SC      (SIL OFL 1.1)
  * 日文假名：    Noto Sans JP      (SIL OFL 1.1)
  * 韩文谚文：    Noto Sans KR      (SIL OFL 1.1)
  * 拉丁/西里尔/希腊：DejaVu Sans   (Bitstream Vera 派生，自由许可)

关键坑（踩过，别重犯）
----------------------
1. **Noto Sans SC / JP 里没有谚文字形**，却不会报错，而是返回 .notdef
   「豆腐块」。若只判断「渲染出来有没有墨迹」，SC 会替所有韩文成功
   「渲染」出同一个方块，导致 64 个韩文全变成一模一样的图案。
   覆盖判定必须查字体真正的 cmap 表（用 fontTools），不是看渲染结果。

2. **缩放基准不能是墨迹高度**。'一'、'ー'、'—' 这类只有一条细横线的
   字，墨迹高度只有 1-2 px；按墨迹高度放大到 GLYPH_H 会把横向拉成
   十几倍，得到 200 px 宽的怪物。

3. **缩放基准也不能是整个 em**。em 里含行距，汉字墨迹只占 em 约 63%
   （实测 Noto Sans SC 72px：em=105，'贪' 墨迹高 66），按 em 缩放会让
   所有汉字小一圈。最终用 em*0.72 作为基准。
"""

import os
import sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import strings  # noqa: E402

FONT_DIR = os.path.join(os.path.dirname(HERE), "_fonts")
# 字体不随仓库分发：三个 Noto Sans 合计 38 MB，而烘焙产物
# src/part01b_glyphs.h 才是构建真正需要的东西，它已经提交了。
# 只有要改文案、加语言时才需要重新烘焙，届时把下面三个文件放进 _fonts/：
#   https://fonts.google.com/noto/specimen/Noto+Sans+SC
#   https://fonts.google.com/noto/specimen/Noto+Sans+JP
#   https://fonts.google.com/noto/specimen/Noto+Sans+KR
# 日常 build.bat / g++ 编译不需要 Python，也不需要字体。

# 字身高度（像素）。20 是实测能让多横画汉字保持结构的下限附近，
# 配合 4-bit 灰度后笔画连贯，标题放大 2-3 倍也够清晰。
GLYPH_H = 20
SUPERSAMPLE = 4      # 超采样倍数：先大后缩，避免 hinting 让笔画粗细乱跳
EM_RATIO = 0.72      # 汉字墨迹约占 em 的比例，见上面第 3 条
LEVELS = 16          # 灰度级数（4-bit）

FONT_SOURCES = [
    ("sc", os.path.join(FONT_DIR, "NotoSansSC-Regular.ttf")),
    ("jp", os.path.join(FONT_DIR, "NotoSansJP-Regular.ttf")),
    ("kr", os.path.join(FONT_DIR, "NotoSansKR-Regular.ttf")),
    ("lat", r"C:\Windows\Fonts\DejaVuSans.ttf"),
]

# 4-bit 灰度用 16 进制字符编码，每像素 1 个字符，紧凑且好读。
HEXD = "0123456789abcdef"


class Source:
    """一套字体 + 它真实的 cmap 覆盖集。"""

    def __init__(self, tag, path):
        self.tag = tag
        self.path = path
        self.cmap = set()
        self.ok = False
        self._cache = {}
        if not os.path.exists(path):
            return
        self.ok = True
        try:
            from fontTools.ttLib import TTFont
            tt = TTFont(path, fontNumber=0, lazy=True)
            for table in tt["cmap"].tables:
                if table.isUnicode():
                    self.cmap.update(table.cmap.keys())
            tt.close()
        except Exception as e:
            print("WARN: cannot read cmap of %s: %s" % (path, e))
            self.cmap = None   # 退化为「假定全都覆盖」

    def covers(self, cp):
        if self.cmap is None:
            return True
        return cp in self.cmap

    def font(self, size):
        if size not in self._cache:
            self._cache[size] = ImageFont.truetype(self.path, size)
        return self._cache[size]


def pick_source(cp, sources):
    for s in sources:
        if s.ok and s.covers(cp):
            return s
    return None


def bake_one(src, ch):
    """把一个字符渲成 4-bit 灰度点阵。返回 (w, h, rows) 或 None。

    rows 里每个元素是一个字符串，每字符代表一个像素的灰度（0..f）。
    """
    big_size = GLYPH_H * SUPERSAMPLE
    big = src.font(big_size)
    try:
        asc, desc = big.getmetrics()
    except Exception:
        asc, desc = big_size, 0
    em = float(asc + desc)
    if em <= 0:
        asc, desc, em = big_size, 0, float(big_size)

    pad = big_size
    boxw = int(em * 4) + pad
    boxh = int(em * 2) + pad
    img = Image.new("L", (boxw, boxh), 0)
    d = ImageDraw.Draw(img)
    try:
        d.text((pad, pad), ch, font=big, fill=255)
    except Exception:
        return None
    bb = img.getbbox()
    if bb is None:
        return None
    img = img.crop(bb)

    # 缩放基准 em*EM_RATIO —— 见文件头第 2、3 条原因
    scale = GLYPH_H / (em * EM_RATIO)
    tw = max(1, int(round(img.width * scale)))
    th = max(1, int(round(img.height * scale)))
    th = min(th, GLYPH_H)
    img = img.resize((tw, th), Image.LANCZOS)

    px = img.load()
    grid = []
    for y in range(th):
        row = []
        for x in range(tw):
            v = px[x, y]
            # 259 而非 255：让接近全白的像素稳稳落到最高档
            lv = (v * LEVELS) // 259
            row.append(min(LEVELS - 1, lv))
        grid.append(row)

    # 低于这个灰度的像素直接当空，避免整片极淡的噪声撑出多余边距
    def col_empty(x):
        return all(grid[y][x] <= 1 for y in range(len(grid)))
    def row_empty(y):
        return all(v <= 1 for v in grid[y])

    while grid and row_empty(0):
        grid.pop(0)
    while grid and row_empty(len(grid) - 1):
        grid.pop()
    while grid and col_empty(0):
        for y in range(len(grid)):
            grid[y].pop(0)
    while grid and grid[0] and col_empty(len(grid[0]) - 1):
        for y in range(len(grid)):
            grid[y].pop()
    if not grid or not grid[0]:
        return None
    return (len(grid[0]), len(grid), grid)


def main():
    chars = sorted(strings.all_chars())
    if not chars:
        print("no non-ascii chars to bake")
        return 1

    sources = [Source(t, p) for t, p in FONT_SOURCES]
    for s in sources:
        print("source %-4s ok=%-5s cmap=%s" % (s.tag, s.ok, len(s.cmap) if s.cmap else "n/a"))

    glyphs = []
    missing = []
    used = {}
    for ch in chars:
        cp = ord(ch)
        src = pick_source(cp, sources)
        if src is None:
            missing.append(ch); continue
        made = bake_one(src, ch)
        if made is None:
            missing.append(ch); continue
        used[src.tag] = used.get(src.tag, 0) + 1
        glyphs.append((cp, made[0], made[1], made[2]))

    if missing:
        print("MISSING %d: %s" % (len(missing), "".join(missing)))
        return 1
    print("baked %d glyphs by source: %s" % (len(glyphs), used))

    # 字形必须按码位升序，C++ 侧才能二分查找
    glyphs.sort(key=lambda g: g[0])

    out = []
    out.append("// Generated by i18n/bake_glyphs.py -- do not edit by hand.")
    out.append("//")
    out.append("// Glyph sources (all freely licensed, redistribution permitted):")
    out.append("//   Noto Sans SC / JP / KR   SIL OFL 1.1")
    out.append("//   DejaVu Sans              Bitstream Vera derivative, free licence")
    out.append("//")
    out.append("// %d non-ASCII glyphs, %d px body height, 4-bit grey (0..f)." % (len(glyphs), GLYPH_H))
    out.append("// Grey rather than 1-bit: CJK horizontal strokes are only 1px wide and")
    out.append("// fall apart into disconnected dots when thresholded to black/white.")
    out.append("")
    out.append("#ifndef SNAKE_GLYPHS_H")
    out.append("#define SNAKE_GLYPHS_H")
    out.append("")
    out.append("// struct BitGlyph is declared in part00b_glyph_decl.h, which sorts")
    out.append("// before the text drawing layer that needs it.")
    out.append("// 'rows' holds one grey level per pixel: '0' faintest, 'f' solid.")
    out.append("")
    out.append("static const int GLYPH_COUNT = %d;" % len(glyphs))
    out.append("static const int GLYPH_MAX_H = %d;" % GLYPH_H)
    out.append("static const BitGlyph GLYPHS[GLYPH_COUNT] = {")
    for cp, w, h, grid in glyphs:
        rows = ["".join(HEXD[v] for v in row) for row in grid]
        rows += [""] * (GLYPH_H - len(rows))
        body = ",".join('"%s"' % r for r in rows)
        # 注释里放原字，便于人工核对；非 ASCII 用转义保证源码纯 ASCII
        out.append("  { 0x%04Xu, %d, %d, { %s } }," % (cp, w, h, body))
    out.append("};")
    out.append("")
    out.append("#endif // SNAKE_GLYPHS_H")

    # 名字必须排在 part02b_i18n.h（绘制层）之前，否则绘制层看不到 GLYPHS。
    # build.py 按字母序拼接，"part01b_" 早于 "part02b_"。
    dst = os.path.abspath(os.path.join(HERE, "..", "src", "part01b_glyphs.h"))
    with open(dst, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print("wrote %s  (%d bytes)" % (dst, os.path.getsize(dst)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
