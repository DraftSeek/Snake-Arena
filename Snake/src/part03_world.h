
// ============================================================================
//  part03: game tuning constants, skins, world definition
//  Values chosen to reproduce the 贪吃蛇大作战 / slither.io feel:
//  a head that ALWAYS moves forward, steering that only rotates it, a body
//  that follows the travelled path, and mass that both lengthens and thickens.
// ============================================================================
#ifndef SNAKE_PART03_WORLD_H
#define SNAKE_PART03_WORLD_H

static const float DT       = 1.0f / 60.0f;

// ---------------------------------------------------------------- feel tuning
static const float WORLD_R      = 2600.0f;   // play field RADIUS (circular arena)
static const float HEAD_SPEED   = 185.0f;    // px/s cruise  (slithercc: 185)
static const float BOOST_SPEED  = 320.0f;    // px/s while holding boost
static const float TURN_RATE    = 4.20f;     // rad/s max steer (slithercc: 4.125)
static const float TURN_EASE    = 9.0f;      // how fast turn input ramps in
static const float BASE_RADIUS  = 5.6f;      // head radius at mass 0
static const float RADIUS_GROW  = 0.94f;     // radius gained per mass unit (sqrt-ish)
static const float MAX_RADIUS   = 26.0f;
static const float SEG_SPACING  = 0.62f;     // path spacing between body segments (x radius)
                                             // must stay below ~0.8 so circles overlap into a tube
static const float MIN_SEGS     = 9;
static const float MAX_SEGS     = 300;
static const float MASS_START   = 10.0f;
static const float MASS_MIN     = 8.0f;      // shrink floor - you cannot vanish
static const float MASS_ORB     = 1.0f;      // mass gained from one food orb
static const float MASS_BIG     = 6.0f;      // mass gained from a big orb
static const float BOOST_DRAIN  = 9.0f;      // mass consumed per second while boosting
static const float PATH_STEP    = 2.4f;      // world px between stored path samples
static const int   PATH_CAP     = 20000;     // rolled into a deque

static const int   MAX_SNAKES   = 14;        // 1 player + 13 bots
static const int   MAX_ORBS     = 5000;
static const int   MAX_PARTS    = 1024;
static const int   ORB_START    = 950;       // orbs seeded at match start
// Ambient food tops the arena up to ORB_CAP and then stops, so the field stays
// rich without draining the slot pool.  Death drops are deliberately allowed
// PAST that cap, up to ORB_HARD_CAP: a corpse that produces no food is the one
// case a player is guaranteed to notice, so it must never be silently dropped.
static const int   ORB_CAP      = 2200;      // ambient top-up ceiling
static const int   ORB_HARD_CAP = 4200;      // absolute ceiling, leaves headroom
// Corpse food expires so kills stay a contested prize instead of permanent
// litter.  Long enough that a player can cross the arena to claim a kill, short
// enough that the field drains and never reaches the hard cap.
static const float CORPSE_LIFE  = 26.0f;
static const float EAT_RADIUS   = 9.0f;      // base orb pickup radius (slither: 17)
static const float MAGNET_R     = 14.0f;     // small assist only - you still must touch food

// ---------------------------------------------------------------- skins
// Each skin is: body colour, bright accent, dark outline, plus a BAND pattern
// that repeats along the body.  The bands are what turn a single flat hue into
// a readable identity - a striped snake is recognisable from across the arena
// while two similarly-coloured solid snakes are not.
//
// Bands are defined as a repeating sequence of at most four colours plus the
// run length (in segments) of each entry, so flags and characters can be
// approximated without any per-segment authoring.
enum SkinBand {
    SB_SOLID = 0,   // one colour, no banding
    SB_STRIPE,      // alternating body / bandA
    SB_DOUBLE,      // body / bandA / body / bandB
    SB_TRIPLE,      // three colours cycling (flags)
    SB_BELLY        // dark belly stripe only, no colour change
};

struct Skin {
    const char* name;
    u32 body, accent, dark;
    int band;            // SkinBand
    int run;             // segments per band entry
    u32 bandA, bandB, bandC;
};

