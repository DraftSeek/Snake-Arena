
// ============================================================================
//  part02b_i18n.h - UTF-8 aware text drawing
// ============================================================================
//  The original font (part02_font.h) is a 5x7 bitmap with uppercase ASCII
//  only; lowercase letters are literally mirrored uppercase.  That cannot
//  express Chinese, Japanese, Korean or Cyrillic, so this layer adds:
//
//    * a UTF-8 decoder (the language table in part04b_lang.h is UTF-8)
//    * a bitmap-glyph pool baked from Noto Sans SC/JP/KR and DejaVu Sans
//      (part06c_glyphs.h), stored as 4-bit grey so CJK strokes stay joined
//    * ASCII still goes through the original 5x7 font, so English and the
//      existing HUD look exactly as before
//
//  Two things this file has to get right:
//
//  1. WIDTH MUST MATCH DRAWING.  Everything on the title and death screens
//     is centred, so textW() and drawTextUTF8() decode and advance by the
//     same rule.  A mismatch shows up as text that drifts off-centre.
//
//  2. THE BITMAP GLYPHS ARE GREY, THE 5x7 FONT IS NOT.  Mixing them means
//     drawText() can't just OR bits into the framebuffer.  The bitmap path
//     blends, which is why CJK looks smooth while ASCII stays pixel-hard.
//
//  Parts are concatenated alphabetically by build.py, so "part02b" lands
//  right after "part02" and before "part03" - after the 5x7 font it builds
//  on, and before anything that draws text.
// ============================================================================
#ifndef SNAKE_PART02B_H
#define SNAKE_PART02B_H

// ---------------------------------------------------------------- UTF-8
// Decodes one code point and advances *p.  Malformed bytes are consumed one
// at a time and reported as U+FFFD so a corrupt string degrades into a few
// missing glyphs instead of an infinite loop.
static u32 utf8Next(const char** p){
    const unsigned char* s = (const unsigned char*)*p;
    u32 cp = 0xFFFD;
    int extra = 0;
    if (s[0] < 0x80){ cp = s[0]; *p += 1; return cp; }
    else if ((s[0] & 0xE0) == 0xC0){ cp = s[0] & 0x1Fu; extra = 1; }
    else if ((s[0] & 0xF0) == 0xE0){ cp = s[0] & 0x0Fu; extra = 2; }
    else if ((s[0] & 0xF8) == 0xF0){ cp = s[0] & 0x07u; extra = 3; }
    else { *p += 1; return 0xFFFD; }   // stray continuation or invalid lead
    for (int i = 1; i <= extra; i++){
        if ((s[i] & 0xC0) != 0x80){ *p += 1; return 0xFFFD; }
        cp = (cp << 6) | (u32)(s[i] & 0x3F);
    }
    *p += 1 + extra;
    return cp;
}

