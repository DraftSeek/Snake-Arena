
// ============================================================================
//  part04c_i18n_state.h - current language, lookup and formatting
// ============================================================================
//  Runtime half of the localisation: which language is active, how to fetch a
//  string, and how to build the "LENGTH 42" / "RANK 3 OF 14" style HUD lines.
//
//  Sorting matters.  build.py concatenates src/part*.h alphabetically:
//
//      part00_audio_decl   part00b_glyph_decl   part01_core
//      part02_font         part02b_i18n         part03_world
//      part04_sim          part04b_lang         part04c_i18n_state   <-- this
//      part05_update       part06_render        part06b_audio
//      part06c_glyphs      part07_main
//
//  So part04b_lang.h (the LANGS table) and part02b_i18n.h (the drawing layer)
//  are both already in scope.  part06_render.h sorts later and calls into here.
// ============================================================================
#ifndef SNAKE_I18N_STATE_H
#define SNAKE_I18N_STATE_H

static int g_lang = 0;   // index into LANGS; 0 = English

// Set by "--lang xx"; makes langLoad() leave the language alone so a command
// line override beats the saved ini value.
static bool g_langForced = false;

// Top edge of the language picker on the title screen.  Lives here rather
// than in the renderer because part07_main.h needs it to hit-test clicks.
static const int LANG_Y = 330;

// Rect of the SETTINGS button on the title screen, written by drawTitle().
static int g_setBtnRect[4] = {0,0,0,0};

// When the title screen was last entered, used to flash the settings button the
// first few seconds so a new player notices the menu exists.
static float g_menuTabT = 0.0f;

// Skin-tile geometry, written by drawTitle() and read by the click handler.
// The chooser wraps into rows and scrolls, so the input layer cannot recompute
// the tile positions without duplicating the scroll rule - it reads them here
// instead, exactly as the settings rows do.
//
// These are initialised to the real layout rather than to zero: a click that
// arrives before the first drawTitle() would otherwise hit-test against a zero
// rectangle and be swallowed.  drawTitle() overwrites them every frame.
static int g_skinX0      = (1280 - (10 * 116 + 9 * 8)) / 2;   // 82
static int g_skinCW      = 116;
static int g_skinGap     = 8;
static int g_skinBaseY   = 400;
static int g_skinRowH    = 62;
static int g_skinPerRow  = 10;
static int g_skinScroll  = 0;
static int g_skinVisible = 3;
static int g_skinRows    = 4;

// Stored beside the executable so a portable copy keeps its language.  If the
// directory is read-only (Program Files, a CD) the write silently fails and
// the game still runs - it just forgets the choice between sessions.
static const char* LANG_FILE = "snake_arena.ini";

// ------------------------------------------------------------------ lookup
static const char* tr(int key){
    if (key < 0 || key >= STR_COUNT) return "";
    int i = (g_lang >= 0 && g_lang < LANG_COUNT) ? g_lang : 0;
    const char* s = LANGS[i].s[key];
    if (s && s[0]) return s;
    // An empty translation falls back to English rather than to nothing.
    return LANGS[0].s[key];
}

// ------------------------------------------------------------------ format
// Hand-rolled %d substitution.  snprintf cannot take the translation format
// string directly because languages legitimately reorder arguments, and two
// %d placeholders would both need to be filled from an unknown position.
//
// Only %d and %s are supported - exactly what the translation table uses.
// Anything else is copied through verbatim, so a typo shows up as visible
// text instead of corrupting the buffer.
static int fmtInto(char* out, int cap, const char* f, int a, int b, const char* s1){
    int o = 0, used = 0;
    for (const char* p = f; *p && o < cap - 1; p++){
        if (p[0] == '%' && (p[1] == 'd' || p[1] == 's')){
            if (p[1] == 'd'){
                int v = (used == 0) ? a : (used == 1 ? b : 0);
                o += snprintf(out + o, cap - o, "%d", v);
                used++;
            } else {
                o += snprintf(out + o, cap - o, "%s", s1 ? s1 : "");
            }
            p++;
        } else {
            out[o++] = *p;
        }
    }
    if (o > cap - 1) o = cap - 1;
    out[o] = 0;
    return o;
}

static const char* fmtI(const char* f, int a){
    static char buf[256];
    fmtInto(buf, sizeof(buf), f, a, 0, 0);
    return buf;
}