static const Skin SKINS[] = {
    { "NEON GREEN",  rgb(0x5B,0xE8,0x4A), rgb(0xB6,0xFF,0x7A), rgb(0x1E,0x6B,0x1E),
      SB_SOLID, 1, 0, 0, 0 },
    { "CYBER CYAN",  rgb(0x36,0xD8,0xF0), rgb(0xA8,0xF6,0xFF), rgb(0x0E,0x5C,0x72),
      SB_SOLID, 1, 0, 0, 0 },
    { "MAGMA ORANGE",rgb(0xFF,0x8A,0x2B), rgb(0xFF,0xD2,0x8A), rgb(0x7A,0x33,0x06),
      SB_SOLID, 1, 0, 0, 0 },
    { "TOXIC PURPLE",rgb(0xA8,0x5C,0xF0), rgb(0xE0,0xB8,0xFF), rgb(0x40,0x18,0x70),
      SB_SOLID, 1, 0, 0, 0 },
    { "CRIMSON",     rgb(0xF2,0x45,0x52), rgb(0xFF,0xA8,0xA8), rgb(0x70,0x10,0x18),
      SB_SOLID, 1, 0, 0, 0 },
    { "SOLAR YELLOW",rgb(0xF7,0xD1,0x2E), rgb(0xFF,0xF2,0x9E), rgb(0x7A,0x62,0x05),
      SB_SOLID, 1, 0, 0, 0 },
    { "ICE BLUE",    rgb(0x6F,0xA8,0xFF), rgb(0xC8,0xDF,0xFF), rgb(0x21,0x3F,0x7A),
      SB_SOLID, 1, 0, 0, 0 },
    { "SUGAR PINK",  rgb(0xFF,0x6F,0xC0), rgb(0xFF,0xC0,0xE4), rgb(0x7A,0x1F,0x59),
      SB_SOLID, 1, 0, 0, 0 },
    { "GHOST WHITE", rgb(0xE8,0xEE,0xF6), rgb(0xFF,0xFF,0xFF), rgb(0x6E,0x7A,0x8C),
      SB_SOLID, 1, 0, 0, 0 },
    { "SHADOW",      rgb(0x50,0x58,0x70), rgb(0x9A,0xA6,0xC0), rgb(0x1A,0x1E,0x28),
      SB_SOLID, 1, 0, 0, 0 },

    // --- patterned set -----------------------------------------------------
    { "BUMBLEBEE",   rgb(0xF2,0xC0,0x1E), rgb(0xFF,0xE8,0x8A), rgb(0x5A,0x42,0x04),
      SB_STRIPE, 3, rgb(0x1A,0x16,0x0C), 0, 0 },
    { "CORAL REEF",  rgb(0xFF,0x7A,0x5C), rgb(0xFF,0xC8,0xB4), rgb(0x7A,0x24,0x12),
      SB_DOUBLE, 3, rgb(0xFF,0xFF,0xF0), rgb(0x24,0xC4,0xC4), 0 },
    { "NEON WIRE",   rgb(0x1B,0xF0,0xC0), rgb(0xA8,0xFF,0xEE), rgb(0x05,0x5A,0x46),
      SB_STRIPE, 2, rgb(0x14,0x14,0x1E), 0, 0 },
    { "CANDY CANE",  rgb(0xFF,0xF2,0xF2), rgb(0xFF,0xFF,0xFF), rgb(0x7A,0x3A,0x3A),
      SB_STRIPE, 3, rgb(0xE8,0x28,0x3C), 0, 0 },
    { "NIGHT SKY",   rgb(0x22,0x2A,0x5A), rgb(0x8A,0x9A,0xE8), rgb(0x0A,0x0C,0x1E),
      SB_DOUBLE, 4, rgb(0xF2,0xE8,0xA0), rgb(0x60,0x70,0xC0), 0 },
    { "MINT CHIP",   rgb(0x9A,0xE8,0xC0), rgb(0xDC,0xFF,0xEE), rgb(0x2A,0x6A,0x4A),
      SB_STRIPE, 2, rgb(0x24,0x2A,0x24), 0, 0 },

    { "CHINA",       rgb(0xE8,0x28,0x28), rgb(0xFF,0x8A,0x8A), rgb(0x7A,0x08,0x08),
      SB_DOUBLE, 3, rgb(0xF2,0xD0,0x1E), rgb(0xF2,0xD0,0x1E), 0 },
    { "BRAZIL",      rgb(0x1E,0xA8,0x4A), rgb(0x8A,0xE8,0xA8), rgb(0x06,0x5A,0x22),
      SB_DOUBLE, 3, rgb(0xF2,0xD0,0x1E), rgb(0x1E,0x3A,0xC8), 0 },
    { "ARGENTINA",   rgb(0x6A,0xB8,0xF0), rgb(0xC8,0xE8,0xFF), rgb(0x1A,0x50,0x8A),
      SB_TRIPLE, 3, rgb(0xFF,0xFF,0xFF), rgb(0xF2,0xD0,0x1E), 0 },
    { "PORTUGAL",    rgb(0x1E,0x8A,0x3C), rgb(0x8A,0xE8,0xA0), rgb(0x06,0x44,0x1A),
      SB_DOUBLE, 3, rgb(0xE8,0x28,0x28), rgb(0xE8,0x28,0x28), 0 },
    { "JAPAN",       rgb(0xF4,0xF4,0xF8), rgb(0xFF,0xFF,0xFF), rgb(0x7A,0x7A,0x88),
      SB_STRIPE, 4, rgb(0xE8,0x2C,0x3C), 0, 0 },
    { "FRANCE",      rgb(0x2A,0x50,0xC8), rgb(0x8A,0xA8,0xFF), rgb(0x0A,0x1A,0x60),
      SB_TRIPLE, 3, rgb(0xFF,0xFF,0xFF), rgb(0xE8,0x28,0x38), 0 },
    { "GERMANY",     rgb(0x1A,0x1A,0x1E), rgb(0x9A,0x9A,0xA8), rgb(0x00,0x00,0x00),
      SB_DOUBLE, 3, rgb(0xE8,0x28,0x30), rgb(0xF2,0xD0,0x1E), 0 },
    { "UKRAINE",     rgb(0x2A,0x6A,0xE8), rgb(0x9A,0xC0,0xFF), rgb(0x0A,0x2A,0x70),
      SB_STRIPE, 4, rgb(0xF2,0xD8,0x2E), 0, 0 },
    { "INDIA",       rgb(0xFF,0x9A,0x2A), rgb(0xFF,0xD0,0x8A), rgb(0x7A,0x40,0x06),
      SB_TRIPLE, 3, rgb(0xFF,0xFF,0xFF), rgb(0x1E,0xA8,0x4A), 0 },
    { "SWEDEN",      rgb(0x2A,0x6A,0xD8), rgb(0x9A,0xC0,0xFF), rgb(0x0A,0x2A,0x70),
      SB_STRIPE, 4, rgb(0xF2,0xD8,0x2E), 0, 0 },

    { "MINION",      rgb(0xF2,0xD0,0x2E), rgb(0xFF,0xF0,0x9A), rgb(0x6A,0x58,0x08),
      SB_DOUBLE, 4, rgb(0x3A,0x5A,0x9A), rgb(0x3A,0x5A,0x9A), 0 },
    { "CHOCOLATE",   rgb(0x5A,0x32,0x1A), rgb(0xA8,0x70,0x44), rgb(0x28,0x14,0x08),
      SB_STRIPE, 2, rgb(0x3A,0x1E,0x0E), 0, 0 },
    { "MERMAID",     rgb(0x3A,0xC8,0xC0), rgb(0xA8,0xF2,0xEE), rgb(0x0A,0x5A,0x58),
      SB_STRIPE, 3, rgb(0x8A,0x3A,0xC8), 0, 0 },
    { "LAVA",        rgb(0xE8,0x3A,0x14), rgb(0xFF,0xA0,0x5A), rgb(0x6A,0x14,0x04),
      SB_STRIPE, 3, rgb(0x2A,0x0C,0x08), 0, 0 },
    { "ZEBRA",       rgb(0xF4,0xF4,0xF8), rgb(0xFF,0xFF,0xFF), rgb(0x6A,0x6A,0x74),
      SB_STRIPE, 2, rgb(0x14,0x14,0x1A), 0, 0 },
    { "TIGER",       rgb(0xF2,0x9A,0x1E), rgb(0xFF,0xD0,0x8A), rgb(0x6A,0x3A,0x04),
      SB_STRIPE, 2, rgb(0x1A,0x14,0x10), 0, 0 },
};
static const int SKIN_COUNT = (int)(sizeof(SKINS) / sizeof(SKINS[0]));

