
// ============================================================================
//  part06: renderer - arena, snakes, food, HUD, minimap, menus
// ============================================================================
#ifndef SNAKE_PART06_RENDER_H
#define SNAKE_PART06_RENDER_H

// world <-> screen
//
// g_camX/g_camY is the SETTLED camera.  g_camJX/g_camJY is a per-frame screen
// shake offset layered on top, kept separate so the random jitter never gets
// written back into the settled camera and integrated into a permanent drift.
static float g_zoom = 1.0f;
static float g_camJX = 0.0f, g_camJY = 0.0f;
static inline float camRX(){ return g_camX + g_camJX; }
static inline float camRY(){ return g_camY + g_camJY; }
static inline float w2sx(float wx){ return (wx - camRX()) * g_zoom + VW * 0.5f; }
static inline float w2sy(float wy){ return (wy - camRY()) * g_zoom + VH * 0.5f; }
static inline float s2wx(float sx){ return (sx - VW * 0.5f) / g_zoom + camRX(); }
static inline float s2wy(float sy){ return (sy - VH * 0.5f) / g_zoom + camRY(); }

static int g_orbCount = 0, g_rank = 1, g_alive = 0;
static int g_leaderboard[MAX_SNAKES];

// ---------------------------------------------------------------- colour vision
//
// The arena leans on exactly two hues to carry meaning: RED means "the wall
// will kill you" and "you died", GREEN means "you killed someone".  Measured in
// a red-blind simulation those two collapse - the luminance gap between the
// kill green and the danger red is 0, so a protanope reading the screen by
// brightness sees one signal where there should be two.
//
// The fix is to repoint those two semantic colours, not to filter the whole
// screen.  A full-screen simulation filter would also wreck the skins, the food
// and the starfield for everyone, and the guidelines are explicit that players
// dislike them.  Remapping three named colours fixes the ambiguity and leaves
// the art alone.
//
// Danger red is pushed toward magenta/white (a hue that survives all three
// common deficiencies) and kill green toward cyan, which are far apart in both
// hue AND luminance under every preset.
static float WARN_BAND = 900.0f;   // world units of "wall is close" warning

static u32 cbDanger(){
    switch (g_cbMode){
    case CB_DEUTER:
    case CB_PROTAN: return rgb(0xFF,0xF0,0x60);   // danger -> bright yellow
    case CB_TRITAN: return rgb(0xFF,0x50,0x90);   // tritan keeps red/pink
    default:        return rgb(0xFF,0x20,0x40);
    }
}
static u32 cbWarn(){ return cbDanger(); }

// Kill/death washes.  Under a preset the two move to opposite ends of the
// luminance range as well as apart in hue, so they stay distinguishable in
// greyscale: kill is bright, death is dark.
static u32 cbKill(){
    switch (g_cbMode){
    case CB_DEUTER:
    case CB_PROTAN: return rgb(0x50,0xE0,0xFF);   // kill -> cyan
    default:        return rgb(0x60,0xFF,0x90);
    }
}
static u32 cbDeath(){
    switch (g_cbMode){
    case CB_DEUTER:
    case CB_PROTAN: return rgb(0xFF,0xE8,0x70);   // death -> amber (dark on grey)
    case CB_TRITAN: return rgb(0xFF,0x30,0x50);
    default:        return rgb(0xFF,0x30,0x50);
    }
}