static const char* fmtII(const char* f, int a, int b){
    static char buf[256];
    fmtInto(buf, sizeof(buf), f, a, b, 0);
    return buf;
}

// "LENGTH 42" / "RANK 3 / 14" - translation supplies the format string.
static const char* trI(int key, int a)          { return fmtI (tr(key), a);    }
static const char* trII(int key, int a, int b)  { return fmtII(tr(key), a, b); }

// Single %s substitution, e.g. STR_CRASHED = "%s  CRASHED".
static const char* fmtStr(const char* f, const char* s1){
    static char buf[256];
    fmtInto(buf, sizeof(buf), f, 0, 0, s1);
    return buf;
}

// ------------------------------------------------------------------ combos
// Three HUD lines are "label + number" pairs joined by separators rather than
// a single format string, so they are assembled from separate keys.  The
// separators live in the table too, because some languages need different
// spacing than the English original.
//
//   kill feed:  "VIPER  KILLED  COBRA" / "VIPER  CRASHED"
//
// killer == 0 (or empty) means the victim crashed into a wall or their own
// body, which uses the single-slot STR_CRASHED form instead.  The English
// original puts the killer first, and every translation keeps that slot order.
static const char* comboKillFeed(const char* killer, const char* victim){
    static char buf[256];
    if (killer && killer[0]){
        const char* f = tr(STR_KILLED);
        int o = 0, used = 0;
        for (const char* p = f; *p && o < (int)sizeof(buf) - 1; p++){
            if (p[0] == '%' && p[1] == 's'){
                const char* v = (used == 0) ? killer : victim;
                o += snprintf(buf + o, sizeof(buf) - o, "%s", v ? v : "");
                used++;
                p++;
            } else {
                buf[o++] = *p;
            }
        }
        buf[o] = 0;
        return buf;
    }
    // STR_CRASHED is "%s  CRASHED" - substitute the victim into the one slot.
    return fmtStr(tr(STR_CRASHED), victim);
}

// ------------------------------------------------------------------ storage
static void langPath(char* path, int cap){
    GetModuleFileNameA(0, path, cap);
    char* slash = strrchr(path, '\\');
    if (!slash){ path[0] = 0; return; }
    slash[1] = 0;
    strncat(path, LANG_FILE, cap - strlen(path) - 1);
}

// Read/write one integer setting.  The path is resolved per call rather than
// cached, because the settings screen is the only caller and it is opened
// rarely - correctness beats a micro-optimisation here.
static int  cfgGetI(const char* key, int def){
    char path[MAX_PATH]; langPath(path, MAX_PATH);
    if (!path[0]) return def;
    return (int)GetPrivateProfileIntA("snake_arena", key, def, path);
}
static void cfgSetI(const char* key, int v){
    char path[MAX_PATH]; langPath(path, MAX_PATH);
    if (!path[0]) return;
    char buf[32]; sprintf(buf, "%d", v);
    WritePrivateProfileStringA("snake_arena", key, buf, path);
}
// Settings that are really floats are stored as integers scaled by 100 so the
// ini stays human-readable and GetPrivateProfileInt can read it back.
static float cfgGetF(const char* key, float def){
    return (float)cfgGetI(key, (int)(def * 100.0f + 0.5f)) / 100.0f;
}
static void cfgSetF(const char* key, float v){
    cfgSetI(key, (int)(v * 100.0f + 0.5f));
}

static void langSave(){
    // Only the short language code is stored, not an index, so reordering the
    // language list can never silently select the wrong language.
    char path[MAX_PATH];
    langPath(path, MAX_PATH);
    if (!path[0]) return;
    WritePrivateProfileStringA("snake_arena", "lang",
                               LANGS[clampi(g_lang, 0, LANG_COUNT - 1)].code, path);
}

// Colour-vision presets.  These remap the two hues that carry the most
// meaning - the danger red of the wall and the kill/death washes - so that a
// player who cannot separate red from green still gets a real distinction.
//
// Deliberately NOT a whole-screen simulation filter.  The Game Accessibility
// Guidelines call those "a blunt instrument" that players dislike, because they
// wreck the art for everyone to fix one problem.  Remapping named palette
// entries keeps the rest of the game looking as designed.
enum CbMode { CB_OFF = 0, CB_DEUTER, CB_PROTAN, CB_TRITAN, CB_COUNT };