// ---------------------------------------------------------------- path samples
// The body is drawn along the head's travelled path.  Each sample records the
// radius at the time, so the snake tapers realistically.
struct PathPt { float x, y, r; };

// ---------------------------------------------------------------- orbs (food)
// Six silhouettes, picked per orb at spawn.  A field of identical circles reads
// as noise at a glance; distinct shapes let the eye pick out a fat drop from a
// speck without reading size, and they give slow-moving food something to do.
enum OrbShape {
    OS_DOT = 0,   // plain round speck - the common case
    OS_RING,      // donut: hollow centre
    OS_STAR,      // four-point sparkle
    OS_HEX,       // faceted gem
    OS_CRESCENT,  // moon
    OS_SPIRAL,    // little pinwheel
    OS_COUNT
};

struct Orb {
    bool  alive;
    float x, y, r, mass, vx, vy;
    u32   col, col2;
    float phase;      // for the pulsing glow
    float life;       // big orbs fade
    int   shape;      // OrbShape
    float spin;       // per-orb rotation, so the shapes are not all aligned
};

// ---------------------------------------------------------------- particles
struct Particle {
    bool  alive;
    float x, y, vx, vy, life, maxLife, size;
    u32   col;
    float drag;
};

// ---------------------------------------------------------------- dust
// Ambient motes that drift through the arena so the space never reads as empty
// black.  Fixed pool, recycled round-robin; purely decorative, never simulated
// against anything.
struct Dust {
    float x, y;     // world position
    float r;        // radius, 0.4..1.6
    float a;        // base alpha
    float ph;       // twinkle phase
    float par;      // parallax factor, 0.2..0.8 -> depth
};
static const int MAX_DUST = 260;
static Dust  g_dust[MAX_DUST];