// ---------------------------------------------------------------- glyph lookup
// GLYPHS is sorted by code point, so a binary search finds it in ~8 steps.
static const BitGlyph* findGlyph(u32 cp){
    int lo = 0, hi = GLYPH_COUNT - 1;
    while (lo <= hi){
        int mid = (lo + hi) >> 1;
        if (GLYPHS[mid].cp == cp) return &GLYPHS[mid];
        if (GLYPHS[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

// Horizontal advance for one code point, in 1x pixels.
static int cpAdvance(u32 cp){
    if (cp < 128){
        // ASCII keeps the original 5x7 metrics: 6 px per cell (5 + 1 gap).
        return 6;
    }
    const BitGlyph* g = findGlyph(cp);
    if (!g) return 6;          // unknown glyph still occupies a cell
    return g->w + 1;           // +1 px letter spacing
}

// ---------------------------------------------------------------- measuring
static int textWUTF8(const char* s, int sc = 1){
    int w = 0;
    const char* p = s;
    while (*p){
        u32 cp = utf8Next(&p);
        w += cpAdvance(cp) * sc;
    }
    // The last cell includes a trailing gap that the 5x7 textW() also drops.
    if (w > 0) w -= sc;
    return w;
}

// ---------------------------------------------------------------- drawing
// Blends one bitmap glyph.  'sc' is an integer zoom, matching the 5x7 font,
// except that grey levels are scaled by the zoom too.
static void drawBitGlyph(const BitGlyph* g, int x, int y, u32 col, int sc, float alpha){
    if (alpha <= 0.0f) return;
    for (int r = 0; r < g->h; r++){
        const char* row = g->rows[r];
        for (int c = 0; c < g->w; c++){
            char ch = row[c];
            int lv;
            if (ch >= '0' && ch <= '9') lv = ch - '0';
            else if (ch >= 'a' && ch <= 'f') lv = ch - 'a' + 10;
            else continue;                       // '0'..'f' only; skip padding
            if (lv <= 0) continue;
            float a = alpha * (lv / 15.0f);
            if (sc == 1){
                g_fb.blend(x + c, y + r, col, a);
            } else {
                g_fb.rectBlend(x + c * sc, y + r * sc,
                               x + (c + 1) * sc, y + (r + 1) * sc, col, a);
            }
        }
    }
}

// Draws a UTF-8 string.  Baseline of ASCII and bitmap glyphs is aligned by
// pushing the shorter glyph down, so a mixed line sits on one baseline.
//   y = top of the tallest possible line (GLYPH_MAX_H tall at this scale)
static void drawTextUTF8(int x, int y, const char* s, u32 col, int sc = 1, float alpha = 1.0f){
    int cx = x;
    const char* p = s;
    const int baseH = GLYPH_MAX_H * sc;
    while (*p){
        u32 cp = utf8Next(&p);
        if (cp == ' '){ cx += 6 * sc; continue; }
        if (cp < 128){
            int idx = (int)cp - 32;
            if (idx >= 0 && idx < 96){
                // 5x7 glyphs sit on the baseline: 7 rows tall at 1x
                int oy = y + (baseH - 7 * sc);
                for (int r = 0; r < 7; r++){
                    u8 bits = g_font[idx].rows[r];
                    if (!bits) continue;
                    for (int c = 0; c < 5; c++){
                        if (bits & (1 << (4 - c))){
                            if (sc == 1) g_fb.blend(cx + c, oy + r, col, alpha);
                            else g_fb.rectBlend(cx + c * sc, oy + r * sc,
                                                cx + (c + 1) * sc, oy + (r + 1) * sc, col, alpha);
                        }
                    }
                }
            }
            cx += 6 * sc;
        } else {
            const BitGlyph* g = findGlyph(cp);
            if (g){
                int oy = y + (baseH - g->h * sc);
                drawBitGlyph(g, cx, oy, col, sc, alpha);
                cx += (g->w + 1) * sc;
            } else {
                cx += 6 * sc;
            }
        }
    }
}

// Centred UTF-8 text with the same drop shadow the 5x7 helpers use.
static void drawTextUTF8C(int cx, int y, const char* s, u32 col, int sc = 1, bool shadow = true){
    int w = textWUTF8(s, sc);
    // Shadow offset grows with the scale: a 1px offset under a 40px-tall
    // scale-2 glyph just muddies the strokes instead of reading as depth.
    int off = sc > 1 ? sc + (sc / 2) : 1;
    if (shadow) drawTextUTF8(cx - w / 2 + off, y + off, s, 0xFF000000u, sc);
    drawTextUTF8(cx - w / 2, y, s, col, sc);
}

// Left-aligned with shadow, for HUD elements.
static void drawTextUTF8S(int x, int y, const char* s, u32 col, int sc = 1){
    int off = sc > 1 ? sc + (sc / 2) : 1;
    drawTextUTF8(x + off, y + off, s, 0xFF000000u, sc);
    drawTextUTF8(x, y, s, col, sc);
}

// Shadowed text with a caller-supplied opacity, for the cinematic badge which
// fades the whole lockup in.  Kept separate from drawTextUTF8S so the twenty
// existing call sites do not have to pass an alpha they do not care about.
static void drawTextUTF8SA(int x, int y, const char* s, u32 col, int sc, float a){
    int off = sc > 1 ? sc + (sc / 2) : 1;
    drawTextUTF8(x + off, y + off, s, 0xFF000000u, sc, a * 0.85f);
    drawTextUTF8(x, y, s, col, sc, a);
}

#endif // SNAKE_PART02B_H