static const int CB_STR[CB_COUNT] = {
    STR_CB_OFF, STR_CB_DEUTER, STR_CB_PROTAN, STR_CB_TRITAN
};

// "75%" formatted into an existing buffer, for the magnitude rows.  Written by
// hand rather than via snprintf because the caller already holds the buffer and
// the value is always a small non-negative percentage.
static const char* fmtPct(float f, char* out){
    int p = (int)(f * 100.0f + 0.5f);
    int n = 0;
    if (p >= 100){ out[n++] = '1'; p -= 100; }
    if (p >= 10 || n > 0){ out[n++] = (char)('0' + (p / 10) % 10); }
    out[n++] = (char)('0' + p % 10);
    out[n++] = '%';
    out[n] = 0;
    return out;
}

// A 0..1 magnitude as display text: the ends read as ON/OFF so the row is
// scannable, intermediate values as a percentage so a partial dial-down is
// expressible.  Redirects into a static buffer, so it is only valid until the
// next call - fine here, because the caller copies straight into the row text.
static const char* magText(float f){
    static char buf[8];
    if (f <= 0.001f) return tr(STR_OFF);
    if (f >= 0.999f) return tr(STR_ON);
    return fmtPct(f, buf);
}

// Persist every tunable the settings screen owns.  Called on each change so a
// hard kill from the menu still remembers the choice.
static void settingsSave(){
    langSave();
    cfgSetI("mouseMode", g_mouseMode);
    cfgSetF("sensMouse", g_sensMouse);
    cfgSetF("sensTurn",  g_sensTurn);
    cfgSetF("volMusic",  g_volMusic);
    cfgSetF("volSfx",    g_volSfx);
    cfgSetI("quality",   g_quality);
    cfgSetI("fullscreen", g_fullscreen ? 1 : 0);
    cfgSetI("showFps",   g_showFps ? 1 : 0);
    // Comfort options.  Written with the same helper as everything else, so an
    // ini from an older build simply reads back the defaults for the keys it
    // does not contain - no version field needed.
    cfgSetF("shakeAmt",  g_shakeAmt);
    cfgSetF("camLead",   g_camLead);
    cfgSetF("flashAmt",  g_flashAmt);
    cfgSetI("cbMode",    g_cbMode);
    cfgSetI("cbShape",   g_cbShape ? 1 : 0);
    // The chosen snake skin, so a returning player keeps their identity.
    cfgSetI("skin",      g_menuSkin);
}

static void settingsLoad(){
    g_mouseMode = clampi(cfgGetI("mouseMode", g_mouseMode), 0, 1);
    g_sensMouse = clampf(cfgGetF("sensMouse", g_sensMouse), 0.25f, 3.0f);
    g_sensTurn  = clampf(cfgGetF("sensTurn",  g_sensTurn),  0.40f, 2.50f);
    g_volMusic  = clampf(cfgGetF("volMusic",  g_volMusic),  0.0f,  1.0f);
    g_volSfx    = clampf(cfgGetF("volSfx",    g_volSfx),    0.0f,  1.0f);
    g_quality   = clampi(cfgGetI("quality",   g_quality),   0, 1);
    g_fullscreen= clampi(cfgGetI("fullscreen",g_fullscreen),0, 1);
    g_showFps   = cfgGetI("showFps", g_showFps ? 1 : 0) != 0;
    g_shakeAmt  = clampf(cfgGetF("shakeAmt", g_shakeAmt), 0.0f, 1.0f);
    g_camLead   = clampf(cfgGetF("camLead",  g_camLead),  0.0f, 1.0f);
    g_flashAmt  = clampf(cfgGetF("flashAmt", g_flashAmt), 0.0f, 1.0f);
    g_cbMode    = clampi(cfgGetI("cbMode",   g_cbMode),   0, CB_COUNT - 1);
    g_cbShape   = cfgGetI("cbShape", g_cbShape ? 1 : 0) != 0;
    g_menuSkin  = clampi(cfgGetI("skin", g_menuSkin), 0, SKIN_COUNT - 1);
    // Quality is a render-scale choice, so it must reach the frame buffer
    // before the first frame is drawn.  Callers that allocate the framebuffer
    // must do it AFTER this returns.
    setRenderScale(g_quality ? 2 : 1);
}