// ---------------------------------------------------------------- snakes
enum BotBrain { BB_WANDER, BB_HUNT, BB_FLEE, BB_BOXIN };

struct Snake {
    bool  alive;
    bool  isPlayer;
    int   skin;
    float x, y;              // head position
    float ang;               // heading, radians
    float speed;             // current px/s
    float targetAng;         // where steering wants to go
    float turn;              // eased turn amount in [-1,1]
    float mass;
    float radius;            // head radius derived from mass
    float boostFuel;         // small grace so taps are not instant
    bool  boosting;
    std::deque<PathPt> path; // newest at the FRONT (push_front)
    int   score;
    int   kills;
    float glowT;             // boost glow animation
    float hurtT;
    // --- bot brain
    int   brain;
    float thinkT;
    float wanderAng;
    float boostHesitate;
    std::string name;
    float deathAnim;         // 1 -> 0 while the body scatters
    bool  frozen;            // test hook: hold position, skip the brain
};

// ---------------------------------------------------------------- input
struct Input {
    float mouseX, mouseY;    // in WORLD coordinates
    bool  mouseValid;
    bool  boost;             // space / left button held
    bool  left, right;       // manual steering
    bool  start;
    bool  restart;
    bool  back;
};
static Input g_in;

// ---------------------------------------------------------------- settings
// Everything the settings screen can change, persisted to snake_arena.ini.
//   mouseMode  0 = absolute (head points at the cursor, the old behaviour)
//              1 = relative (dragging the cursor turns the head; when the
//                  mouse stops the head keeps its heading, so it tracks like a
//                  twin-stick instead of snapping to a laser pointer)
static int   g_mouseMode  = 1;
// Input gain: cursor pixels of travel per frame that map to a full-rate turn.
// Higher sensitivity => fewer pixels needed => twitchier.  Implemented as a
// divisor rather than a multiplier so the slider stays well-behaved at 0.
static float g_sensMouse  = 1.0f;
// Ceiling on the head's rotation rate, as a multiple of TURN_RATE.
static float g_sensTurn   = 1.0f;
static float g_volMusic   = 0.55f;
static float g_volSfx     = 0.80f;
static int   g_quality    = 1;      // 0 = 1280x720 internal, 1 = 2560x1440
static bool  g_showFps    = false;
static bool  g_fullscreen = false;  // owned here, applied by part07_main.h

