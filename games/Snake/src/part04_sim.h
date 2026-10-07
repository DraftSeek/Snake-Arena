
// ============================================================================
//  part04: game state, snake helpers, world simulation
// ============================================================================
#ifndef SNAKE_PART04_SIM_H
#define SNAKE_PART04_SIM_H

static Snake   g_snakes[MAX_SNAKES];
static Orb     g_orbs[MAX_ORBS];
static Particle g_parts[MAX_PARTS];
static int     g_partCursor = 0;

static float   g_time = 0.0f;
static int     g_state = 0;          // 0 menu, 1 playing, 2 dead, 3 settings, 4 paused
static float   g_stateT = 0.0f;
static int     g_playerIdx = 0;
static float   g_camX = 0, g_camY = 0;
static float   g_shake = 0;
// Screen flashes.  Separate channels so a kill and a death can overlap without
// one cancelling the other; the renderer picks the strongest.
static float   g_flashKill  = 0.0f;
static float   g_flashDeath = 0.0f;
static float   g_camLeadX = 0, g_camLeadY = 0;   // smoothed look-ahead offset
static int     g_liveOrbs = 0;
static int     g_killFeed[4];
static float   g_killFeedT[4];
static int     g_killFeedKiller[4];
static int     g_bestMass = 0;
static int     g_frames = 0;
static int     g_menuSkin = 0;
static float   g_menuT = 0.0f;
static float   g_seedT = 0.0f;

// ---------------------------------------------------------------- helpers
static inline float snakeRadius(float mass){
    float r = BASE_RADIUS + sqrtf(mass) * RADIUS_GROW;
    return clampf(r, BASE_RADIUS, MAX_RADIUS);
}
static inline float speedFor(bool boosting){
    // Slightly slower when huge, so giants are not unstoppable.
    return boosting ? BOOST_SPEED : HEAD_SPEED;
}
static inline float massToScore(float mass){ return mass * 10.0f; }

static int segCount(const Snake& s){
    float len = s.radius * SEG_SPACING;
    if (len < 1.0f) len = 1.0f;
    int n = (int)(s.path.size() / len);
    if (n < (int)MIN_SEGS) n = (int)MIN_SEGS;
    if (n > (int)MAX_SEGS) n = (int)MAX_SEGS;
    return n;
}

// Sample the path at arc distance d from the head.  Because samples are stored
// every PATH_STEP px this is a cheap index walk with a lerp for the remainder.
static bool pathAt(const Snake& s, float d, float& ox, float& oy, float& orad){
    if (s.path.empty()) return false;
    float idx = d / PATH_STEP;
    int i = (int)idx;
    if (i < 0) i = 0;
    if (i >= (int)s.path.size()){
        const PathPt& p = s.path.back();
        ox = p.x; oy = p.y; orad = p.r;
        return false;
    }
    float f = idx - (float)i;
    const PathPt& a = s.path[i];
    const PathPt& b = s.path[(i + 1 < (int)s.path.size()) ? (i + 1) : i];
    ox = lerpf(a.x, b.x, f);
    oy = lerpf(a.y, b.y, f);
    orad = lerpf(a.r, b.r, f);
    return true;
}

// ---------------------------------------------------------------- orbs
// `force` bypasses the ambient cap so a dead snake's food trail always lands.
// Without it the arena sits pinned at ORB_CAP after the first ~20 seconds and
// every corpse silently produced nothing.
static void spawnOrb(float x, float y, float mass, bool big, bool force = false){
    if (g_liveOrbs >= (force ? ORB_HARD_CAP : ORB_CAP)) return;
    for (int i = 0; i < MAX_ORBS; i++){
        Orb& o = g_orbs[i];
        if (o.alive) continue;
        g_liveOrbs++;
        o.alive = true;
        o.x = x; o.y = y;
        o.mass = mass;
        o.r = (big ? 7.2f : 3.4f) + sqrtf(mass) * (big ? 1.6f : 0.8f);
        o.vx = rndf(-40, 40); o.vy = rndf(-40, 40);
        float h = rndf();
        o.col  = hsv(h, 0.72f, 1.0f);
        o.col2 = hsv(h, 0.35f, 1.0f);
        o.phase = rndf(0, 6.28f);
        // Corpse food EXPIRES.  Without a lifetime it is a one-way flow: bots
        // die roughly 1.6 times a second and each corpse dumps 9-58 orbs, so the
        // field climbed to the hard cap within 40 seconds and stayed there,
        // turning the arena into an undifferentiated wall of pellets.  A
        // lifetime makes a kill a reward you have to go and claim rather than
        // permanent litter, and the field finds its own level.
        o.life = big ? 18.0f : (force ? CORPSE_LIFE : 0.0f);
        // Big drops are the reward for a kill, so they all get a readable
        // silhouette; ambient food mostly stays a plain speck so the field does
        // not turn into a shape salad.
        o.shape = big ? (OS_RING + (rndi(0, 2))) : (rndf() < 0.34f ? rndi(OS_RING, OS_COUNT - 1) : OS_DOT);
        o.spin = rndf(0, 6.28f);
        return;
    }
}