static void langLoad(){
    if (g_langForced) return;   // "--lang xx" wins over the saved setting

    char path[MAX_PATH];
    langPath(path, MAX_PATH);

    char code[32] = {0};
    if (path[0]) GetPrivateProfileStringA("snake_arena", "lang", "", code, sizeof(code), path);
    if (code[0]){
        for (int i = 0; i < LANG_COUNT; i++){
            if (strcmp(code, LANGS[i].code) == 0){ g_lang = i; return; }
        }
    }

    // No stored choice yet: guess from the Windows UI language so a Chinese
    // player sees Chinese on first run instead of English.
    LANGID lid = GetUserDefaultUILanguage();
    switch (PRIMARYLANGID(lid)){
        case LANG_CHINESE: {
            // 0x0404 / 0x0C04 / 0x1404 are Traditional; the rest of the
            // Chinese family is treated as Simplified.
            int sub = SUBLANGID(lid);
            g_lang = (sub == SUBLANG_CHINESE_TRADITIONAL ||
                      sub == SUBLANG_CHINESE_HONGKONG    ||
                      sub == SUBLANG_CHINESE_MACAU) ? 2 : 1;
            break;
        }
        case LANG_JAPANESE:   g_lang = 3; break;
        case LANG_KOREAN:     g_lang = 4; break;
        case LANG_RUSSIAN:    g_lang = 5; break;
        case LANG_SPANISH:    g_lang = 6; break;
        case LANG_PORTUGUESE: g_lang = 7; break;
        case LANG_FRENCH:     g_lang = 8; break;
        case LANG_GERMAN:     g_lang = 9; break;
        default:              g_lang = 0; break;
    }
}

// Wrap-around language selection.  Persists immediately, so quitting straight
// from the menu still remembers the choice.
static void selectLang(int idx){
    int n = LANG_COUNT;
    g_lang = ((idx % n) + n) % n;
    langSave();
}

// ------------------------------------------------------------- settings menu
// The settings screen is a flat list of rows.  LEFT/RIGHT on the selected row
// adjusts it, UP/DOWN moves the selection, ESC leaves.  Keeping it as one list
// means the renderer and the input handler share a single definition of the
// layout instead of duplicating a dozen hit-test rectangles.
//
// The rows are grouped into five titled sections.  The grouping is not only
// cosmetic: a flat list of fourteen entries puts fourteen "distinct objects" in
// front of the player at once, and the eye has no anchor to scan along.  With
// sections the same settings render as five labelled blocks of one to five, so
// the count of competing items inside any one fixation stays low.
//


enum SetRow {
    SR_LANG = 0, SR_MOUSE, SR_SENS, SR_TURN, SR_MUSIC, SR_SFX,
    SR_QUALITY, SR_FULLSCREEN, SR_FPS,
    SR_SHAKE, SR_CAMLEAD, SR_FLASH, SR_CB, SR_CBSHAPE,
    SR_BACK,
    SR_COUNT
};

// Section membership, in display order.  SR_BACK deliberately has no section:
// it is a command, not a setting, so it sits below the last block as a lone
// row after a divider.
enum SetSec { SEC_LANG = 0, SEC_CTRL, SEC_AUDIO, SEC_VIDEO, SEC_ACCESS, SEC_COUNT };

struct SetSection {
    int first;   // index of the section's first row
    int count;   // how many rows it owns
    int label;   // STR_* key for the heading
};

static const SetSection SET_SECTIONS[SEC_COUNT] = {
    { SR_LANG,    1, STR_SEC_LANGUAGE },
    { SR_MOUSE,   3, STR_SEC_CONTROL  },   // MOUSE, SENS, TURN
    { SR_MUSIC,   2, STR_SEC_AUDIO    },   // MUSIC, SFX
    { SR_QUALITY, 3, STR_SEC_VIDEO    },   // QUALITY, FULLSCREEN, FPS
    { SR_SHAKE,   5, STR_SEC_ACCESS   },   // SHAKE, CAMLEAD, FLASH, CB, CBSHAPE
};

// Which section a row belongs to, derived from the table above so the two can
// never disagree.  SR_BACK returns SEC_COUNT, meaning "not in any section".
static int setRowSection(int row){
    for (int s = 0; s < SEC_COUNT; s++)
        if (row >= SET_SECTIONS[s].first &&
            row <  SET_SECTIONS[s].first + SET_SECTIONS[s].count)
            return s;
    return SEC_COUNT;
}