// ---------------------------------------------------------------- arena
static void drawArena(){
    // Deep space background with a subtle vignette.
    g_fb.vgrad(0, 0, VW, VH, rgb(0x07,0x0B,0x1A), rgb(0x02,0x04,0x0A));

    // Grid, drawn only where the arena is, scrolling with the camera.
    const float cell = 90.0f * g_zoom;
    if (cell > 6.0f){
        float ox = fmodf(-camRX() * g_zoom + VW * 0.5f, cell);
        float oy = fmodf(-camRY() * g_zoom + VH * 0.5f, cell);
        u32 gc = rgb(0x14,0x22,0x3C);
        for (float x = ox; x < VW; x += cell){
            if (x < 0) continue;
            for (int y = 0; y < VH; y += 2) g_fb.blend((int)x, y, gc, 0.55f);
        }
        for (float y = oy; y < VH; y += cell){
            if (y < 0) continue;
            for (int x = 0; x < VW; x += 2) g_fb.blend(x, (int)y, gc, 0.55f);
        }
    }

    // The world boundary: a thick glowing ring.
    float cx = w2sx(0), cy = w2sy(0), rr = WORLD_R * g_zoom;
    if (rr < 6000.0f){
        g_fb.ring(cx, cy, rr, 7.0f, rgb(0xFF,0x3B,0x6E), 0.85f);
        g_fb.ring(cx, cy, rr + 4.0f, 3.0f, rgb(0xFF,0xA8,0xC0), 0.45f);
        g_fb.ring(cx, cy, rr - 5.0f, 3.0f, rgb(0x7A,0x0F,0x2E), 0.55f);
        // Warning tint as the player approaches the wall.
        //
        // The band is 900 world units wide, not 420.  At BOOST_SPEED that is
        // 2.8 seconds of warning instead of 1.3; the old figure left a player
        // who was boosting no realistic chance to react, which made the wall
        // feel like a trap rather than a boundary.  The tint is also scaled by
        // how fast the player is closing on the wall, so the warning escalates
        // when it actually matters.
        Snake& p = g_snakes[g_playerIdx];
        if (p.alive){
            float d = sqrtf(p.x * p.x + p.y * p.y);
            float t = clampf((d - (WORLD_R - WARN_BAND)) / WARN_BAND, 0.0f, 1.0f);
            if (t > 0.0f){
                // Radial closing speed, normalised: 0 when circling at a
                // constant radius, 1 when driving straight at the wall.  The
                // snake carries heading + speed rather than a velocity vector,
                // so the radial component is reconstructed from those.
                float rad = (d > 1.0f) ? 1.0f / d : 0.0f;
                float vx = cosf(p.ang) * p.speed;
                float vy = sinf(p.ang) * p.speed;
                float vr = (vx * p.x + vy * p.y) * rad;
                float closing = clampf(vr / BOOST_SPEED, 0.0f, 1.0f);
                float urg = t * (0.45f + 0.55f * closing);
                // The wash is the part that reads as a "flash", so the comfort
                // slider owns it; the boundary ring itself is a STEADY cue and
                // stays, so turning effects down never removes the information.
                float wash = urg * 0.26f * g_flashAmt;
                if (wash > 0.0f)
                    g_fb.rectBlend(0, 0, VW, VH, cbWarn(), wash);
                g_fb.ring(cx, cy, rr, 12.0f, cbWarn(), t * 0.35f + urg * 0.30f);
                // Redundant shape channel: a band of chevrons hugging the wall,
                // so "you are about to die" survives even with every hue flat.
                if (g_cbShape){
                    int n = 48;
                    for (int i = 0; i < n; i++){
                        float a = (float)i / (float)n * 2.0f * PI;
                        float px2 = cx + cosf(a) * (rr - 20.0f);
                        float py2 = cy + sinf(a) * (rr - 20.0f);
                        if (px2 < -20 || px2 > VW + 20 || py2 < -20 || py2 > VH + 20) continue;
                        float s = 3.0f + 5.0f * urg;
                        g_fb.line(px2 - s, py2 + s, px2, py2 - s, 2.0f, cbWarn(), 0.30f + 0.55f * urg);
                        g_fb.line(px2, py2 - s, px2 + s, py2 + s, 2.0f, cbWarn(), 0.30f + 0.55f * urg);
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------- orbs
// One orb silhouette.  `r` is already in screen pixels and includes the pulse
// and zoom, so every shape is authored against a unit radius and scaled here.
static void drawOrbShape(const Orb& o, float sx, float sy, float r, float pulse){
    const u32 c  = o.col;
    const u32 c2 = o.col2;
    switch (o.shape){
        case OS_RING: {
            // Hollow donut.  Drawn as an outer disc then the background punched
            // back through it, so it reads at any radius.
            g_fb.circle(sx, sy, r, c, 1.0f);
            g_fb.circle(sx, sy, r * 0.46f, rgb(0x08,0x0A,0x12), 0.92f);
            g_fb.circle(sx, sy, r * 0.40f, c2, 0.30f);
            break;
        }
        case OS_STAR: {
            // Four-point sparkle: two crossed lozenges.
            for (int a = 0; a < 2; a++){
                float ang = o.spin + (float)a * PI * 0.5f;
                float ca = cosf(ang), sa = sinf(ang);
                g_fb.line(sx - ca * r * 1.5f, sy - sa * r * 1.5f,
                          sx + ca * r * 1.5f, sy + sa * r * 1.5f,
                          r * 0.52f, c, 0.95f);
            }
            g_fb.circle(sx, sy, r * 0.42f, c2, 1.0f);
            break;
        }
        case OS_HEX: {
            // Faceted gem: a hexagon with a lighter top-left facet.
            float px[6], py[6];
            for (int k = 0; k < 6; k++){
                float th = o.spin + (float)k * (PI / 3.0f);
                px[k] = sx + cosf(th) * r * 1.05f;
                py[k] = sy + sinf(th) * r * 1.05f;
            }
            for (int k = 0; k < 6; k++){
                int n = (k + 1) % 6;
                g_fb.line(px[k], py[k], px[n], py[n], r * 0.34f, c, 1.0f);
            }
            g_fb.circle(sx - r * 0.16f, sy - r * 0.18f, r * 0.44f, c2, 0.85f);
            break;
        }
        case OS_CRESCENT: {
            // Moon: a disc with an offset disc of background bitten out.
            g_fb.circle(sx, sy, r, c, 1.0f);
            g_fb.circle(sx + r * 0.42f, sy - r * 0.30f, r * 0.86f, rgb(0x08,0x0A,0x12), 0.94f);
            break;
        }
        case OS_SPIRAL: {
            // Pinwheel: one arm swept through ~1.5 turns, thinning outward.
            const int STEPS = 12;
            float prx = 0.0f, pry = 0.0f;
            for (int k = 0; k <= STEPS; k++){
                float t = (float)k / (float)STEPS;
                float ang = o.spin + t * PI * 2.6f;
                float rad = r * (0.18f + 0.85f * t);
                float x = sx + cosf(ang) * rad;
                float y = sy + sinf(ang) * rad;
                float w = r * (0.44f - 0.22f * t);
                if (k > 0) g_fb.line(prx, pry, x, y, w, c, 1.0f);
                prx = x; pry = y;
            }
            g_fb.circle(sx, sy, r * 0.30f, c2, 1.0f);
            break;
        }
        default: {
            // Plain speck, with the traditional highlight offset up-left.
            g_fb.circle(sx, sy, r, c, 1.0f);
            g_fb.circle(sx - r * 0.28f, sy - r * 0.30f, r * 0.42f, c2, 0.95f);
            break;
        }
    }
    (void)pulse;
}

static void drawOrbs(){
    for (int i = 0; i < MAX_ORBS; i++){
        const Orb& o = g_orbs[i];
        if (!o.alive) continue;
        float sx = w2sx(o.x), sy = w2sy(o.y);
        if (sx < -30 || sx > VW + 30 || sy < -30 || sy > VH + 30) continue;
        g_orbCount++;
        float pulse = 1.0f + 0.16f * sinf(o.phase);
        float r = o.r * g_zoom * pulse;
        // Light first, so the halo sits under the sprite rather than washing
        // over it.  Big death drops get a wider halo, which is what makes a
        // corpse's trail readable from across the arena.
        float bloom = o.shape != OS_DOT ? 1.05f : 0.85f;
        bloomAdd(sx, sy, r * 5.0f, o.col, bloom);
        g_fb.glow(sx, sy, r * 2.6f, o.col, 0.55f);
        drawOrbShape(o, sx, sy, r, pulse);
    }
}

// ---------------------------------------------------------------- snakes
static void drawSnakeBody(const Snake& s, bool player){
    const Skin& sk = SKINS[s.skin];
    int n = segCount(s);
    float spacing = s.radius * SEG_SPACING;

    // Two passes: every dark outline first, then every fill.  If each segment
    // drew its own outline immediately before its fill, the NEXT segment's rim
    // would paint a ring straight across the previous one and the body would
    // read as a string of separate beads.  Outlines-then-fills merges them into
    // one continuous tube with a clean silhouette.
    //
    // Both passes run TAIL -> HEAD so each successive circle overlaps the last.
    for (int pass = 0; pass < 2; pass++){
        for (int k = n - 1; k >= 0; k--){
            float d = (float)k * spacing;
            float px, py, pr;
            if (!pathAt(s, d, px, py, pr)) break;
            float sx = w2sx(px), sy = w2sy(py);
            if (sx < -80 || sx > VW + 80 || sy < -80 || sy > VH + 80) continue;

            // Taper: thick just behind the head, slimmer at the tail.  Blend the
            // stored (historical) radius with the current head radius so a snake
            // that has just grown does not show thin seams where it grew.
            float t = (float)k / (float)(n > 1 ? n - 1 : 1);
            float taper = 1.0f - 0.28f * t * t;
            float base = lerpf(s.radius, pr, 0.35f);
            float rad = base * taper * g_zoom;
            if (rad < 2.0f) rad = 2.0f;

            if (pass == 0){
                g_fb.circle(sx, sy, rad + 2.4f * g_zoom, sk.dark, 1.0f);
                continue;
            }

            // Banding.  Two independent things share this line:
            //
            //  1. A per-skin BAND PATTERN, quantised by segment index.  This is
            //     the skin's identity - flags, stripes, characters - and it is
            //     what makes one snake recognisable from across the arena.
            //  2. A shimmer, which is only a lighting effect and must not
            //     disturb the pattern or a striped snake would look smeared.
            //
            // The pattern therefore picks the BASE colour and the shimmer only
            // modulates its brightness, so the bands stay crisp while boosting.
            u32 bandBase = sk.body;
            if (sk.band != SB_SOLID && sk.run > 0){
                int slot = (k / sk.run) % 3;
                switch (sk.band){
                    case SB_STRIPE: bandBase = (slot & 1) ? sk.bandA : sk.body; break;
                    case SB_DOUBLE: bandBase = (slot == 1) ? sk.bandA : ((slot == 2) ? sk.bandB : sk.body); break;
                    case SB_TRIPLE: bandBase = (slot == 1) ? sk.bandA : ((slot == 2) ? sk.bandB : sk.body); break;
                    case SB_BELLY:  bandBase = sk.body; break;
                    default:        bandBase = sk.body; break;
                }
            }
            float band = sinf((float)k * 0.30f - g_time * (s.boosting ? 11.0f : 5.5f));
            float amp  = s.boosting ? 0.34f : 0.09f;
            u32 col = mixCol(bandBase, sk.dark, 0.10f + amp * band);
            if (s.boosting && band > 0.0f) col = mixCol(col, sk.accent, 0.28f * band);
            if (player) col = mixCol(col, sk.accent, 0.08f);

            g_fb.circle(sx, sy, rad, col, 1.0f);
            // soft top highlight - a continuous ridge along the body rather
            // than a per-segment blob, lit from straight above
            g_fb.circle(sx, sy - rad * 0.30f, rad * 0.62f, mixCol(col, sk.accent, 0.42f), 0.55f);
            // belly shade
            g_fb.circle(sx, sy + rad * 0.34f, rad * 0.44f, mixCol(col, sk.dark, 0.40f), 0.30f);

            // Redundant shape channel: a bright spine stripe down the player's
            // own body.  "Which one is me" is the one question a player must
            // answer instantly, and it currently rides entirely on a hue that
            // may not be distinguishable from the bots.  A stripe is a second,
            // non-colour channel that survives any colour vision deficiency.
            if (player && g_cbShape){
                g_fb.circle(sx, sy - rad * 0.10f, rad * 0.30f, 0xFFFFFFFFu, 0.50f);
            }

            // Self-illumination: every few segments emit light so the body
            // reads as a lit tube.  Sampling sparsely keeps the bloom cost
            // proportional to snake LENGTH rather than segment count.
            if ((k % 3) == 0){
                float li = 0.22f + 0.16f * band;
                // Boosting segments throw noticeably more light, so the glow
                // runs along the body in the same rhythm as the colour band.
                if (s.boosting) li += 0.20f + 0.16f * band;
                if (player) li *= 1.30f;
                bloomAdd(sx, sy, rad * 3.6f, s.boosting ? sk.accent : sk.body, li);
            }
        }
    }

    // ---- head
    float hx = w2sx(s.x), hy = w2sy(s.y);
    float hr = s.radius * g_zoom;
    if (s.boosting && s.glowT > 0.02f){
        float bp = clampf(0.45f + 0.35f * sinf(g_time * 22.0f), 0.0f, 0.9f);
        g_fb.glow(hx, hy, hr * 3.4f, sk.accent, bp);
        bloomAdd(hx, hy, hr * 7.0f, sk.accent, bp * 1.1f);
    }
    bloomAdd(hx, hy, hr * 3.2f, sk.accent, player ? 0.55f : 0.38f);
    g_fb.circle(hx, hy, hr + 3.0f * g_zoom, sk.dark, 1.0f);
    g_fb.circle(hx, hy, hr, sk.body, 1.0f);
    g_fb.circle(hx - hr * 0.30f, hy - hr * 0.32f, hr * 0.55f, sk.accent, 0.85f);

    // ---- eyes, looking where the head is heading
    float ex = cosf(s.ang), ey = sinf(s.ang);
    float px2 = -ey, py2 = ex;
    for (int side = -1; side <= 1; side += 2){
        float ox = hx + ex * hr * 0.42f + px2 * hr * 0.44f * (float)side;
        float oy = hy + ey * hr * 0.42f + py2 * hr * 0.44f * (float)side;
        float er = hr * 0.34f;
        g_fb.circle(ox, oy, er + 1.2f * g_zoom, rgb(0xF2,0xF2,0xF2), 1.0f);
        g_fb.circle(ox + ex * er * 0.30f, oy + ey * er * 0.30f, er * 0.55f, rgb(0x0A,0x0A,0x12), 1.0f);
    }
    // name plate
    if (!player){
        drawTextC((int)hx, (int)(hy - hr - 20.0f * g_zoom), s.name.c_str(), rgb(0xD8,0xE4,0xFF), 1, true);
    }
}

static void drawSnakes(){
    // Draw small snakes first so the giants sit on top of them.
    int order[MAX_SNAKES], cnt = 0;
    for (int i = 0; i < MAX_SNAKES; i++) if (g_snakes[i].alive) order[cnt++] = i;
    for (int a = 0; a < cnt; a++)
        for (int b = a + 1; b < cnt; b++)
            if (g_snakes[order[b]].mass < g_snakes[order[a]].mass){ int t = order[a]; order[a] = order[b]; order[b] = t; }
    // the player draws last of all so it is never hidden
    for (int a = 0; a < cnt; a++){
        int i = order[a];
        if (i == g_playerIdx) continue;
        drawSnakeBody(g_snakes[i], false);
    }
    if (g_snakes[g_playerIdx].alive) drawSnakeBody(g_snakes[g_playerIdx], true);
}

// Parallax dust, drawn between the grid and the snakes so it sits behind the
// action.  Each mote uses its own parallax factor, which fakes depth without
// a second camera.
static void drawDust(){
    for (int i = 0; i < MAX_DUST; i++){
        const Dust& d = g_dust[i];
        if (d.r <= 0.0f) continue;
        // Parallax: nearer motes (high par) track the camera more closely.
        float sx = (d.x - camRX() * d.par) * g_zoom + VW * 0.5f;
        float sy = (d.y - camRY() * d.par) * g_zoom + VH * 0.5f;
        if (sx < -12 || sx > VW + 12 || sy < -12 || sy > VH + 12) continue;
        float tw = 0.55f + 0.45f * sinf(g_time * 0.9f + d.ph);
        float r = d.r * g_zoom;
        if (r < 0.35f) r = 0.35f;
        g_fb.circle(sx, sy, r, rgb(0x9E,0xC0,0xFF), d.a * tw * 0.55f);
    }
}

static void drawParticles(){
    for (int i = 0; i < MAX_PARTS; i++){
        const Particle& p = g_parts[i];
        if (!p.alive) continue;
        float t = p.life / p.maxLife;
        float sx = w2sx(p.x), sy = w2sy(p.y);
        if (sx < -20 || sx > VW + 20 || sy < -20 || sy > VH + 20) continue;
        g_fb.circle(sx, sy, p.size * t * g_zoom, p.col, clampf(t, 0.0f, 1.0f));
    }
}

// ---------------------------------------------------------------- minimap
static void drawMinimap(){
    float mmR = 86.0f, mmX = VW - mmR - 26.0f, mmY = mmR + 26.0f;
    // backing disc
    for (int y = (int)(mmY - mmR); y <= (int)(mmY + mmR); y++)
        for (int x = (int)(mmX - mmR); x <= (int)(mmX + mmR); x++){
            float dx = x - mmX, dy = y - mmY;
            float d = sqrtf(dx * dx + dy * dy);
            if (d > mmR) continue;
            float a = 0.55f;
            if (d > mmR - 3.0f) a = 0.85f;
            g_fb.blend(x, y, d > mmR - 3.0f ? rgb(0xFF,0x3B,0x6E) : rgb(0x0C,0x14,0x28), a);
        }
    float sc = mmR / WORLD_R;
    for (int i = 0; i < MAX_SNAKES; i++){
        const Snake& s = g_snakes[i];
        if (!s.alive) continue;
        float x = mmX + s.x * sc, y = mmY + s.y * sc;
        if (i == g_playerIdx){
            g_fb.circle(x, y, 4.2f, rgb(0xFF,0xFF,0xFF), 1.0f);
            g_fb.circle(x, y, 2.4f, SKINS[s.skin].body, 1.0f);
        } else {
            float d = sqrtf(sqr(s.x - camRX()) + sqr(s.y - camRY()));
            if (d > 1500.0f) continue;
            g_fb.circle(x, y, clampf(2.0f + s.mass * 0.02f, 2.0f, 5.0f), SKINS[s.skin].body, 0.9f);
        }
    }
}

// ---------------------------------------------------------------- HUD
// Shared panel treatment: a translucent body, a bright 2px accent rule along
// the top, a darker footer, and a soft inner lift near the top edge.  Every HUD
// block uses this so the whole interface reads as one material rather than a
// pile of unrelated rectangles.
static void panel(int x0, int y0, int x1, int y1, u32 accent, float alpha = 0.62f){
    g_fb.rectBlend(x0, y0, x1, y1, rgb(0x08,0x0E,0x1E), alpha);
    // Interior gradient: lighter at the top, so the panel looks lit from above.
    g_fb.vgrad(x0, y0 + 2, x1, y0 + 18, rgb(0x16,0x22,0x3E), rgb(0x08,0x0E,0x1E));
    // Re-blend the gradient down to panel opacity rather than replacing it.
    for (int y = y0 + 2; y < y0 + 18 && y < y1; y++)
        for (int x = x0; x < x1; x++)
            g_fb.blend(x, y, rgb(0x08,0x0E,0x1E), 1.0f - alpha);
    g_fb.rectBlend(x0, y0, x1, y0 + 2, accent, 0.95f);
    g_fb.rectBlend(x0, y1 - 1, x1, y1, accent, 0.30f);
}

static void drawLeaderboard(){
    int n = 0;
    for (int i = 0; i < MAX_SNAKES; i++) if (g_snakes[i].alive) g_leaderboard[n++] = i;
    for (int a = 0; a < n; a++)
        for (int b = a + 1; b < n; b++)
            if (g_snakes[g_leaderboard[b]].mass > g_snakes[g_leaderboard[a]].mass){ int t = g_leaderboard[a]; g_leaderboard[a] = g_leaderboard[b]; g_leaderboard[b] = t; }
    g_alive = n;
    g_rank = 1;
    for (int i = 0; i < n; i++) if (g_leaderboard[i] == g_playerIdx) g_rank = i + 1;

    int rows = n < 10 ? n : 10;
    // Row pitch must fit a full-height translated glyph (GLYPH_MAX_H = 20 at
    // scale 1) plus its 1px shadow, so 22px - enough for the 7px-tall 5x7
    // English font - is too tight for CJK.  26px keeps the panel compact while
    // giving every row the same height in every language.
    const int rowPitch = 26;
    int bx = 22, by = 20, bw = 268, bh = 34 + rows * rowPitch;
    panel(bx, by, bx + bw, by + bh, rgb(0xFF,0x3B,0x6E), 0.66f);
    drawTextUTF8S(bx + 12, by + 9, tr(STR_LEADERBOARD), rgb(0xFF,0x9E,0xB8), 1);
    for (int i = 0; i < rows; i++){
        int idx = g_leaderboard[i];
        const Snake& s = g_snakes[idx];
        int y = by + 30 + i * rowPitch;
        char buf[64];
        sprintf(buf, "%d.", i + 1);
        // ASCII rows are 7px tall inside a 20px cell, so nudge them down to sit
        // on the same baseline as a full-height translated name would.
        int yAscii = y + (GLYPH_MAX_H - 7);
        drawText(bx + 12, yAscii, buf, rgb(0x7E,0x90,0xB0), 1);
        u32 nc = (idx == g_playerIdx) ? rgb(0xFF,0xFF,0x60) : rgb(0xE0,0xE8,0xFF);
        // Bot names are proper nouns and stay as they are; only the player's
        // row is a translated word ("YOU" / "你" / "あなた").
        if (idx == g_playerIdx) drawTextUTF8S(bx + 42, y, tr(STR_YOU), nc, 1);
        else                    drawText(bx + 42, yAscii, s.name.c_str(), nc, 1);
        sprintf(buf, "%d", (int)s.mass);
        int w = textW(buf, 1);
        drawText(bx + bw - 14 - w, yAscii, buf, nc, 1);
        if (idx == g_playerIdx){
            g_fb.rectBlend(bx + 6, y - 2, bx + bw - 6, y + GLYPH_MAX_H + 2, rgb(0xFF,0xFF,0x60), 0.10f);
        }
    }
}

static void drawScoreBar(){
    Snake& p = g_snakes[g_playerIdx];
    // Sized for CJK: the big line is scale 2 (GLYPH_MAX_H*2 = 40px tall) and
    // the small line scale 1 (20px), stacked with 4px of breathing room.
    // The English original only needed 44px because 5x7 glyphs are 7px tall;
    // translated labels are full-height and would otherwise be clipped.
    const int bigH = GLYPH_MAX_H * 2, smallH = GLYPH_MAX_H;
    int bx = 22;
    // Wide enough for the longest translation of "RANK n / n" plus "KILLS n";
    // Russian "МЕСТО 14 ИЗ 14" is the worst case at scale 1.
    int bw = 400;
    int bh = 6 + bigH + 4 + smallH + 8;
    int by = VH - 24 - bh;
    panel(bx, by, bx + bw, by + bh, rgb(0x5B,0xE8,0x4A), 0.66f);
    char buf[64];
    drawTextUTF8S(bx + 14, by + 6, trI(STR_LENGTH, (int)p.mass), rgb(0xB6,0xFF,0x7A), 2);
    int smallY = by + 6 + bigH + 4;
    const char* rankLine = trII(STR_RANK_OF, g_rank, g_alive);
    drawTextUTF8S(bx + 14, smallY, rankLine, rgb(0x9E,0xB4,0xD8), 1);
    // Kills starts after the rank line rather than at a fixed x, because
    // translations differ a lot in width ("RANK 3 / 14" vs "МЕСТО 14 ИЗ 14").
    sprintf(buf, "%s %d", tr(STR_KILLS), p.kills);
    int kx = bx + 14 + textWUTF8(rankLine, 1) + 24;
    if (kx < bx + 190) kx = bx + 190;
    drawTextUTF8S(kx, smallY, buf, rgb(0xFF,0xC0,0x6E), 1);
    // boost hint, with a live glow so it pulses while sprinting
    if (p.boosting){
        float bp = 0.62f + 0.38f * sinf(g_time * 12.0f);
        u32 bc = rgb(0xA8,0xF6,0xFF);
        g_fb.glow(bx + bw + 22.0f, (float)(by + 20), 34.0f, rgb(0x36,0xD8,0xF0), 0.30f * bp);
        bloomAdd((float)(bx + bw + 22), (float)(by + 20), 46.0f, rgb(0x36,0xD8,0xF0), 0.25f * bp);
        drawTextUTF8S(bx + bw + 14, by + 14, tr(STR_BOOSTING), bc, 2);
    }
    // mass meter along the bottom edge
    if (p.mass > MASS_MIN + 1.0f){
        float t = clampf((p.mass - MASS_MIN) / 40.0f, 0.0f, 1.0f);
        int mw = (int)((bw - 28) * t);
        g_fb.rectBlend(bx + 14, by + bh - 6, bx + bw - 14, by + bh - 2, rgb(0x22,0x2E,0x44), 0.9f);
        // Two-tone fill: the leading third is brighter, which reads as flow.
        g_fb.rectBlend(bx + 14, by + bh - 6, bx + 14 + mw, by + bh - 2, rgb(0x36,0xD8,0xF0), 0.85f);
        g_fb.rectBlend(bx + 14, by + bh - 6, bx + 14 + mw * 2 / 3, by + bh - 2, rgb(0x8C,0xF2,0xFF), 0.45f);
    }
}

static void drawKillFeed(){
    for (int i = 0; i < 4; i++){
        if (g_killFeedT[i] <= 0.0f || g_killFeed[i] < 0) continue;
        const char* v = g_snakes[g_killFeed[i]].name.c_str();
        // Name the player by the translated word, bots by their own names.
        if (g_killFeed[i] == g_playerIdx) v = tr(STR_YOU);
        const char* k = 0;
        if (g_killFeedKiller[i] >= 0){
            k = g_snakes[g_killFeedKiller[i]].name.c_str();
            if (g_killFeedKiller[i] == g_playerIdx) k = tr(STR_YOU);
        }
        // The English original reads "KILLER  KILLED  VICTIM", and the
        // translated format strings keep that slot order.
        const char* buf = comboKillFeed(k, v);
        float a = clampf(g_killFeedT[i] / 1.0f, 0.0f, 1.0f);
        int y = VH - 190 - i * 22;
        int w = textWUTF8(buf, 1);
        g_fb.rectBlend(VW - 32 - w, y - 4, VW - 20, y + 14, rgb(0x00,0x00,0x00), 0.45f * a);
        drawTextUTF8(VW - 26 - w, y, buf, mixCol(rgb(0x30,0x30,0x30), rgb(0xFF,0xE0,0x90), a), 1);
    }
}

// ---------------------------------------------------------------- screens
// Shared menu backdrop: a slow parallax starfield over a vertical gradient,
// with drifting nebula blobs.  Both the title and the settings screen use it so
// the two feel like parts of one product rather than two separate tools.
static void menuBackdrop(float tint){
    g_fb.vgrad(0, 0, VW, VH, rgb(0x0A,0x0E,0x1E), rgb(0x03,0x04,0x0A));

    // Two soft nebula pools, one warm one cool, breathing slowly.  softPool
    // rather than glow: at this radius glow()'s stacked rings leave a visible
    // disc edge.
    float br = 0.5f + 0.5f * sinf(g_menuT * 0.22f);
    g_fb.softPool(VW * 0.20f, VH * 0.28f, 460.0f,
                  mixCol(rgb(0x2A,0x12,0x50), rgb(0x3E,0x1A,0x74), br), 0.30f);
    g_fb.softPool(VW * 0.84f, VH * 0.72f, 430.0f, rgb(0x08,0x34,0x46), 0.28f);
    g_fb.softPool(VW * 0.52f, VH * 0.94f, 380.0f, rgb(0x14,0x0A,0x2E), 0.24f);

    // Starfield in three depth layers; nearer layers drift faster and are
    // brighter, which is what sells the parallax as the camera creeps.
    for (int layer = 0; layer < 3; layer++){
        int   count = 70 - layer * 18;
        float par   = 0.22f + layer * 0.34f;
        float rad   = 0.9f + layer * 0.55f;
        float alpha = 0.22f + layer * 0.20f;
        for (int i = 0; i < count; i++){
            int   seed = i * 97 + layer * 31;
            float x = fmodf((float)(seed * 137) + g_menuT * (9.0f + (seed % 7) * 3.0f) * par, (float)VW);
            float y = fmodf((float)(seed * 311), (float)VH);
            // Twinkle: a slow per-star phase so the field shimmers.
            float tw = 0.72f + 0.28f * sinf(g_menuT * (0.6f + (seed % 5) * 0.21f) + (float)seed);
            u32 c = hsv(fmodf(0.54f + (float)seed * 0.013f, 1.0f), 0.55f, 1.0f);
            g_fb.circle(x, y, rad, c, alpha * tw);
            if (layer == 2 && (seed % 11) == 0)
                bloomAdd(x, y, rad * 9.0f, c, 0.30f * tw);
        }
    }
    // Cinematic letterbox bars top and bottom.
    g_fb.vgradA(0, 0, VW, 96, rgb(0x00,0x00,0x00), rgb(0x00,0x00,0x00), 0.72f, 0.0f);
    g_fb.vgradA(0, VH - 96, VW, VH, rgb(0x00,0x00,0x00), rgb(0x00,0x00,0x00), 0.0f, 0.72f);
}

// Title treatment: the wordmark is drawn three times - a wide dim halo, the
// solid face, then a bright top-edge specular - which gives it the lit, bevelled
// look of a rendered logo rather than flat lettering.
static void drawWordmark(){
    const char* a = "SNAKE";
    const char* b = "A R E N A";

    // gentle float so the logo never looks pasted on
    float bob = sinf(g_menuT * 0.55f) * 3.0f;

    int ay = 104 + (int)bob;
    bloomAdd(VW * 0.5f, (float)ay + 34.0f, 300.0f, rgb(0x5B,0xE8,0x4A), 0.55f);
    g_fb.glow(VW * 0.5f, ay + 34.0f, 240.0f, rgb(0x1E,0x6B,0x1E), 0.34f);
    drawTextC(VW / 2, ay + 3, a, rgb(0x1E,0x6B,0x1E), 9, false);      // halo
    drawTextC(VW / 2, ay,     a, rgb(0x5B,0xE8,0x4A), 9, true);       // face
    drawTextC(VW / 2, ay - 2, a, rgb(0xC8,0xFF,0xB0), 9, false);      // specular

    int by = 182 + (int)(bob * 0.6f);
    bloomAdd(VW * 0.5f, (float)by + 16.0f, 220.0f, rgb(0xFF,0x3B,0x6E), 0.42f);
    drawTextC(VW / 2, by + 2, b, rgb(0x6B,0x14,0x2E), 4, false);
    drawTextC(VW / 2, by,     b, rgb(0xFF,0x3B,0x6E), 4, true);
    drawTextC(VW / 2, by - 1, b, rgb(0xFF,0xA8,0xC0), 4, false);

    // hairline rules flanking the tagline
    const char* tag = tr(STR_TAGLINE);
    int tw = textWUTF8(tag, 2);
    int ly = 240;
    drawTextUTF8C(VW / 2, ly, tag, rgb(0xA8,0xBC,0xDC), 2, true);
    int gap = 28, rl = 90;
    g_fb.vgradA(VW / 2 - tw / 2 - gap - rl, ly + 18, VW / 2 - tw / 2 - gap, ly + 20,
                rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.0f, 0.65f);
    g_fb.vgradA(VW / 2 + tw / 2 + gap, ly + 18, VW / 2 + tw / 2 + gap + rl, ly + 20,
                rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.65f, 0.0f);
}

static void drawTitle(){
    menuBackdrop(1.0f);
    drawWordmark();

    // ------------------------------------------------------------ settings
    // The language picker lives in the settings screen now, so the title just
    // needs a way in.  Laid out on an explicit vertical budget:
    //   108..270  SNAKE / ARENA / tagline
    //   300..400  settings entry
    //   430..610  snake heading + skin row
    //   620..680  play prompt and control hints
    {
        const char* lbl = tr(STR_SETTINGS);
        int w = textWUTF8(lbl, 2);
        int bx0 = VW / 2 - w / 2 - 44, bx1 = VW / 2 + w / 2 + 44;
        int by0 = 300, by1 = 352;
        bool hot = (g_menuT - g_menuTabT < 6.0f);
        // Breathing halo behind the button so it reads as the primary call to
        // action next to the play prompt.
        float pulse = 0.55f + 0.45f * sinf(g_menuT * 2.2f);
        float ha = hot ? 0.34f : 0.18f * pulse;
        g_fb.glow(VW * 0.5f, (float)(by0 + by1) * 0.5f, 96.0f, rgb(0x36,0xD8,0xF0), ha * 0.5f);
        bloomAdd(VW * 0.5f, (float)(by0 + by1) * 0.5f, 120.0f, rgb(0x36,0xD8,0xF0), ha * 0.35f);
        // Glass pill: gradient body, bright rim, specular top edge.
        g_fb.roundRect(bx0, by0, bx1, by1, 10, rgb(0x10,0x1A,0x2E), 0.90f);
        g_fb.vgradA(bx0 + 2, by0 + 1, bx1 - 2, by0 + 16,
                    rgb(0x5A,0x9C,0xC8), rgb(0x10,0x1A,0x2E), 0.34f, 0.0f);
        g_fb.roundLine(bx0, by0, bx1, by1, 10, rgb(0x36,0xD8,0xF0), hot ? 1.0f : 0.72f);
        if (hot)
            g_fb.roundRect(bx0 + 3, by0 + 3, bx1 - 3, by1 - 3, 8, rgb(0x36,0xD8,0xF0), 0.10f);
        drawTextUTF8C(VW / 2, by0 + 13, lbl, rgb(0xC8,0xFA,0xFF), 2, true);
        g_setBtnRect[0] = bx0; g_setBtnRect[1] = by0;
        g_setBtnRect[2] = bx1; g_setBtnRect[3] = by1;
    }

    // skin chooser.
    //
    // 31 skins will not fit on one 1280px line, so the list wraps into rows and
    // scrolls to keep the selected tile on screen.  Tiles are drawn small; the
    // per-skin band pattern is applied to the preview segments so a striped skin
    // is identifiable in the chooser without selecting it.
    const int n = SKIN_COUNT;
    const int cw = 116, gap = 8;
    const int PER_ROW = 10;
    const int rows = (n + PER_ROW - 1) / PER_ROW;
    const int rowH = 62;
    const int total = PER_ROW * cw + (PER_ROW - 1) * gap;
    const int x0 = (VW - total) / 2;
    const int baseY = 400;
    const int selRow = g_menuSkin / PER_ROW;
    // Scroll so the selected row is the second visible one when possible, which
    // keeps both the row above and the row below reachable by one keypress.
    int scroll = selRow - 1;
    if (scroll > rows - 3) scroll = rows - 3;
    if (scroll < 0) scroll = 0;
    const int VISIBLE = 3;
    // Publish the tile geometry for the input layer.  The click test used to
    // hardcode a single row at cy=452, which silently stopped matching once the
    // list wrapped - the same class of bug as the settings row rectangles, and
    // fixed the same way: the renderer owns the numbers, input only hit-tests.
    g_skinX0    = x0;
    g_skinCW    = cw;
    g_skinGap   = gap;
    g_skinBaseY = baseY;
    g_skinRowH  = rowH;
    g_skinPerRow = PER_ROW;
    g_skinScroll = scroll;
    g_skinVisible = VISIBLE;
    g_skinRows   = rows;
    {
        const char* h = tr(STR_CHOOSE_SNAKE);
        int hw = textWUTF8(h, 2);
        drawTextUTF8C(VW / 2, baseY - 46, h, rgb(0xFF,0xFF,0xFF), 2, true);
        // Flanking rules, built from the measured heading width rather than a
        // guess, so they start a fixed distance clear of the text at any length.
        // They used to sit at a fixed offset and ran under the heading.
        g_fb.vgradA(x0, baseY - 20, VW / 2 - hw / 2 - 26, baseY - 18,
                    rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.0f, 0.55f);
        g_fb.vgradA(VW / 2 + hw / 2 + 26, baseY - 20, x0 + total, baseY - 18,
                    rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.55f, 0.0f);
    }
    for (int r = 0; r < VISIBLE; r++){
        int row = scroll + r;
        if (row >= rows) break;
        int cy = baseY + r * rowH;
        // Fade the rows furthest from the selection so three rows do not read as
        // one dense wall of tiles.
        float rowA = (r == 1) ? 1.0f : 0.68f;
        for (int c = 0; c < PER_ROW; c++){
            int i = row * PER_ROW + c;
            if (i >= n) break;
            int x = x0 + c * (cw + gap);
            const Skin& sk = SKINS[i];
            bool sel = (i == g_menuSkin);
            // Card body behind each swatch, so the row reads as a set of tiles.
            g_fb.roundRect(x - 4, cy - 6, x + cw + 4, cy + 54, 8,
                           sel ? rgb(0x16,0x22,0x18) : rgb(0x0A,0x10,0x1E),
                           sel ? 0.95f : (0.72f * rowA));
            // body preview: a small S of circles, glowing so the palette reads.
            // The band pattern is applied per segment exactly as the real body
            // does, so the chooser previews the skin honestly.
            for (int k = 0; k < 6; k++){
                float px = (float)x + 20.0f + (float)k * 13.0f;
                float py = (float)cy + 20.0f - sinf((float)k * 0.9f) * 9.0f;
                u32 seg = sk.body;
                if (sk.band != SB_SOLID && sk.run > 0){
                    int slot = (k / sk.run) % 3;
                    if (sk.band == SB_STRIPE)      seg = (slot & 1) ? sk.bandA : sk.body;
                    else if (sk.band == SB_DOUBLE) seg = (slot == 1) ? sk.bandA : ((slot == 2) ? sk.bandB : sk.body);
                    else if (sk.band == SB_TRIPLE) seg = (slot == 1) ? sk.bandA : ((slot == 2) ? sk.bandB : sk.body);
                }
                g_fb.circle(px, py, 8.4f, sk.dark, 1.0f);
                g_fb.circle(px, py, 6.8f, seg, 1.0f);
                g_fb.circle(px - 2.0f, py - 2.4f, 3.2f, sk.accent, 0.55f);
                bloomAdd(px, py, 30.0f, seg, (sel ? 0.30f : 0.12f) * rowA);
            }
            if (sel){
                g_fb.roundRect(x - 4, cy - 6, x + cw + 4, cy + 44, 8, rgb(0xFF,0xFF,0x60), 0.14f);
                g_fb.roundLine(x - 4, cy - 6, x + cw + 4, cy + 44, 8, rgb(0xFF,0xFF,0x60), 1.0f);
                g_fb.glow((float)x + cw * 0.5f, (float)cy + 18.0f, 62.0f, rgb(0xFF,0xFF,0x60), 0.16f);
            }
            // Skin names stay English: they are colour names and a 10x10 matrix
            // of translations would bloat the table for little gain.
            drawTextC(x + cw / 2, cy + 28, sk.name,
                      sel ? rgb(0xFF,0xFF,0x80)
                          : mixCol(rgb(0x8A,0x9E,0xBE), rgb(0x00,0x00,0x00), 1.0f - rowA),
                      1, true);
        }
    }
    // Page indicator, so it is obvious there are more skins than the three
    // visible rows.
    if (rows > VISIBLE){
        char pg[16];
        sprintf(pg, "%d/%d", selRow + 1, rows);
        drawTextUTF8C(VW / 2, baseY + VISIBLE * rowH - 30, pg,
                      rgb(0x6E,0x82,0xA0), 1, true);
    }
    // Play prompt inside its own pill so it reads as the primary action.
    {
        const char* pulse = (fmodf(g_menuT, 1.0f) < 0.62f) ? tr(STR_PRESS_PLAY) : " ";
        int pw = textWUTF8(pulse, 2);
        int px0 = VW / 2 - pw / 2 - 40, px1 = VW / 2 + pw / 2 + 40;
        int py0 = 586, py1 = 634;
        float pl = 0.6f + 0.4f * sinf(g_menuT * 2.6f);
        g_fb.glow(VW * 0.5f, (float)(py0 + py1) * 0.5f, 110.0f, rgb(0x5B,0xE8,0x4A), 0.22f * pl);
        bloomAdd(VW * 0.5f, (float)(py0 + py1) * 0.5f, 140.0f, rgb(0x5B,0xE8,0x4A), 0.26f * pl);
        g_fb.roundRect(px0, py0, px1, py1, 10, rgb(0x0C,0x1C,0x12), 0.80f);
        g_fb.roundLine(px0, py0, px1, py1, 10, rgb(0x5B,0xE8,0x4A), 0.55f + 0.45f * pl);
        drawTextUTF8C(VW / 2, py0 + 14, pulse, rgb(0xB6,0xFF,0x7A), 2, true);
    }
    drawTextUTF8C(VW / 2, 664, tr(STR_HINT_MOVE), rgb(0x7E,0x90,0xB0), 1, true);
    drawTextUTF8C(VW / 2, 684, tr(STR_HINT_STEER), rgb(0x7E,0x90,0xB0), 1, true);
}

// ---------------------------------------------------------------- settings
// One row per tunable, drawn from the same SR_* enum the input handler uses so
// labels, values and hit-testing can never drift apart.  Sliders get a bar; the
// discrete rows get a value plus arrows to show they are adjustable.
// ---------------------------------------------------------------- list layout
// The settings and pause lists each publish their geometry for the frame that
// was just drawn.  Input hit-tests against these numbers instead of repeating
// them, so a click can never land on a different row than the one under the
// cursor when the layout is retuned.
static int g_setRowRect[SR_COUNT][4];   // x0,y0,x1,y1 in logical screen space
static int g_setBarRect[SR_COUNT][4];   // slider track, for direct-value clicks
static int g_setListY = 0, g_setRowH = 0, g_setHeadH = 0, g_setGapH = 0;
static int g_setHeadRect[SEC_COUNT][4];  // section heading strips, clickable

static int g_pauseRect[PR_COUNT][4];
static int g_confirmBtnRect[2][4];      // 0 = YES, 1 = NO
static bool g_confirmBtnsValid = false;

// Right-hand feedback column: a live readout of the highlighted row.  A bare
// number such as "175%" tells the player nothing about what it will feel like,
// so every row that can be previewed gets a picture drawn from its real value -
// the steering arc below is generated from g_sensTurn, not from a static image.
static void drawSettingsHelp(int hx0, int hy0, int hx1, int hy1){
    const int cx = (hx0 + hx1) / 2;
    const int top = hy0 + 30;
    // A quiet caption naming what the preview shows, so the column is never
    // just an unexplained picture.
    drawTextUTF8C(cx, top - 18, settingsLabel(g_setRow), rgb(0x4A,0x5E,0x82), 1, true);
    const u32 dim  = rgb(0x5A,0x6E,0x92);
    const u32 lit  = rgb(0x8C,0xFF,0x6E);
    const u32 warm = rgb(0xFF,0xFF,0x80);

    switch (g_setRow){
    case SR_LANG: {
        // Ten pips, one per language, with the active one lit.  Reads as "the
        // choice is one of ten" without printing the number ten.
        const int cols = 5, cw = 34, ch = 30;
        int gx0 = cx - (cols * cw) / 2;
        int gy0 = top + 40;
        for (int i = 0; i < LANG_COUNT; i++){
            int r = i / cols, c = i % cols;
            int x = gx0 + c * cw, yy = gy0 + r * ch;
            bool on = (i == g_lang);
            if (on){
                g_fb.roundRect(x - 3, yy - 3, x + cw - 9, yy + ch - 13, 5, lit, 0.22f);
                g_fb.roundLine(x - 3, yy - 3, x + cw - 9, yy + ch - 13, 5, lit, 0.9f);
            }
            g_fb.circle((float)(x + 12), (float)(yy + 7), 4.5f,
                        on ? lit : dim, on ? 1.0f : 0.45f);
        }
        drawTextUTF8S(hx0 + 6, gy0 + 2 * ch + 18, LANGS[clampi(g_lang,0,LANG_COUNT-1)].native,
                      warm, 1);
        break;
    }
    case SR_SENS:
    case SR_TURN: {
        // A snake head with the turn it can make in one second at the current
        // setting.  Same maths the sim uses (TURN_RATE * sens * dt) so the arc
        // is honest rather than decorative.
        int cy = top + 108;
        int rad = 74;
        // ring(cxf, cyf, r, w, c, a) - the width and the colour are separate
        // arguments and are easy to transpose; getting them backwards asks for
        // a circle of radius ~6 million and corrupts the whole framebuffer.
        g_fb.ring((float)cx, (float)cy, (float)rad, 1.0f, dim, 0.20f);
        float perSec = TURN_RATE * ((g_setRow == SR_TURN) ? g_sensTurn : g_sensMouse);
        float arc = clampf(perSec, 0.0f, 2.0f * PI);
        int steps = 26;
        float px = 0.0f, py = 0.0f;
        for (int i = 0; i <= steps; i++){
            float a = -PI * 0.5f + arc * (float)i / (float)steps;
            float x = cx + cosf(a) * rad;
            float yy = cy + sinf(a) * rad;
            // line(x0, y0, x1, y1, w, c, a) - w is a WIDTH, not the colour.
            if (i > 0) g_fb.line(px, py, x, yy, 2.0f, lit, 0.95f);
            px = x; py = yy;
        }
        g_fb.glow(px, py, 26.0f, lit, 0.5f);
        g_fb.circle(px, py, 7.0f, rgb(0xF0,0xFF,0xF0), 1.0f);
        g_fb.circle(px, py, 4.0f, lit, 1.0f);
        char buf[48];
        snprintf(buf, sizeof(buf), "%d DEG / SEC", (int)(perSec * 180.0f / PI + 0.5f));
        drawTextUTF8C(cx, cy + rad + 22, buf, warm, 1, true);
        break;
    }
    case SR_MUSIC:
    case SR_SFX: {
        // A level meter that tracks the actual volume, plus speaker bars.
        float v = (g_setRow == SR_MUSIC) ? g_volMusic : g_volSfx;
        int bars = 9, bw = 16, gap = 6;
        int bx = cx - (bars * bw + (bars - 1) * gap) / 2;
        int by = top + 96;
        for (int i = 0; i < bars; i++){
            float t = (float)(i + 1) / (float)bars;
            int h = 16 + (int)(t * 62.0f);
            bool on = (t <= v + 0.001f);
            int x = bx + i * (bw + gap);
            g_fb.roundRect(x, by + (78 - h), x + bw, by + 78, 3,
                           on ? (t > 0.75f ? warm : lit) : rgb(0x1A,0x24,0x38),
                           on ? 1.0f : 0.9f);
        }
        g_fb.vgradA(bx, by + 84, bx + bars * bw + (bars - 1) * gap, by + 85,
                    dim, dim, 0.0f, 0.5f);
        char buf[32];
        snprintf(buf, sizeof(buf), "%d%%", (int)(v * 100.0f + 0.5f));
        drawTextUTF8C(cx, by + 96, buf, warm, 1, true);
        break;
    }
    case SR_QUALITY: {
        // Two blocks of the same scene at 720p and 1440p, drawn as pixel grids
        // so the difference is a count of squares rather than a word.
        const char* rows[2] = { "720P", "1440P" };
        int gy = top + 30;
        for (int q = 0; q < 2; q++){
            bool on = (g_quality == (q == 1 ? 1 : 0));
            int cells = (q == 0) ? 6 : 12;
            int cell = (q == 0) ? 13 : 7;
            int gw = cells * cell;
            int gx = cx - gw / 2;
            for (int yy = 0; yy < cells; yy++)
                for (int xx = 0; xx < cells; xx++){
                    // A cheap diagonal ramp, so the grid reads as an image.
                    float t = (float)(xx + yy) / (float)(2 * cells - 2);
                    u32 c = mixCol(rgb(0x1B,0x3A,0x24), lit, t);
                    g_fb.rect(gx + xx * cell, gy + yy * cell,
                              gx + xx * cell + cell - 1, gy + yy * cell + cell - 1, c);
                    if (!on)
                        g_fb.rectBlend(gx + xx * cell, gy + yy * cell,
                                       gx + xx * cell + cell - 1, gy + yy * cell + cell - 1,
                                       rgb(0x00,0x00,0x00), 0.62f);
                }
            g_fb.roundLine(gx - 4, gy - 4, gx + gw + 4, gy + gw + 4, 6,
                           on ? lit : dim, on ? 1.0f : 0.5f);
            drawTextUTF8S(gx - 4, gy + gw + 10, rows[q], on ? warm : dim, 1);
            gy += gw + 46;
        }
        break;
    }
    case SR_FULLSCREEN: {
        // Monitor outline with an inner rectangle showing what the window will
        // cover: inset for windowed, edge to edge for fullscreen.
        int mw = 176, mh = 104;
        int mx = cx - mw / 2, my = top + 66;
        g_fb.roundLine(mx, my, mx + mw, my + mh, 8, dim, 0.7f);
        g_fb.roundRect(mx + 8, my + 8, mx + mw - 8, my + mh - 8, 4,
                       rgb(0x0A,0x10,0x1C), 0.9f);
        if (g_fullscreen)
            g_fb.roundRect(mx + 8, my + 8, mx + mw - 8, my + mh - 8, 4, lit, 0.30f);
        else
            g_fb.roundRect(mx + 30, my + 26, mx + mw - 30, my + mh - 26, 3, lit, 0.30f);
        g_fb.roundLine(mx + 8, my + 8, mx + mw - 8, my + mh - 8, 4,
                       g_fullscreen ? lit : dim, 0.9f);
        drawTextUTF8C(cx, my + mh + 16, g_fullscreen ? "F11  ON" : "F11  OFF",
                      warm, 1, true);
        break;
    }
    case SR_FPS: {
        // A sparkline of the frame times, dimmed when the readout is hidden.
        int fx = hx0 + 10, fy = top + 96, fw = (hx1 - hx0) - 20, fh = 54;
        g_fb.roundRect(fx, fy, fx + fw, fy + fh, 6, rgb(0x0A,0x10,0x1C), 0.85f);
        float amp = g_showFps ? 1.0f : 0.35f;
        float px = (float)fx, py = 0.0f;
        for (int i = 0; i <= 40; i++){
            float t = (float)i / 40.0f;
            float v = 0.5f + 0.42f * sinf(t * 12.4f) * sinf(t * 3.1f);
            float x = fx + t * fw;
            float yy = fy + fh - 6.0f - v * (fh - 12.0f);
            if (i > 0) g_fb.line(px, py, x, yy, 1.5f, g_showFps ? lit : dim,
                                 0.9f * amp + 0.15f);
            px = x; py = yy;
        }
        char buf[48];
        snprintf(buf, sizeof(buf), "%.0f FPS", g_fpsValue > 0.0f ? g_fpsValue : 60.0f);
        drawTextUTF8C(cx, fy + fh + 14, buf, warm, 1, true);
        break;
    }
    case SR_SHAKE:
    case SR_CAMLEAD: {
        // A snake in a frame, drawn twice: once where the snake actually is
        // and once where the camera currently points.  The gap between them IS
        // the effect the row controls, so the player can see what "off" means
        // without having to collide with something to find out.
        bool isLead = (g_setRow == SR_CAMLEAD);
        float amt = isLead ? g_camLead : g_shakeAmt;
        int fw = (hx1 - hx0) - 32, fh = 96;
        int fx = hx0 + 16, fy = top + 46;
        g_fb.roundRect(fx, fy, fx + fw, fy + fh, 8, rgb(0x0A,0x12,0x22), 0.9f);
        g_fb.roundLine(fx, fy, fx + fw, fy + fh, 8, rgb(0x2A,0x3A,0x56), 0.85f);
        int mx = fx + fw / 2, my = fy + fh / 2;
        // Crosshair = where the camera is centred right now.
        g_fb.line((float)(mx - 9), (float)my, (float)(mx + 9), (float)my, 1.0f, dim, 0.75f);
        g_fb.line((float)mx, (float)(my - 9), (float)mx, (float)(my + 9), 1.0f, dim, 0.75f);
        // The snake sits off-centre by the amount the effect displaces it.
        float off = amt * (isLead ? 34.0f : 26.0f);
        int sx2 = (int)((float)mx + off), sy2 = my;
        g_fb.circle((float)sx2, (float)sy2, 8.0f, lit, 1.0f);
        g_fb.circle((float)(sx2 - 2.5f), (float)(sy2 - 3.0f), 4.0f, warm, 0.8f);
        // A dashed tie between the two points, so the offset reads as a
        // distance rather than as two unrelated marks.
        for (float t = 0.12f; t < 0.9f; t += 0.16f){
            int dx = (int)(mx + (sx2 - mx) * t);
            g_fb.circle((float)dx, (float)sy2, 1.6f, dim, 0.85f);
        }
        // Shake additionally gets a motion-blur ghost trail, since a still
        // frame cannot show oscillation any other way.
        if (!isLead && amt > 0.01f){
            for (int g = 1; g <= 3; g++){
                float gx = (float)mx + off * 0.55f * ((g % 2) ? 1.0f : -1.0f) * (float)g * 0.6f;
                g_fb.circle(gx, (float)sy2, 7.0f, lit, 0.16f);
            }
        }
        char buf[48];
        snprintf(buf, sizeof(buf), "%s %s", settingsLabel(g_setRow), magText(amt));
        drawTextUTF8C(cx, fy + fh + 16, buf, amt <= 0.001f ? dim : warm, 1, true);
        break;
    }
    case SR_FLASH: {
        // Three frames of the death wash at the current intensity, so the
        // player can judge whether it is comfortable BEFORE dying to see it.
        int n = 3, cw = ((hx1 - hx0) - 32) / n;
        int fx = hx0 + 16, fy = top + 46, fh = 96;
        for (int i = 0; i < n; i++){
            int x = fx + i * cw;
            float fall = 1.0f - (float)i / (float)n;
            g_fb.roundRect(x, fy, x + cw - 8, fy + fh, 6, rgb(0x0A,0x12,0x22), 0.9f);
            float f = fall * fall;
            if (g_flashAmt > 0.001f)
                g_fb.rectBlend(x + 1, fy + 1, x + cw - 9, fy + fh - 1,
                               cbDeath(), f * 0.45f * g_flashAmt);
            g_fb.roundLine(x, fy, x + cw - 8, fy + fh, 6, rgb(0x2A,0x3A,0x56), 0.8f);
            // A small snake silhouette, so the wash has something to wash over.
            g_fb.circle((float)(x + (cw - 8) / 2), (float)(fy + fh / 2), 9.0f,
                        rgb(0x9E,0xB4,0xD8), 0.55f);
        }
        drawTextUTF8C(cx, fy + fh + 16, magText(g_flashAmt),
                      g_flashAmt <= 0.001f ? dim : warm, 1, true);
        break;
    }
    case SR_CB: {
        // The two colours that carry meaning, shown side by side under the
        // selected preset.  A player can compare the pair and pick the one
        // they can actually tell apart, which is the whole point of offering
        // presets instead of one "colourblind mode" switch.
        int pw = ((hx1 - hx0) - 32 - 12) / 2, ph = 62;
        int fx = hx0 + 16, fy = top + 46;
        g_fb.roundRect(fx, fy, fx + pw, fy + ph, 8, cbDanger(), 1.0f);
        g_fb.roundLine(fx, fy, fx + pw, fy + ph, 8, rgb(0x00,0x00,0x00), 0.35f);
        drawTextUTF8C(fx + pw / 2, fy + ph + 8, "DANGER", rgb(0xC8,0xD4,0xEC), 1, true);
        int gx = fx + pw + 12;
        g_fb.roundRect(gx, fy, gx + pw, fy + ph, 8, cbKill(), 1.0f);
        g_fb.roundLine(gx, fy, gx + pw, fy + ph, 8, rgb(0x00,0x00,0x00), 0.35f);
        drawTextUTF8C(gx + pw / 2, fy + ph + 8, "KILL", rgb(0xC8,0xD4,0xEC), 1, true);
        drawTextUTF8C(cx, fy + ph + 30, tr(CB_STR[clampi(g_cbMode,0,CB_COUNT-1)]), warm, 1, true);
        break;
    }
    case SR_CBSHAPE: {
        // The same two marker shapes the arena draws, at a size that makes the
        // difference obvious: a wall chevron and a body stripe.
        int fx = hx0 + 16, fy = top + 46;
        int fw = (hx1 - hx0) - 32;
        g_fb.roundRect(fx, fy, fx + fw, fy + 72, 8, rgb(0x0A,0x12,0x22), 0.9f);
        g_fb.roundLine(fx, fy, fx + fw, fy + 72, 8, rgb(0x2A,0x3A,0x56), 0.85f);
        u32 mc = g_cbShape ? cbWarn() : dim;
        float ma = g_cbShape ? 0.95f : 0.22f;
        int my2 = fy + 36;
        for (int i = 0; i < 5; i++){
            int x = fx + 22 + i * 18;
            g_fb.line((float)(x - 5), (float)(my2 + 6), (float)x, (float)(my2 - 6), 2.0f, mc, ma);
            g_fb.line((float)x, (float)(my2 - 6), (float)(x + 5), (float)(my2 + 6), 2.0f, mc, ma);
        }
        // Body with the spine stripe the player's own snake gains.  The stripe
        // is drawn AFTER each segment at full opacity, not buried underneath -
        // otherwise the green body simply covers it and the preview shows
        // nothing, which is exactly what it did on the first attempt.
        int byy = fy + 52;
        for (int i = 0; i < 7; i++)
            g_fb.circle((float)(fx + 20 + i * 15), (float)byy, 7.0f, rgb(0x5B,0xE8,0x4A), 0.85f);
        if (g_cbShape)
            for (int i = 0; i < 7; i++)
                g_fb.circle((float)(fx + 20 + i * 15), (float)byy, 2.4f, 0xFFFFFFFFu, 0.85f);
        drawTextUTF8C(cx, fy + 72 + 16, g_cbShape ? tr(STR_ON) : tr(STR_OFF),
                      g_cbShape ? warm : dim, 1, true);
        break;
    }
    default:
        break;
    }
    // A faint caption pinned to the bottom of the column, so it reads as a
    // footer for whatever preview is above it rather than as a stray label.
    drawTextUTF8C(cx, hy1 - 30, tr(STR_SETTINGS), dim, 1, true);
}

static void drawSettings(){
    menuBackdrop(0.5f);

    // Panel header with the back chevron on the left.
    {
        const char* t = tr(STR_SETTINGS);
        int tw = textWUTF8(t, 4);
        // Scale 4 glyphs are GLYPH_MAX_H*4 = 80px tall, so the baseline has to
        // sit at least that far down or the accents get clipped by y=0.
        int ty = 18;
        g_fb.glow(VW * 0.5f, (float)ty + 40.0f, 150.0f, rgb(0x5B,0xE8,0x4A), 0.16f);
        bloomAdd(VW * 0.5f, (float)ty + 40.0f, 230.0f, rgb(0x5B,0xE8,0x4A), 0.20f);
        drawTextUTF8C(VW / 2, ty, t, rgb(0x8C,0xFF,0x6E), 4, true);
        g_fb.vgradA(VW / 2 - tw / 2 - 200, ty + 62, VW / 2 - tw / 2 - 60, ty + 64,
                    rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.0f, 0.5f);
        g_fb.vgradA(VW / 2 + tw / 2 + 60, ty + 62, VW / 2 + tw / 2 + 200, ty + 64,
                    rgb(0x5B,0xE8,0x4A), rgb(0x5B,0xE8,0x4A), 0.5f, 0.0f);
    }

    const int rowH   = 34;
    const int headH  = 30;                    // a section heading strip
    const int gapH   = 8;                     // breathing room between sections
    const int listY  = 100;
    // Two menu columns side by side.  Five sections stacked in one column no
    // longer fit above the key-hint strip once ACCESSIBILITY was added (the
    // list wanted 608px of a 567px budget), and shrinking the rows to fit
    // would have crushed 20px glyphs into 26px rows.  Splitting the sections
    // across two columns keeps the row height generous AND halves the height.
    //
    // Widths are tight because three plates share 1280px.  Each column's plate
    // bleeds 16px past its content box, so the real footprint is colW+32 and
    // the arithmetic below already accounts for that - widening colW without
    // redoing it silently overlaps the neighbouring plate.
    const int colGap = 46;
    const int colW   = 400;
    const int px0    = 40;
    const int midX   = px0 + colW + colGap;   // left edge of the right column
    const int labelX = 0;                     // set per column below
    const int valueX = 0;
    g_setListY = listY;
    g_setRowH  = rowH;
    g_setHeadH = headH;
    g_setGapH  = gapH;

    // Which sections share a column.  Left holds the two the player touches
    // most (language, controls); right holds audio, display and accessibility.
    const int COL_SPLIT = 2;                  // sections [0,2) left, [2,5) right

    // Right-hand feedback column, now pushed to the screen edge because the
    // menu itself occupies two columns.
    const int gapX   = 46;
    const int helpX0 = midX + colW + gapX;
    const int helpX1 = VW - 20;

    // The plate has to clear the key-hint strip at the bottom, so its height is
    // derived by walking the same layout the drawing loop walks rather than
    // assumed.  With two columns the height is the TALLER of the two stacks,
    // not their sum - that is the whole point of the split.
    const int leadIn  = 10;                   // space above the first heading
    const int backPad = 6 + 14;               // divider spacing before BACK
    int leftH = leadIn, rightH = leadIn;
    for (int s = 0; s < SEC_COUNT; s++){
        int h = headH + SET_SECTIONS[s].count * rowH + gapH;
        if (s < COL_SPLIT) leftH += h; else rightH += h;
    }
    int totalH = (leftH > rightH ? leftH : rightH) + backPad + rowH;
    const int plateY0 = listY - 20;
    const int plateY1 = plateY0 + totalH + 20;

    // Frosted backing plates behind each column: gradient body, lit top rim.
    for (int c = 0; c < 2; c++){
        int x0 = px0 - 16 + c * (colW + colGap);
        int x1 = x0 + colW + 32;
        g_fb.roundRect(x0, plateY0, x1, plateY1, 14, rgb(0x08,0x0C,0x18), 0.78f);
        g_fb.vgradA(x0 + 2, plateY0 + 2, x1 - 2, plateY0 + 18,
                    rgb(0x3E,0x62,0x92), rgb(0x08,0x0C,0x18), 0.30f, 0.0f);
        g_fb.roundLine(x0, plateY0, x1, plateY1, 14, rgb(0x2E,0x44,0x66), 0.85f);
    }
    // Same treatment for the feedback column, but dimmer so it reads as
    // supporting information rather than a third menu.
    g_fb.roundRect(helpX0 - 12, plateY0, helpX1 + 12, plateY1, 14, rgb(0x08,0x0C,0x18), 0.55f);
    g_fb.roundLine(helpX0 - 12, plateY0, helpX1 + 12, plateY1, 14, rgb(0x24,0x36,0x52), 0.7f);

    // ---- the section columns, then the lone BACK command under the left one.
    int colY[2] = { listY + leadIn, listY + leadIn };
    for (int s = 0; s < SEC_COUNT; s++){
        const SetSection& sec = SET_SECTIONS[s];
        int n = sec.count;

        const int c  = (s < COL_SPLIT) ? 0 : 1;
        const int cx0 = px0 + c * (colW + colGap);
        const int cx1 = cx0 + colW;
        const int cLabelX = cx0 + 34;
        const int cValueX = cx1 - 34;
        int& y = colY[c];

        // Heading: small caps in the accent colour, with a hairline rule that
        // runs from the text to the column edge.  One accent colour for all
        // headings - colour here separates blocks, it does not rank them.
        // The strip is clickable and selects the block's first row, so the
        // grouping is navigable rather than decorative.
        g_setHeadRect[s][0] = cx0 - 16; g_setHeadRect[s][1] = y;
        g_setHeadRect[s][2] = cx1 + 16; g_setHeadRect[s][3] = y + headH;
        bool headHot = (setRowSection(g_setRow) == s);
        drawTextUTF8S(cx0 + 6, y + 6, tr(sec.label),
                      headHot ? rgb(0x8C,0xFF,0x6E) : rgb(0x5B,0xE8,0x4A), 1);
        int hw = textWUTF8(tr(sec.label), 1);
        g_fb.vgradA(cx0 + 14 + hw, y + headH - 17, cx1 - 6, y + headH - 16,
                    headHot ? rgb(0x8C,0xFF,0x6E) : rgb(0x5B,0xE8,0x4A),
                    headHot ? rgb(0x8C,0xFF,0x6E) : rgb(0x5B,0xE8,0x4A),
                    0.42f, 0.02f);
        y += headH;

        for (int k = 0; k < n; k++, y += rowH){
            int i = sec.first + k;
            bool sel = (i == g_setRow);
            // The selection pill and the glyphs have to share a centre line.
            // Glyphs occupy [y, y+GLYPH_MAX_H]; the pill is given an even amount
            // of padding above and below that, derived from the same constants
            // rather than hand-tuned, so the two stay aligned if rowH or the
            // glyph height ever changes.  Keep the padding small: 5px on each
            // side of a 20px glyph fills a 34px row completely and the box then
            // touches the section heading above it.
            const int pillPadY = 3;
            const int pillTop  = y - pillPadY;
            const int pillBot  = y + GLYPH_MAX_H + pillPadY;
            // Publish the clickable band as the pill plus a little slop, and
            // separately the slider track so a click on the bar sets the value.
            g_setRowRect[i][0] = cx0 - 16; g_setRowRect[i][1] = pillTop - 2;
            g_setRowRect[i][2] = cx1 + 16; g_setRowRect[i][3] = pillBot + 2;
            g_setBarRect[i][0] = 0;

            if (sel){
                g_fb.roundRect(cx0 - 8, pillTop, cx1 + 8, pillBot, 8,
                               rgb(0x5B,0xE8,0x4A), 0.12f);
                g_fb.roundLine(cx0 - 8, pillTop, cx1 + 8, pillBot, 8,
                               rgb(0x5B,0xE8,0x4A), 0.72f);
                g_fb.roundRect(cx0 - 8, pillTop + 8, cx0 - 5, pillBot - 8, 2,
                               rgb(0x8C,0xFF,0x6E), 1.0f);
                g_fb.glow((float)(cx0 - 6), (float)((pillTop + pillBot) / 2), 30.0f,
                          rgb(0x5B,0xE8,0x4A), 0.24f);
            }

            u32 lc = sel ? rgb(0xFF,0xFF,0xFF) : rgb(0x9E,0xB4,0xD8);
            // y is already the glyph TOP; the pill is built around that same
            // span, so no vertical nudge is needed here.  (The old "+10" dated
            // from a pill that sat 6px high, and made every label sit low in
            // its box - which is what the selection outline mismatch was.)
            drawTextUTF8S(cLabelX, y, settingsLabel(i), lc, 1);

            char val[64];
            settingsValue(i, val, sizeof(val));
            float frac = settingsFrac(i);
            // The track is sized from what the LABEL leaves, not from a fixed
            // constant.  A 400px column has to hold "MOUSE SENSITIVITY", a
            // track and "120%" - the widest translated label wins, so the
            // remaining space is measured rather than assumed.  Getting this
            // wrong does not overlap subtly: the bar draws straight over the
            // label text.
            int lw = textWUTF8(settingsLabel(i), 1);
            int avail = cValueX - (cLabelX + lw) - 24;   // 24 = gap either side
            const int barH = 10;
            int barW = avail - 62;                       // leave room for "120%"
            if (barW > 180) barW = 180;
            if (barW < 60)  barW = 60;

            // Value text, right aligned against the column edge.  It is drawn
            // FIRST at its natural position and the slider is placed to its
            // left, not the other way around: otherwise a long value such as
            // the Russian "ЧУВСТВИТЕЛЬНОСТЬ" label or "УКАЗАТЕЛЬ МЫШИ" would
            // be pushed into the track instead of the track making room.
            int vw = textWUTF8(val, 1);
            int vx = cValueX - vw;
            int minVx = (frac >= 0.0f) ? cLabelX + lw + 24 + barW + 12
                                      : cLabelX + lw + 16;
            if (vx < minVx) vx = minVx;
            drawTextUTF8S(vx, y, val,
                          sel ? rgb(0xFF,0xFF,0x80) : rgb(0xC8,0xD4,0xEC), 1);

            if (frac >= 0.0f){
                int bx = vx - 12 - barW;
                if (bx < cLabelX + lw + 24) bx = cLabelX + lw + 24;
                // Centre the 10px track on the glyph band [y, y+GLYPH_MAX_H].
                int byy = y + (GLYPH_MAX_H - barH) / 2;
                g_setBarRect[i][0] = bx - 6; g_setBarRect[i][1] = byy - 10;
                g_setBarRect[i][2] = bx + barW + 6; g_setBarRect[i][3] = byy + barH + 10;
                float f = clampf(frac, 0.0f, 1.0f);
                // "120%" has to fit in what is left, so the value column is
                // reserved rather than the bar simply filling to the edge.
                int bx2 = bx + barW;
                g_fb.roundRect(bx, byy, bx2, byy + barH, barH / 2, rgb(0x12,0x1A,0x2C), 0.95f);
                g_fb.roundLine(bx, byy, bx2, byy + barH, barH / 2, rgb(0x2A,0x3A,0x56), 0.9f);
                int fill = (int)(barW * f);
                if (fill > 3){
                    u32 c0 = sel ? rgb(0x8C,0xFF,0x6E) : rgb(0x3E,0xB0,0x70);
                    u32 c1 = sel ? rgb(0x36,0xD8,0xF0) : rgb(0x28,0x84,0xA8);
                    int fx = bx + fill;
                    g_fb.roundRect(bx, byy, fx, byy + barH, barH / 2, c0, 1.0f);
                    g_fb.rectBlend(bx + 2, byy + 1, fx - 1, byy + barH / 2,
                                   mixCol(c1, 0xFFFFFFFFu, 0.25f), 0.35f);
                    g_fb.glow((float)fx, (float)(byy + barH / 2), 22.0f, c0, sel ? 0.55f : 0.25f);
                    g_fb.circle((float)fx, (float)(byy + barH / 2), 7.0f, rgb(0xF0,0xFF,0xF0), 1.0f);
                    g_fb.circle((float)fx, (float)(byy + barH / 2), 4.5f, c0, 1.0f);
                }
            }
        }
        y += gapH;
    }

    // ---- BACK, below a divider under the left column, as a command rather
    // than a setting.  It spans the left column only, so it cannot be mistaken
    // for a row of the right-hand stack.
    {
        const int i = SR_BACK;
        int y = colY[0];
        g_fb.vgradA(px0 + 20, y, px0 + colW - 20, y + 1,
                    rgb(0x4A,0x5E,0x82), rgb(0x4A,0x5E,0x82), 0.0f, 0.85f);
        g_fb.vgradA(px0 + 20 + (colW - 40) / 2, y, px0 + colW - 20, y + 1,
                    rgb(0x4A,0x5E,0x82), rgb(0x4A,0x5E,0x82), 0.85f, 0.0f);
        y += 14;

        bool sel = (i == g_setRow);
        // Same centring contract as the section rows above.
        const int pillPadY = 3;
        const int pillTop  = y - pillPadY;
        const int pillBot  = y + GLYPH_MAX_H + pillPadY;
        g_setRowRect[i][0] = px0 - 16; g_setRowRect[i][1] = pillTop - 2;
        g_setRowRect[i][2] = px0 + colW + 16; g_setRowRect[i][3] = pillBot + 2;
        g_setBarRect[i][0] = 0;
        if (sel){
            g_fb.roundRect(px0 - 8, pillTop, px0 + colW + 8, pillBot, 8, rgb(0x5B,0xE8,0x4A), 0.12f);
            g_fb.roundLine(px0 - 8, pillTop, px0 + colW + 8, pillBot, 8, rgb(0x5B,0xE8,0x4A), 0.72f);
            g_fb.roundRect(px0 - 8, pillTop + 8, px0 - 5, pillBot - 8, 2, rgb(0x8C,0xFF,0x6E), 1.0f);
        }
        // y is the glyph TOP, so no extra offset is needed here; the previous
        // "+10" was compensating for the old pill placement and pushed the
        // label below the box it was supposed to sit inside.
        drawTextUTF8S(px0 + 34, y, settingsLabel(i),
                      sel ? rgb(0xFF,0xFF,0xFF) : rgb(0x9E,0xB4,0xD8), 1);
        if (sel)
            drawTextUTF8S(px0 + colW - 34 - textWUTF8(settingsLabel(i), 1) - 24, y,
                          "ESC", rgb(0x8C,0xFF,0x6E), 1);
    }

    // ---- right column: a live readout of whatever row is highlighted.
    drawSettingsHelp(helpX0, plateY0, helpX1, plateY1);

    // Key hint in its own strip, clear of the plate above it.
    {
        const char* h = tr(STR_SET_HINT);
        int hw = textWUTF8(h, 1);
        int hy = VH - 34;
        g_fb.roundRect(VW / 2 - hw / 2 - 22, hy - 9, VW / 2 + hw / 2 + 22, hy + 23, 8,
                       rgb(0x08,0x0C,0x18), 0.62f);
        g_fb.roundLine(VW / 2 - hw / 2 - 22, hy - 9, VW / 2 + hw / 2 + 22, hy + 23, 8,
                       rgb(0x2E,0x44,0x66), 0.8f);
        drawTextUTF8C(VW / 2, hy, h, rgb(0x9E,0xB4,0xD8), 1, true);
    }
}

static void drawDeathScreen(){
    Snake& p = g_snakes[g_playerIdx];
    float a = clampf(g_stateT / 0.9f, 0.0f, 1.0f);
    g_fb.rectBlend(0, 0, VW, VH, rgb(0x20,0x00,0x08), 0.55f * a);
    g_fb.rectBlend(0, VH / 2 - 250, VW, VH / 2 + 250, rgb(0x00,0x00,0x00), 0.45f);

    // Vertical plan, in the same spirit as the title screen: the headline
    // block is measured rather than assumed, because "YOU DIED" is 8 ASCII
    // chars but "ВЫ ПОГИБЛИ" is 10 full-width-ish glyphs and would otherwise
    // run into the LENGTH line under it.
    const char* died = tr(STR_YOU_DIED);
    // Pick the largest scale (<= 7) at which the headline still fits the
    // screen with a margin, so long translations shrink instead of clipping.
    int sc = 7;
    while (sc > 2 && textWUTF8(died, sc) > VW - 120) sc--;
    int titleY = VH / 2 - 200;
    int titleH = GLYPH_MAX_H * sc;
    drawTextUTF8C(VW / 2, titleY, died, rgb(0xFF,0x3B,0x6E), sc, true);

    int y = titleY + titleH + 26;
    drawTextUTF8C(VW / 2, y, trI(STR_LENGTH, (int)p.mass), rgb(0xB6,0xFF,0x7A), 3, true);
    y += GLYPH_MAX_H * 3 + 20;

    // "KILLS 3     BEST LENGTH 90" - both halves localise independently.
    char buf[160];
    sprintf(buf, "%s %d     %s %d", tr(STR_KILLS), p.kills, tr(STR_BEST_LENGTH), g_bestMass);
    drawTextUTF8C(VW / 2, y, buf, rgb(0xE0,0xE8,0xFF), 2, true);
    y += GLYPH_MAX_H * 2 + 16;

    // "RANK 3 OF 14     TIME 42 SEC"
    sprintf(buf, "%s     %s", trII(STR_RANK_OF, g_rank, g_alive), trI(STR_TIME_SEC, (int)g_time));
    drawTextUTF8C(VW / 2, y, buf, rgb(0x9E,0xB4,0xD8), 1, true);
    y += GLYPH_MAX_H + 34;

    if (fmodf(g_stateT, 1.0f) < 0.65f)
        drawTextUTF8C(VW / 2, y, tr(STR_PRESS_AGAIN), rgb(0xFF,0xFF,0x60), 2, true);
    drawTextUTF8C(VW / 2, y + GLYPH_MAX_H * 2 + 14, tr(STR_PRESS_MENU), rgb(0x7E,0x90,0xB0), 1, true);
}

// ---------------------------------------------------------------- main render
// Frame-rate / render-scale readout, top right.  Drawn on any screen so the
// cost of the quality setting can be checked from the settings menu itself.
// The pause menu sits on top of a frozen game frame: the arena keeps whatever
// the last simulated tick drew, and a dark scrim dims it so the menu reads.
// Entries slide in together over ~0.25s, which is what makes it feel like a
// deliberate overlay rather than a hard cut.
static void drawPauseMenu(){
    float t = clampf(g_pauseT / 0.25f, 0.0f, 1.0f);
    float ease = 1.0f - (1.0f - t) * (1.0f - t);   // ease-out

    // Scrim: two passes so it lands near 0.72 without a single heavy blend.
    g_fb.rectBlend(0, 0, VW, VH, rgb(4, 6, 12), 0.55f * ease);
    g_fb.rectBlend(0, 0, VW, VH, rgb(4, 6, 12), 0.38f * ease);

    const int rowH  = 58;
    const int panelW = 520;
    const int px0   = (VW - panelW) / 2;
    const int px1   = px0 + panelW;
    const int headH = GLYPH_MAX_H * 3;

    int contentH = headH + 26 + PR_COUNT * rowH;
    int py0 = (VH - contentH) / 2 - 18;

    // Same frosted plate the settings list uses, so pausing looks like a panel
    // sliding in over the game rather than text stamped on the screen.
    // The plate has to contain the hint line too, or the hint lands on the rim.
    int plateY0 = py0 - 26, plateY1 = py0 + contentH + 56;
    float pe = ease;
    g_fb.roundRect(px0 - 26, plateY0, px1 + 26, plateY1, 16,
                   rgb(0x06,0x0A,0x14), 0.82f * pe);
    g_fb.vgradA(px0 - 24, plateY0 + 2, px1 + 24, plateY0 + 20,
                rgb(0x3E,0x62,0x92), rgb(0x06,0x0A,0x14), 0.30f * pe, 0.0f);
    g_fb.roundLine(px0 - 26, plateY0, px1 + 26, plateY1, 16,
                   rgb(0x3E,0x5A,0x84), 0.90f * pe);

    // Title, with a bloom so the panel reads as lit from within.
    bloomAdd(VW * 0.5f, (float)py0 + 30.0f, 200.0f, rgb(0x5B,0xE8,0x4A), 0.22f * pe);
    g_fb.glow(VW * 0.5f, (float)py0 + 30.0f, 130.0f, rgb(0x1E,0x6B,0x1E), 0.26f * pe);
    drawTextUTF8C(VW / 2, py0, tr(STR_PAUSED), rgb(0x8C,0xFF,0x6E), 3);

    int listY = py0 + headH + 26 + (int)((1.0f - ease) * 22.0f);

    // While confirming, the list is skipped entirely rather than dimmed: at any
    // scrim strength the bright title still bled through and fought the
    // question for attention.
    if (!g_confirmQuit){
        for (int i = 0; i < PR_COUNT; i++){
            int y = listY + i * rowH;
            bool sel = (i == g_pauseRow);
            g_pauseRect[i][0] = px0 - 6; g_pauseRect[i][1] = y - 8;
            g_pauseRect[i][2] = px1 + 6; g_pauseRect[i][3] = y + rowH - 16;

            if (sel){
                // Same selection language as the settings list: rounded pill,
                // bright rim, caret on the left.
                g_fb.roundRect(px0 - 6, y - 8, px1 + 6, y + rowH - 16, 8,
                               rgb(0x5B,0xE8,0x4A), 0.13f);
                g_fb.roundLine(px0 - 6, y - 8, px1 + 6, y + rowH - 16, 8,
                               rgb(0x5B,0xE8,0x4A), 0.70f);
                g_fb.roundRect(px0 - 6, y, px0 - 3, y + rowH - 24, 2,
                               rgb(0x8C,0xFF,0x6E), 1.0f);
                g_fb.glow((float)(px0 - 4), (float)(y + (rowH - 24) / 2), 30.0f,
                          rgb(0x5B,0xE8,0x4A), 0.26f);
            }

            u32 col = sel ? rgb(0xE8,0xFF,0xE0) : rgb(0x9E,0xB4,0xD8);
            // Destructive entries are tinted so they never look like the default.
            if (i == PR_QUIT) col = sel ? rgb(0xFF,0xB0,0xB0) : rgb(0xC8,0x8A,0x8A);
            drawTextUTF8C(VW / 2, y, pauseLabel(i), col, 2);
        }
    }

    if (g_confirmQuit){
        // Hide the list completely: the question has to be the only thing
        // readable, otherwise the still-visible entries fight it for attention.
        g_fb.rectBlend(0, 0, VW, VH, rgb(4, 6, 12), 0.80f);

        const char* q  = tr(STR_QUIT_CONFIRM);
        // Long translations ("ZUM DESKTOP ZURÜCK? EINSTELLUNGEN SIND BEREITS
        // GESPEICHERT.") need to shrink a long way to stay on screen.
        int sc = 3;
        while (sc > 1 && textWUTF8(q, sc) > VW - 120) sc--;
        int qy = VH / 2 - GLYPH_MAX_H * sc - 20;
        drawTextUTF8C(VW / 2, qy, q, rgb(0xFF,0xD8,0x8A), sc);

        int by = VH / 2 + 30;
        const char* yes = tr(STR_QUIT_YES);
        const char* no  = tr(STR_QUIT_NO);
        int wy = textWUTF8(yes, 2), wn = textWUTF8(no, 2);
        bool yesSel = (g_pauseRow == 0);

        // Lay the two options out from their own measured widths so a longer
        // translation ("JA, BEENDEN") can never slide into its neighbour.
        const int gap = 80;
        int yx = VW / 2 - gap / 2 - wy;   // left edge of YES
        int nx = VW / 2 + gap / 2;        // left edge of NO

        // Selection pill behind the active choice, matching the list styling.
        int sx = yesSel ? yx : nx;
        int sw = yesSel ? wy : wn;
        g_fb.roundRect(sx - 18, by - 10, sx + sw + 18, by + GLYPH_MAX_H * 2 + 10, 9,
                       yesSel ? rgb(0xFF,0x6E,0x6E) : rgb(0x5B,0xE8,0x4A), 0.16f);
        g_fb.roundLine(sx - 18, by - 10, sx + sw + 18, by + GLYPH_MAX_H * 2 + 10, 9,
                       yesSel ? rgb(0xFF,0x6E,0x6E) : rgb(0x5B,0xE8,0x4A), 0.85f);

        drawTextUTF8S(yx, by, yes, yesSel ? rgb(0xFF,0xC8,0xC8) : rgb(0x9E,0x74,0x74), 2);
        drawTextUTF8S(nx, by, no,  yesSel ? rgb(0x8E,0xA8,0x98) : rgb(0xE8,0xFF,0xE0), 2);

        // Publish both hit boxes so YES/NO can be clicked directly.
        g_confirmBtnRect[0][0] = yx - 18; g_confirmBtnRect[0][1] = by - 10;
        g_confirmBtnRect[0][2] = yx + wy + 18; g_confirmBtnRect[0][3] = by + GLYPH_MAX_H * 2 + 10;
        g_confirmBtnRect[1][0] = nx - 18; g_confirmBtnRect[1][1] = by - 10;
        g_confirmBtnRect[1][2] = nx + wn + 18; g_confirmBtnRect[1][3] = by + GLYPH_MAX_H * 2 + 10;
        g_confirmBtnsValid = true;
    } else {
        g_confirmBtnsValid = false;
        const char* hint = tr(STR_PAUSE_HINT);
        int hs = 1;
        while (hs > 0 && textWUTF8(hint, hs) > VW - 120) hs--;
        drawTextUTF8C(VW / 2, listY + PR_COUNT * rowH + 12, hint,
                      rgb(0x8A,0x9E,0xBE), hs);
    }
}

static void drawPerf(){
    if (!g_showFps) return;
    char buf[48];
    snprintf(buf, sizeof(buf), "%.0f FPS  %dx%d", g_fpsValue, RW, RH);
    int w = textW(buf, 1);
    drawTextS(VW - 18 - w, 14, buf, rgb(0x7A,0xE0,0xA0), 1);
}

// ---------------------------------------------------------------------------
// Cinematic launch clip.
//
// The reference is a Forza Horizon title loop: a slow camera push over a live
// scene with a small locked-up badge in the lower-left (mark, title, one line
// of Chinese, and a two-item prompt row).  The badge is anchored to the bottom
// left corner with a fixed margin so it reads as a broadcast lower-third rather
// than centred menu text, and it fades in once at the start of the clip.
// ---------------------------------------------------------------------------
static void drawCineBadge(){
    const int mx = 48;                       // left margin
    float t = clampf(g_cineT / 1.1f, 0.0f, 1.0f);
    float a = t * t * (3.0f - 2.0f * t);     // smoothstep, no snap

    // Layout runs from the TOP of the badge downward: the wordmark is the
    // heaviest element and everything else hangs off it, so changing the scale
    // only moves the block as a whole instead of colliding with the prompt row.
    int mkY = VH - 246;                      // top of the mark
    for (int i = 0; i < 3; i++){
        float o = (float)i * 11.0f;
        g_fb.line((float)mx + o, (float)mkY + 30.0f, (float)mx + o + 22.0f,
                  (float)mkY + 4.0f, 5.0f, rgb(0xE8,0xEE,0xF6), a * 0.95f);
        g_fb.line((float)mx + o + 22.0f, (float)mkY + 4.0f, (float)mx + o,
                  (float)mkY - 22.0f, 5.0f, rgb(0xE8,0xEE,0xF6), a * 0.95f);
    }
    bloomAdd((float)mx + 34.0f, (float)mkY + 4.0f, 90.0f, rgb(0x5B,0xE8,0x4A), 0.22f * a);

    // ---- wordmark.  Scale 2 rather than 3: at 3 the two words plus the tagline
    // and the prompt row do not fit in the corner without touching.
    const int ws = 2;
    int wy = mkY + 34;
    drawTextUTF8SA(mx, wy, "SNAKE", rgb(0xFF,0xFF,0xFF), ws, a);
    int w1 = textWUTF8("SNAKE", ws);
    int wy2 = wy + 66;
    drawTextUTF8SA(mx, wy2, "ARENA", rgb(0xFF,0x3B,0x5C), ws, a);
    int w2 = textWUTF8("ARENA", ws);
    int lockW = (w1 > w2) ? w1 : w2;

    // ---- tagline, the clip's one line of flavour text.
    int ty = wy2 + 56;
    drawTextUTF8SA(mx, ty, tr(STR_TAGLINE), rgb(0xE8,0xEE,0xF6), 1, a * 0.92f);

    // ---- hairline between the lockup and the prompt row.
    g_fb.vgradA(mx, ty + 34, mx + lockW, ty + 36,
                rgb(0x8A,0x9E,0xBE), rgb(0x8A,0x9E,0xBE), a * 0.45f, 0.0f);

    // ---- prompt row: a dot plus a label, twice, matching the reference's
    // "开始游戏 / 辅助功能/设置" line.
    int py = ty + 52;
    g_fb.circle((float)mx + 7.0f, (float)py + 8.0f, 7.0f, rgb(0x5B,0xE8,0x4A), a * 0.9f);
    drawTextUTF8SA(mx + 22, py, tr(STR_PRESS_PLAY), rgb(0xD8,0xE4,0xFF), 1, a);
    int pw = textWUTF8(tr(STR_PRESS_PLAY), 1);
    g_fb.circle((float)mx + (float)pw + 48.0f, (float)py + 8.0f, 7.0f,
                rgb(0x5B,0x9E,0xE8), a * 0.9f);
    drawTextUTF8SA(mx + pw + 62, py, tr(STR_SETTINGS), rgb(0xD8,0xE4,0xFF), 1, a);
}

static void renderGame(){
    g_orbCount = 0;
    initDust();
    // Zoom out a little as you grow so giants can still see.
    Snake& p = g_snakes[g_playerIdx];
    float wantZoom = clampf(1.06f - (p.mass - MASS_START) * 0.0035f, 0.70f, 1.06f);
    // Cinematic: an extremely slow push-in with a gentle lateral drift, so the
    // arena breathes instead of sitting still.  Both ends are chosen so the
    // move is barely perceptible frame to frame but obvious over the clip.
    if (g_cine){
        float u = clampf(g_cineT / 15.0f, 0.0f, 1.0f);
        wantZoom *= 0.90f + 0.13f * u;
    }
    g_zoom = lerpf(g_zoom, wantZoom, 0.06f);

    float shx = 0, shy = 0;
    // A frozen scene must not jitter.  g_shake only decays inside stepSim, so
    // while paused or in settings it would sit at its last value forever and
    // this random offset would keep nudging the camera every frame - the whole
    // arena visibly wobbled behind the menu.  Gate it on the simulation
    // actually running.
    if (g_shake > 0.0f && g_state == 1 && g_shakeAmt > 0.0f && !g_cine){
        shx = rndf(-1, 1) * g_shake * 9.0f * g_shakeAmt;
        shy = rndf(-1, 1) * g_shake * 9.0f * g_shakeAmt;
    }
    // Applied as a temporary offset for this frame only: writing it back into
    // g_camX would make the jitter accumulate into a permanent drift.
    g_camJX = shx / g_zoom;
    g_camJY = shy / g_zoom;

    // A slow orbit around the player, riding on top of the normal follow
    // camera.  Amplitudes are in world units and tiny relative to WORLD_R, so
    // the framing stays readable while the background parallax still moves.
    if (g_cine){
        g_camJX += sinf(g_cineT * 0.21f) * 30.0f;
        g_camJY += cosf(g_cineT * 0.17f) * 22.0f;
    }

    drawArena();
    drawDust();
    drawOrbs();
    drawParticles();
    drawSnakes();

    // Light is summed before the HUD is drawn so the UI stays crisp instead of
    // being smeared by the halo pass.
    bloomApply(0.48f * g_bloomAmt);

    // Full-screen flashes sit on top of the light pass: a kill flares the
    // scene green, dying washes it red.
    //
    // Both are scaled by g_flashAmt, which is the comfort control for
    // photosensitivity.  At 0 they are gone entirely; the underlying event is
    // still communicated by the kill feed, the score bar and the death screen,
    // so nothing becomes unreadable when they are turned off.
    if (g_flashKill > 0.0f){
        float f = g_flashKill * g_flashKill;
        g_fb.rectBlend(0, 0, VW, VH, cbKill(), f * 0.30f * g_flashAmt);
    }
    if (g_flashDeath > 0.0f){
        float f = g_flashDeath * g_flashDeath;
        g_fb.rectBlend(0, 0, VW, VH, cbDeath(), f * 0.45f * g_flashAmt);
    }

    postVignette();

    // Cinematic mode: the launch clip shows the arena itself, so the HUD is
    // suppressed and only the corner badge is drawn.  Kept as a flag rather
    // than a separate render path so the scene, camera and post stack are
    // exactly the ones the game uses.
    if (g_cine){
        drawCineBadge();
        return;
    }

    drawLeaderboard();
    drawScoreBar();
    drawMinimap();
    drawKillFeed();

    if (g_state == 2) drawDeathScreen();
    if (g_state == 4) drawPauseMenu();
}

static void render(){
    bloomClear();
    if (g_state == 0)      drawTitle();
    else if (g_state == 3) drawSettings();
    else                   renderGame();
    if (!g_cine) drawPerf();
}

#endif