static bool orbFree(float x, float y, float rad){
    for (int i = 0; i < MAX_SNAKES; i++){
        const Snake& s = g_snakes[i];
        if (!s.alive) continue;
        float dx = x - s.x, dy = y - s.y;
        if (dx * dx + dy * dy < (rad + s.radius + 60.0f) * (rad + s.radius + 60.0f)) return false;
    }
    return true;
}

static void seedWorld(){
    for (int i = 0; i < MAX_ORBS; i++) g_orbs[i].alive = false;
    g_liveOrbs = 0;
    for (int i = 0; i < MAX_PARTS; i++) g_parts[i].alive = false;
    int placed = 0, guard = 0;
    while (placed < ORB_START && guard++ < ORB_START * 40){
        float a = rndf(0, 2.0f * PI);
        float rr = sqrtf(rndf()) * (WORLD_R - 60.0f);
        float x = cosf(a) * rr, y = sinf(a) * rr;
        if (!orbFree(x, y, 8.0f)) continue;
        spawnOrb(x, y, rndf(0.8f, 1.6f), false);
        placed++;
    }
}

// ---------------------------------------------------------------- particles
static void spawnParticle(float x, float y, float vx, float vy, float life, float size, u32 col, float drag = 2.6f){
    for (int k = 0; k < MAX_PARTS; k++){
        int i = (g_partCursor + k) % MAX_PARTS;
        Particle& p = g_parts[i];
        if (p.alive) continue;
        p.alive = true; p.x = x; p.y = y; p.vx = vx; p.vy = vy;
        p.life = life; p.maxLife = life; p.size = size; p.col = col; p.drag = drag;
        g_partCursor = (i + 1) % MAX_PARTS;
        return;
    }
}
static void spawnBurst(float x, float y, int count, float speed, float size, u32 col){
    for (int i = 0; i < count; i++){
        float a = rndf(0, 2.0f * PI), sp = rndf(speed * 0.25f, speed);
        spawnParticle(x, y, cosf(a) * sp, sinf(a) * sp, rndf(0.30f, 0.75f), rndf(size * 0.5f, size), mixCol(col, 0xFFFFFFFFu, rndf(0, 0.5f)));
    }
}

// ---------------------------------------------------------------- spawning
static const char* BOT_NAMES[] = {
    "VIPER", "NOODLE", "KAA", "SLINKY", "BOA", "ZIGZAG", "TWISTER", "MEDUSA",
    "PYTHON", "COBRA", "MAMBA", "SERPENT", "ANKAA", "WIGGLE", "HYDRA", "RATTLER",
};
static const int BOT_NAME_COUNT = (int)(sizeof(BOT_NAMES) / sizeof(BOT_NAMES[0]));

static void spawnSnake(int i, bool player, int skin){
    Snake& s = g_snakes[i];
    float a = rndf(0, 2.0f * PI);
    float rr = player ? 0.0f : rndf(0.25f, 0.92f) * WORLD_R;
    s.alive = true;
    s.isPlayer = player;
    s.skin = skin;
    s.x = cosf(a) * rr;
    s.y = sinf(a) * rr;
    s.ang = rndf(0, 2.0f * PI);
    s.targetAng = s.ang;
    s.turn = 0;
    s.mass = player ? MASS_START : rndf(9.0f, 34.0f);
    s.radius = snakeRadius(s.mass);
    s.speed = HEAD_SPEED;
    s.boostFuel = 0.6f;
    s.boosting = false;
    s.score = 0;
    s.kills = 0;
    s.glowT = 0;
    s.hurtT = 0;
    s.brain = BB_WANDER;
    s.thinkT = rndf(0, 0.6f);
    s.wanderAng = s.ang;
    s.boostHesitate = rndf(0.5f, 3.0f);
    s.deathAnim = 1.0f;
    s.name = player ? "YOU" : BOT_NAMES[rndi(0, BOT_NAME_COUNT - 1)];
    s.path.clear();
    // Lay a straight tail behind the head so it does not pop in.
    for (int k = 0; k < 420; k++){
        PathPt p;
        p.x = s.x - cosf(s.ang) * (float)k * PATH_STEP;
        p.y = s.y - sinf(s.ang) * (float)k * PATH_STEP;
        p.r = s.radius;
        s.path.push_back(p);
    }
}