// Jump the highlight to the first row of the next (dir > 0) or previous
// (dir < 0) section, treating the lone BACK row as the block after VIDEO.
static void settingsMoveSection(int dir);

static int  g_setRow  = 0;      // highlighted row
static bool g_quitSettings = false;   // set by the BACK row; consumed by the loop
static bool g_settingsFromPause = false;  // opened from the pause menu
static int  g_sliderRow = -1;         // row being dragged with the mouse, -1 = none

// Pause menu entries.  Esc in gameplay opens this instead of quitting, so a
// stray keypress can't discard a run; leaving the game needs a second
// confirmation on top.
enum PauseRow {
    PR_RESUME = 0, PR_RESTART, PR_SETTINGS, PR_MENU, PR_QUIT,
    PR_COUNT
};

// applyFullscreen lives in part07_main.h, which sorts AFTER this file, so it
// has to be forward-declared here.
static void applyFullscreen(bool on);

// Nudge the selected setting.  dir is -1 or +1.  Called from both the keyboard
// and the mouse wheel so the two can never disagree about the limits.
static void settingsAdjust(int dir){
    switch (g_setRow){
    case SR_LANG:       selectLang(g_lang + dir); break;
    // Two-state rows WRAP rather than clamp.  Clamping made them one-way
    // latches: once a click pushed MOUSE or GRAPHICS to 1, every later click
    // landed back on 1, so the row could never be set back from the mouse.
    // Wrapping is what a list-of-switches is expected to do, and it matches
    // the keyboard, which uses +/- on the same rows.
    case SR_MOUSE:      g_mouseMode = (g_mouseMode + dir + 2) % 2; break;
    case SR_SENS:       g_sensMouse = clampf(g_sensMouse + dir * 0.05f, 0.25f, 3.0f); break;
    case SR_TURN:       g_sensTurn  = clampf(g_sensTurn  + dir * 0.05f, 0.40f, 2.50f); break;
    case SR_MUSIC:      g_volMusic  = clampf(g_volMusic  + dir * 0.05f, 0.0f, 1.0f); break;
    case SR_SFX:        g_volSfx    = clampf(g_volSfx    + dir * 0.05f, 0.0f, 1.0f); break;
    case SR_QUALITY:    g_quality   = (g_quality + dir + 2) % 2;
                        // Applies immediately rather than at the next launch,
                        // so the difference is visible while the row is still
                        // highlighted.  setRenderScale only moves RW/RH - the
                        // framebuffer has to be reallocated to match or every
                        // subsequent write runs off the end of the old one.
                        setRenderScale(g_quality ? 2 : 1);
                        g_fb.alloc();
                        break;
    case SR_FULLSCREEN: applyFullscreen(!g_fullscreen); break;
    case SR_FPS:        g_showFps   = !g_showFps; break;
    // The four comfort rows are continuous 0..1 magnitudes rather than on/off
    // switches, so a player who finds the default too strong can dial it down
    // instead of only being able to kill it outright.
    case SR_SHAKE:      g_shakeAmt  = clampf(g_shakeAmt  + dir * 0.25f, 0.0f, 1.0f); break;
    case SR_CAMLEAD:    g_camLead   = clampf(g_camLead   + dir * 0.25f, 0.0f, 1.0f); break;
    case SR_FLASH:      g_flashAmt  = clampf(g_flashAmt  + dir * 0.25f, 0.0f, 1.0f); break;
    case SR_CB:         g_cbMode    = (g_cbMode + dir + CB_COUNT) % CB_COUNT; break;
    case SR_CBSHAPE:    g_cbShape   = !g_cbShape; break;
    case SR_BACK:       if (dir > 0) g_quitSettings = true; break;
    }
    settingsSave();
}

// Jump a continuous setting straight to a 0..1 fraction.  Used by mouse clicks
// on a slider track and by dragging the knob, so the same clamping that guards
// the keyboard path also guards the pointer.
static void settingsSetFrac(int row, float f){
    f = clampf(f, 0.0f, 1.0f);
    switch (row){
    case SR_SENS:  g_sensMouse = 0.25f + f * (3.00f - 0.25f); break;
    case SR_TURN:  g_sensTurn  = 0.40f + f * (2.50f - 0.40f); break;
    case SR_MUSIC: g_volMusic  = f; break;
    case SR_SFX:   g_volSfx    = f; break;
    case SR_SHAKE: g_shakeAmt  = f; break;
    case SR_CAMLEAD: g_camLead = f; break;
    case SR_FLASH: g_flashAmt  = f; break;
    default: return;                       // not a continuous row
    }
    settingsSave();
}