// Pause menu.  Esc never quits straight from gameplay: it opens this, so a
// stray keypress can no longer throw away a run in progress.
static int   g_pauseRow   = 0;      // highlighted entry
static float g_pauseT     = 0.0f;   // seconds since the menu opened (fade-in)
static bool  g_confirmQuit = false; // second confirmation before leaving

// Frame-rate readout, averaged over half a second so the number is readable
// rather than jittering every frame.
static double g_fpsAccum  = 0.0;
static int    g_fpsFrames = 0;
static float  g_fpsValue  = 0.0f;

// Relative-mode steering.
//
// This used to be an accumulator: each mouse move added to g_dragAccum and the
// sim drained it at up to TURN_RATE per frame.  That model coupled input to
// output rate, which produced the two complaints it was meant to fix - a fast
// flick left a backlog that kept the head turning after the mouse stopped
// ("laggy"), while a slow drag never filled the accumulator enough to move at
// all ("numb").  Worse, the two sliders both just scaled the same speed, so a
// player could not tell them apart.
//
// Now the mouse contributes a TURN RATE COMMAND in [-1, 1] and the sim applies
// it directly, with no backlog.  The two sliders finally mean different things:
//   g_sensMouse -> how much cursor travel maps to full-rate turning (input gain)
//   g_sensTurn  -> the ceiling on how fast the head may ever rotate (max rate)
static float g_turnCmd  = 0.0f;   // smoothed rate command, -1..1
static float g_turnRaw  = 0.0f;   // raw command for this frame, -1..1
// Test hook: when > 0, overrides the cursor-travel-per-full-rate distance so
// the steering response curve can be measured at several sensitivities.
static float g_probePx   = 0.0f;
// Self-test hook: which settings row the shot starts on (--setrow N), so the
// per-row preview column can be captured without driving the live window.
static int   g_shotRow   = 0;

// Cinematic launch clip (--cine).  g_cine suppresses the HUD and draws the
// corner badge; g_cineT elapsed time drives both the badge fade and the slow
// camera push.  Held here rather than in the renderer because the self-test
// driver sets them before the first frame.
static bool  g_cine    = false;
static float g_cineT   = 0.0f;

// ---------------------------------------------------------------- comfort
//
// Four accessibility options.  They are deliberately pure PREVIEW choices:
// none of them touches the simulation, so turning any of them off cannot change
// how the game plays or invalidate the deterministic regression baselines.
// Effects reduced here are all "the screen moves without you asking" or "the
// screen flashes", which is exactly the class of thing the Game Accessibility
// Guidelines flags under Vision and Cognitive.

// Screen shake on collisions.  0 = off, otherwise the magnitude multiplier.
static float g_shakeAmt   = 1.0f;
// Camera look-ahead.  0 = the camera centres on the snake, 1 = default lead.
// The guideline names "changing where the character is looking without the
// player's input" directly, so this has to be defeatable.
static float g_camLead    = 1.0f;
// Full-screen kill/death/wall washes.  0 = none, 1 = full.  NEVER call this
// "epilepsy safe mode" - the guidelines are explicit that naming it after a
// condition harms players and invites legal trouble.  It is an EFFECTS slider.
static float g_flashAmt   = 1.0f;
// Colour-blind support.  0 = off.  The presets shift the two colours that carry
// the most load (danger red, kill green); they do NOT apply a whole-screen
// filter, which the guidelines call a blunt instrument that players dislike.
static int   g_cbMode     = 0;
// Redundant non-colour channel.  When on, the player's own snake gets a bright
// spine stripe and the wall warning grows a chevron band, so "which one is me"
// and "the wall is close" survive even if every hue collapses to grey.
static bool  g_cbShape    = false;

#endif