static void scatterSnake(Snake& s){
    // A dead snake turns into a trail of food - the core slither mechanic.
    //
    // The trail is SPARSER than the body: one orb every third segment, with the
    // orb carrying the mass of all three.  Emitting one orb per segment made a
    // corpse dump up to 300 separate pellets (MAX_SEGS), and with bots dying
    // steadily that inflow outran everything fourteen snakes could eat - the
    // field climbed to the hard cap and stayed.  Fewer, fatter orbs keep the
    // total mass identical while cutting the orb COUNT by two thirds, so the
    // trail still reads as a corpse but the arena stays playable.
    int n = segCount(s);
    float spacing = s.radius * SEG_SPACING;
    const int EVERY = 3;
    for (int i = 0; i < n; i += EVERY){
        float d = (float)i * spacing * 1.35f;
        float px, py, pr;
        if (!pathAt(s, d, px, py, pr)) break;
        float m = s.mass / (float)(n > 0 ? n : 1) * 1.45f * (float)EVERY;
        m = clampf(m, 0.8f, 7.0f);
        // force=true: a corpse's trail is the one drop a player always notices,
        // so it is allowed past the ambient cap.
        spawnOrb(px + rndf(-4, 4), py + rndf(-4, 4), m, m > 3.0f, true);
    }
    spawnBurst(s.x, s.y, 34, 430.0f, 7.0f, SKINS[s.skin].accent);
}

static void startMatch(int playerSkin){
    for (int i = 0; i < MAX_SNAKES; i++) g_snakes[i].alive = false;
    seedWorld();
    spawnSnake(0, true, playerSkin);
    g_playerIdx = 0;
    for (int i = 1; i < MAX_SNAKES; i++) spawnSnake(i, false, rndi(0, SKIN_COUNT - 1));
    g_time = 0; g_state = 1; g_stateT = 0; g_shake = 0; g_bestMass = 0;
    g_camX = g_snakes[0].x; g_camY = g_snakes[0].y;
    for (int i = 0; i < 4; i++){ g_killFeed[i] = -1; g_killFeedT[i] = 0; g_killFeedKiller[i] = -1; }
}

// Ambient dust is seeded once across a generous multiple of the arena so the
// parallax layers still have motes to show when the camera sits near an edge.
static bool g_dustInit = false;
static void initDust(){
    if (g_dustInit) return;
    g_dustInit = true;
    float span = WORLD_R * 2.6f;
    for (int i = 0; i < MAX_DUST; i++){
        Dust& d = g_dust[i];
        d.x = rndf(-span, span);
        d.y = rndf(-span, span);
        d.r = rndf(0.5f, 1.7f);
        d.a = rndf(0.16f, 0.55f);
        d.ph = rndf(0, 2.0f * PI);
        // Three depth bands rather than a continuum, so the layers read as
        // distinct planes of depth instead of a uniform fog.
        int band = rndi(0, 2);
        d.par = (band == 0) ? 0.25f : (band == 1 ? 0.50f : 0.78f);
        d.r *= (band == 0) ? 0.7f : (band == 1 ? 1.0f : 1.3f);
        d.a *= (band == 0) ? 0.7f : (band == 1 ? 1.0f : 1.2f);
    }
}

static void pushKillFeed(int victim, int killer){
    for (int i = 3; i > 0; i--){ g_killFeed[i] = g_killFeed[i-1]; g_killFeedT[i] = g_killFeedT[i-1]; g_killFeedKiller[i] = g_killFeedKiller[i-1]; }
    g_killFeed[0] = victim; g_killFeedT[0] = 4.2f; g_killFeedKiller[0] = killer;
}

#endif