// A value as a 0..1 fraction, for the little bar drawn beside each slider row.
static float settingsFrac(int row){
    switch (row){
    case SR_SENS:  return (g_sensMouse - 0.25f) / (3.0f - 0.25f);
    case SR_TURN:  return (g_sensTurn  - 0.40f) / (2.50f - 0.40f);
    case SR_MUSIC: return g_volMusic;
    case SR_SFX:   return g_volSfx;
    case SR_SHAKE: return g_shakeAmt;
    case SR_CAMLEAD: return g_camLead;
    case SR_FLASH: return g_flashAmt;
    }
    return -1.0f;
}

// Step the highlight one row, wrapping at the ends.  SR_* values are
// contiguous in exactly the order the sections display (LANG, CTRL x3,
// AUDIO x2, VIDEO x3, BACK), so a modular step already walks the visible
// ordering; routing the keyboard through one function keeps that true if the
// enum is ever reordered.
static void settingsMove(int dir){
    g_setRow = ((g_setRow + dir) % SR_COUNT + SR_COUNT) % SR_COUNT;
}

// Body of the page-key jump; the declaration sits above with the layout tables
// so the keyboard handler can call it without knowing the section geometry.
static void settingsMoveSection(int dir){
    int order[SEC_COUNT + 1];
    int n = 0;
    for (int s = 0; s < SEC_COUNT; s++) order[n++] = SET_SECTIONS[s].first;
    order[n++] = SR_BACK;

    int pos = -1;
    for (int i = 0; i < n; i++)
        if (order[i] == g_setRow){ pos = i; break; }
    if (pos < 0) pos = 0;

    pos = ((pos + dir) % n + n) % n;
    g_setRow = order[pos];
}

// Text for the selected row's current value, written into a caller buffer.
static void settingsValue(int row, char* out, int cap){
    switch (row){
    // The language row shows the language's own endonym ("日本語" must read as
    // Japanese even while the UI is in German), so it bypasses tr() and reads
    // the endonym straight from that language's own entry.
    case SR_LANG:       snprintf(out, cap, "%s",
                                 LANGS[clampi(g_lang,0,LANG_COUNT-1)].native); break;
    case SR_MOUSE:      snprintf(out, cap, "%s", g_mouseMode ? tr(STR_REL_MODE) : tr(STR_ABS_MODE)); break;
    case SR_SENS:       snprintf(out, cap, "%d%%", (int)(g_sensMouse * 100.0f + 0.5f)); break;
    case SR_TURN:       snprintf(out, cap, "%d%%", (int)(g_sensTurn  * 100.0f + 0.5f)); break;
    case SR_MUSIC:      snprintf(out, cap, "%d%%", (int)(g_volMusic  * 100.0f + 0.5f)); break;
    case SR_SFX:        snprintf(out, cap, "%d%%", (int)(g_volSfx    * 100.0f + 0.5f)); break;
    case SR_QUALITY:    snprintf(out, cap, "%s", g_quality ? tr(STR_QUALITY_HIGH) : tr(STR_QUALITY_LOW)); break;
    case SR_FULLSCREEN: snprintf(out, cap, "%s", g_fullscreen ? tr(STR_ON) : tr(STR_OFF)); break;
    case SR_FPS:        snprintf(out, cap, "%s", g_showFps ? tr(STR_ON) : tr(STR_OFF)); break;
    case SR_SHAKE:      snprintf(out, cap, "%s", magText(g_shakeAmt)); break;
    case SR_CAMLEAD:    snprintf(out, cap, "%s", magText(g_camLead)); break;
    case SR_FLASH:      snprintf(out, cap, "%s", magText(g_flashAmt)); break;
    case SR_CB:         snprintf(out, cap, "%s", tr(CB_STR[clampi(g_cbMode, 0, CB_COUNT-1)])); break;
    case SR_CBSHAPE:    snprintf(out, cap, "%s", g_cbShape ? tr(STR_ON) : tr(STR_OFF)); break;
    default:            out[0] = 0; break;
    }
}

