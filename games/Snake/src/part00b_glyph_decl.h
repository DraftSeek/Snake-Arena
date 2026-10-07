
// =====================================================================
//  part00b_glyph_decl.h - glyph table types, declared up front
// =====================================================================
//  build.py concatenates src/part*.h in ALPHABETICAL order.  That puts
//  part02b_i18n.h (the text drawing layer) BEFORE part06c_glyphs.h (the
//  generated glyph data it draws with), so the drawing code would not see
//  BitGlyph / GLYPHS / GLYPH_COUNT.
//
//  Same solution as part00_audio_decl.h: sort a small header to the very
//  front and declare what the later parts define.  The array itself is
//  only ever referenced through these declarations.
//
//  Note this must come after part01_core.h for the u8/u32 typedefs, which
//  is fine because "part00b" sorts after "part00" but the typedefs are
//  pulled in by part01 which part02b will have included by then... except
//  it will not, because this header sorts FIRST.  So spell the integer
//  types out rather than relying on the typedefs.
// =====================================================================
#ifndef SNAKE_GLYPH_DECL_H
#define SNAKE_GLYPH_DECL_H

#include <stdint.h>

// One baked glyph: code point, pixel width/height, and 'h' rows of
// grey levels encoded as one hex digit per pixel ('0' faint, 'f' solid).
struct BitGlyph {
    uint32_t cp;
    unsigned char w;
    unsigned char h;
    const char* rows[20];   // GLYPH_MAX_H; matches i18n/bake_glyphs.py
};

// The table itself now lives in part01b_glyphs.h, which sorts BEFORE
// part02b_i18n.h, so no forward declaration of the array is needed.

#endif // SNAKE_GLYPH_DECL_H