static const char* settingsLabel(int row){
    switch (row){
    case SR_LANG:       return tr(STR_LANG_LABEL);
    case SR_MOUSE:      return tr(STR_SET_MOUSE);
    case SR_SENS:       return tr(STR_SET_SENS);
    case SR_TURN:       return tr(STR_SET_TURN);
    case SR_MUSIC:      return tr(STR_SET_MUSIC);
    case SR_SFX:        return tr(STR_SET_SFX);
    case SR_QUALITY:    return tr(STR_SET_QUALITY);
    case SR_FULLSCREEN: return tr(STR_SET_FULLSCREEN);
    case SR_FPS:        return tr(STR_SET_FPS);
    case SR_SHAKE:      return tr(STR_SET_SHAKE);
    case SR_CAMLEAD:    return tr(STR_SET_CAMLEAD);
    case SR_FLASH:      return tr(STR_SET_FLASH);
    case SR_CB:         return tr(STR_SET_CB);
    case SR_CBSHAPE:    return tr(STR_SET_CBSHAPE);
    default:            return tr(STR_SET_BACK);
    }
}

// ------------------------------------------------------------------ pause
// Entering the pause menu never mutates the match: the loop simply stops
// stepping the simulation while g_state == 4, so RESUME picks up exactly where
// the player left off.
static void pauseOpen(){
    g_state      = 4;
    g_pauseRow   = PR_RESUME;
    g_pauseT     = 0.0f;
    g_confirmQuit = false;
}

static const int PAUSE_STR[PR_COUNT] = {
    STR_PAUSE_RESUME, STR_PAUSE_RESTART, STR_PAUSE_SETTINGS,
    STR_PAUSE_MENU,   STR_PAUSE_QUIT
};

static const char* pauseLabel(int row){
    if (row < 0 || row >= PR_COUNT) return "";
    return tr(PAUSE_STR[row]);
}

// Move the highlight.  With the confirmation showing, the highlight parks on
// YES or NO instead, so the player can back out of quitting.
static void pauseMove(int dir){
    if (g_confirmQuit){
        g_pauseRow = (dir < 0) ? 0 : 1;   // 0 = YES, 1 = NO
        return;
    }
    int n = PR_COUNT;
    g_pauseRow = ((g_pauseRow + dir) % n + n) % n;
}

static void pauseResume(){
    g_state        = 1;
    g_confirmQuit  = false;
}

// startMatch and sndStart live in part04_sim.h / part06b_audio.h, both of which
// sort after this file, so they need forward declarations.
static void startMatch(int skin);
static void sndStart();

// The running flag lives in part07_main.h, which is even later, so the quit
// confirmation needs a way to end the session without a redefinition error.
// A function pointer set by part07_main.h keeps the two files decoupled.
static void requestQuit();

// Run the highlighted entry.  Kept next to pauseMove so the menu's behaviour is
// defined in one place rather than split across the message handler.
static void pauseActivate(){
    // While the quit question is up the menu list is hidden and the only two
    // live targets are YES and NO, which are NOT the same thing as rows 0 and 1
    // of the list.  Answering the dialog has to come first: without this branch
    // a click on the confirmation fell straight through to the list and ran
    // Resume/Restart instead, so the dialog could never be dismissed at all.
    if (g_confirmQuit){
        if (g_pauseRow == 0){ requestQuit(); }       // YES - leave for the desktop
        else { g_confirmQuit = false; g_pauseRow = 0; }   // NO - back to the list
        sndClick();
        return;
    }
    switch (g_pauseRow){
    case PR_RESUME:
        pauseResume();
        sndStart();
        break;
    case PR_RESTART:
        g_state = 1; g_stateT = 0;
        startMatch(g_menuSkin);
        sndStart();
        break;
    case PR_SETTINGS:
        g_settingsFromPause = true;
        g_state = 3; g_setRow = 0;
        sndClick();
        break;
    case PR_MENU:
        g_state = 0; g_menuTabT = g_menuT;
        sndClick();
        break;
    case PR_QUIT:
        g_confirmQuit = true;
        g_pauseRow    = 1;   // safe default: NO
        sndClick();
        break;
    }
}

#endif // SNAKE_I18N_STATE_H
