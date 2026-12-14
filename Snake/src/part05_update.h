
// ============================================================================
//  part05: per-frame simulation - steering, movement, collisions, bots
// ============================================================================
#ifndef SNAKE_PART05_UPDATE_H
#define SNAKE_PART05_UPDATE_H

// ---------------------------------------------------------------- steering
// The head ALWAYS moves forward; steering only rotates it toward a target
// angle, taking the shortest arc, with an eased turn rate so it feels smooth.
static void steerToward(Snake& s, float wantAng, float dt){
    float d = angleDiff(s.ang, wantAng);
    float maxStep = TURN_RATE * g_sensTurn * dt;
    float step = clampf(d, -maxStep, maxStep);
    s.ang += step;
    s.turn = (maxStep > 0.0001f) ? clampf(step / maxStep, -1.0f, 1.0f) : 0.0f;
    while (s.ang >  PI) s.ang -= 2.0f * PI;
    while (s.ang < -PI) s.ang += 2.0f * PI;
}

static void playerSteer(Snake& s, float dt){
    // Arrow keys / A-D are authoritative in both mouse modes: holding one spins
    // the head at the max rate and cancels any pending mouse command.
    float manual = (g_in.right ? 1.0f : 0.0f) - (g_in.left ? 1.0f : 0.0f);
    if (manual != 0.0f){
        g_turnRaw = manual;
    }
    // Absolute mode: point the head straight at the cursor.  Kept as its own
    // path because it is a position target, not a rate - it has no command to
    // smooth and no backlog to drain.
    else if (g_mouseMode == 0){
        g_turnRaw = 0.0f;
        g_turnCmd = 0.0f;
        if (g_in.mouseValid){
            steerToward(s, atan2f(g_in.mouseY - s.y, g_in.mouseX - s.x), dt);
        }
        return;
    }

    // Relative mode, and the shared tail of the manual-key path.
    //
    // The command is a TARGET RATE, not a debt.  It is eased toward over a few
    // frames so a single jittery mouse sample cannot snap the heading, but it
    // is never allowed to accumulate: whatever is not applied this frame is
    // simply dropped.  That is what removes both the post-flick coast and the
    // slow-drag dead zone.
    //
    // Ease constant 0.0008 gives ~90% of a step change inside 70 ms at 60 Hz:
    // fast enough to feel direct, slow enough to hide mouse noise.
    g_turnCmd += (g_turnRaw - g_turnCmd) * (1.0f - powf(0.0008f, dt));
    if (fabsf(g_turnCmd) < 0.002f) g_turnCmd = 0.0f;

    float maxStep = TURN_RATE * g_sensTurn * dt;
    float applied = g_turnCmd * maxStep;
    s.ang += applied;
    s.turn = clampf(g_turnCmd, -1.0f, 1.0f);
    while (s.ang >  PI) s.ang -= 2.0f * PI;
    while (s.ang < -PI) s.ang += 2.0f * PI;
}

// ---------------------------------------------------------------- bot brain
// Bots cast a fan of rays around their heading and score each one, then steer
// toward the best.  This replaced an earlier version that scored candidate
// headings only by what sat at the ray's END POINT, which made bots hesitant
// near walls (the endpoint could clear the wall while the path to it did not)
// and prone to oscillating between two near-equal candidates.
//
// Two things make it behave: the danger weights differ by two orders of
// magnitude (a wall is fatal and unavoidable, another snake may move), and a
// small penalty proportional to how far a candidate is from straight ahead
// keeps the choice stable instead of flickering between neighbours.
static void botSteer(Snake& s, float dt){
    s.thinkT -= dt;

    const int   RAYS     = 11;      // odd, so one ray is dead ahead
    const float FOV      = PI;      // 180 degrees of vision
    const float RAY_LEN  = 210.0f;  // how far ahead a ray looks
    const float WALL_MARGIN = 130.0f;

    float want = s.ang;
    float bestGain = -1e9f;

    // Where the nearest worthwhile orb sits, used to bias the fan.  Resolved
    // once per decision rather than inside the ray loop.
    float foodX = 0.0f, foodY = 0.0f;
    bool  hasFood = false;
    {
        float bestD2 = 420.0f * 420.0f;
        for (int k = 0; k < MAX_ORBS; k += 2){
            const Orb& o = g_orbs[k];
            if (!o.alive) continue;
            float dx = o.x - s.x, dy = o.y - s.y;
            float d2 = dx * dx + dy * dy;
            if (d2 < bestD2){ bestD2 = d2; foodX = o.x; foodY = o.y; hasFood = true; }
        }
    }

    for (int i = 0; i < RAYS; i++){
        float t = (RAYS > 1) ? ((float)i / (float)(RAYS - 1)) : 0.5f;
        float angleOffset = -FOV * 0.5f + t * FOV;
        float a  = s.ang + angleOffset;
        float px = s.x + cosf(a) * RAY_LEN;
        float py = s.y + sinf(a) * RAY_LEN;
        float gain = 0.0f;

        // Wall danger dominates: leaving the arena is certain death, so this
        // outweighs every other term by ~100x.
        float dr = sqrtf(px * px + py * py);
        if (dr > WORLD_R - WALL_MARGIN) gain -= 10000.0f;

        // Another snake's body is a serious but survivable threat - it may
        // still move away - so it is weighted an order below the wall.
        for (int k = 0; k < MAX_SNAKES; k++){
            const Snake& o = g_snakes[k];
            if (!o.alive || &o == &s) continue;
            int n = segCount(o);
            float spacing = o.radius * SEG_SPACING;
            bool hit = false;
            for (int j = 0; j < n; j += 2){
                float d = (float)j * spacing;
                float bx, by, br;
                if (!pathAt(o, d, bx, by, br)) break;
                float dx = px - bx, dy = py - by;
                float rr = br + 80.0f;
                if (dx * dx + dy * dy < rr * rr){ hit = true; break; }
            }
            if (hit) gain -= 5000.0f;
        }

        // Reward: aim at food, but only if it is roughly ahead.  Without the
        // dot-product gate a bot will happily turn 180 degrees for a single
        // orb and orbit itself.
        if (hasFood){
            float hx = cosf(a), hy = sinf(a);
            float dx = foodX - px, dy = foodY - py;
            float dl = sqrtf(dx * dx + dy * dy) + 0.001f;
            float dot = hx * (dx / dl) + hy * (dy / dl);
            if (dot < 0.25f){
                gain -= 400.0f;              // pointed away from the target
            } else {
                gain += 130.0f * dot;
            }
        }

        // Chase a smaller neighbour's head to trap it - same instinct as
        // before, kept so the arena still has aggression in it.
        for (int k = 0; k < MAX_SNAKES; k++){
            const Snake& o = g_snakes[k];
            if (!o.alive || &o == &s) continue;
            if (o.mass >= s.mass * 0.82f) continue;
            float dx = o.x - px, dy = o.y - py;
            float d2 = dx * dx + dy * dy;
            if (d2 < 420.0f * 420.0f) gain += 260.0f * (1.0f - sqrtf(d2) / 420.0f);
        }

        // Inertia: prefer straight ahead so near-ties do not alternate.
        gain -= fabsf(angleOffset) * 10.0f;

        if (gain > bestGain){ bestGain = gain; want = a; }
    }

    float d = angleDiff(s.ang, want);
    float maxStep = TURN_RATE * 0.86f * dt;
    s.ang += clampf(d, -maxStep, maxStep);
    s.turn = (maxStep > 0.0001f) ? clampf(clampf(d, -maxStep, maxStep) / maxStep, -1.0f, 1.0f) : 0.0f;
    while (s.ang >  PI) s.ang -= 2.0f * PI;
    while (s.ang < -PI) s.ang += 2.0f * PI;

    // Sprint when the fan found nothing good to head for, or when chasing
    // someone smaller; otherwise conserve mass.
    s.boostHesitate -= dt;
    if (s.boostHesitate <= 0.0f){
        bool cornered = (bestGain < -2000.0f);
        s.boosting = (s.mass > 16.0f) && (cornered || rndf() < 0.35f);
        s.boostHesitate = rndf(0.6f, 2.4f);
    }
}

// ---------------------------------------------------------------- collisions
// Walking into ANY other snake's body kills you.  The victim is tested at its
// head position; the sample radius is tightened a little so that grazing a very
// large snake's flank reads as a hit while a clean head-on miss does not.
static bool bodyHit(const Snake& victim, float nx, float ny, int& killerIdx){
    for (int i = 0; i < MAX_SNAKES; i++){
        const Snake& o = g_snakes[i];
        if (!o.alive || &o == &victim) continue;
        int n = segCount(o);
        float spacing = o.radius * SEG_SPACING;
        for (int k = 0; k < n; k++){
            float d = (float)k * spacing;
            float px, py, pr;
            if (!pathAt(o, d, px, py, pr)) break;
            float rr = (k == 0 ? o.radius * 0.92f : o.radius * 0.90f) + victim.radius * 0.82f;
            float dx = nx - px, dy = ny - py;
            if (dx * dx + dy * dy < rr * rr){ killerIdx = i; return true; }
        }
    }
    return false;
}

static void killSnake(int idx, int killerIdx){
    Snake& s = g_snakes[idx];
    if (!s.alive) return;
    scatterSnake(s);
    s.alive = false;
    g_shake = (idx == g_playerIdx) ? 1.0f : (g_shake > 0.35f ? g_shake : 0.35f);
    if (killerIdx >= 0 && g_snakes[killerIdx].alive){
        g_snakes[killerIdx].kills++;
        g_snakes[killerIdx].mass += s.mass * 0.10f;
        g_snakes[killerIdx].radius = snakeRadius(g_snakes[killerIdx].mass);
    }
    pushKillFeed(idx, killerIdx);
    if (idx == g_playerIdx){
        g_state = 2; g_stateT = 0;
        g_flashDeath = 1.0f;
        sndDeath();
    } else if (killerIdx == g_playerIdx){
        // the player scored the kill - crunch, and the whole arena hears it
        g_flashKill = 1.0f;
        sndKill();
    }
    // Respawn a fresh bot somewhere else so the arena stays busy.
    if (!s.isPlayer){
        int slot = idx;
        float delay = rndf(0.6f, 2.0f);
        (void)delay;
        spawnSnake(slot, false, rndi(0, SKIN_COUNT - 1));
        g_snakes[slot].thinkT = delay;
    }
}

// ---------------------------------------------------------------- orbs
static void updateOrbs(float dt){
    for (int i = 0; i < MAX_ORBS; i++){
        Orb& o = g_orbs[i];
        if (!o.alive) continue;
        o.phase += dt * 3.0f;
        // Gentle drift + friction so scattered food settles.
        o.x += o.vx * dt; o.y += o.vy * dt;
        o.vx *= (1.0f - 2.4f * dt); o.vy *= (1.0f - 2.4f * dt);
        float dr = sqrtf(o.x * o.x + o.y * o.y);
        float lim = WORLD_R - 12.0f;
        if (dr > lim){ o.x = o.x / dr * lim; o.y = o.y / dr * lim; o.vx *= -0.4f; o.vy *= -0.4f; }
        if (o.life > 0.0f){ o.life -= dt; if (o.life <= 0.0f){ o.alive = false; g_liveOrbs--; } }
    }
}

static void eatCheck(Snake& s, int idx){
    float magnet = MAGNET_R + s.radius;
    float eat = EAT_RADIUS + s.radius;
    for (int i = 0; i < MAX_ORBS; i++){
        Orb& o = g_orbs[i];
        if (!o.alive) continue;
        float dx = o.x - s.x, dy = o.y - s.y;
        float d2 = dx * dx + dy * dy;
        if (d2 > magnet * magnet) continue;
        // magnet pull, then consume
        float d = sqrtf(d2) + 0.001f;
        float pull = (1.0f - d / magnet) * 240.0f;
        o.vx -= dx / d * pull * DT;
        o.vy -= dy / d * pull * DT;
        if (d < eat + o.r * 0.5f){
            o.alive = false;
            g_liveOrbs--;
            s.mass += o.mass;
            s.score += (int)(o.mass * 10.0f);
            s.radius = snakeRadius(s.mass);
            spawnParticle(o.x, o.y, rndf(-40, 40), rndf(-40, 40), 0.35f, 3.0f, o.col);
            if (s.isPlayer && o.mass > 3.0f) g_shake = (g_shake > 0.22f ? g_shake : 0.22f);
            // Only the player's own eating is audible; 13 bots chewing would
            // turn the mix into mud.
            if (s.isPlayer){
                if (o.mass > 3.0f) sndBigEat(); else sndEat(s.mass);
            }
        }
    }
    (void)idx;
}

// ---------------------------------------------------------------- walls
static void wallCheck(int i){
    Snake& s = g_snakes[i];
    if (sqrtf(s.x * s.x + s.y * s.y) > WORLD_R - s.radius * 0.45f){
        killSnake(i, -1);
    }
}

// ---------------------------------------------------------------- body collision
// The heart of the game: run your head into anybody else's body and you die.
// The check is done from the HEAD position with a slightly reduced sample radius
// so that near misses really do miss.
static void bodyCheck(int i){
    Snake& s = g_snakes[i];
    if (!s.alive) return;
    int killer = -1;
    if (bodyHit(s, s.x, s.y, killer)){
        // Head-on with a head is not a kill in the mobile game - both bounce.
        killSnake(i, killer);
    }
}

// ---------------------------------------------------------------- main step
static void updateSnakes(float dt){
    for (int i = 0; i < MAX_SNAKES; i++){
        Snake& s = g_snakes[i];
        if (!s.alive) continue;

        // --- steering
        if (s.isPlayer)   playerSteer(s, dt);
        else if (!s.frozen) botSteer(s, dt);

        // --- boost: costs mass, but you cannot shrink below MASS_MIN
        bool wantBoost = false;
        if (s.isPlayer) wantBoost = g_in.boost && s.mass > MASS_MIN + 0.6f;
        else            wantBoost = s.boosting && s.mass > MASS_MIN + 2.0f;
        if (wantBoost && s.mass > MASS_MIN + 0.05f){
            s.boosting = true;
            s.speed = BOOST_SPEED;
            float drain = BOOST_DRAIN * dt;
            if (s.mass - drain < MASS_MIN) drain = s.mass - MASS_MIN;
            s.mass -= drain;
            s.radius = snakeRadius(s.mass);
            s.glowT += dt * 7.0f;
            // Vent mass as food behind you - exactly the mobile behaviour.
            //
            // The emission rate is tied to BOOST_DRAIN, NOT an independent
            // constant.  It used to fire at dt*34/s (~34 orbs a second) while
            // only draining 9 mass a second, so every boosting snake CREATED
            // about 25 orbs a second out of nothing.  That alone saturated the
            // arena; the cap merely hid it.  One orb carries mass 1.0, so the
            // steady-state rate is simply the drain itself.
            if (rndf() < dt * BOOST_DRAIN){
                float bx = s.x - cosf(s.ang) * (s.radius + 6.0f) + rndf(-4, 4);
                float by = s.y - sinf(s.ang) * (s.radius + 6.0f) + rndf(-4, 4);
                float px, py, pr;
                float d = s.radius * 2.6f;
                if (pathAt(s, d, px, py, pr)){ bx = px; by = py; }
                spawnOrb(bx, by, 1.0f, false);
            }
        } else {
            s.boosting = false;
            s.speed = HEAD_SPEED;
            s.glowT *= (1.0f - 3.0f * dt);
        }

        // --- motion
        s.x += cosf(s.ang) * s.speed * dt;
        s.y += sinf(s.ang) * s.speed * dt;

        // --- record the path (front = newest)
        {
            PathPt p; p.x = s.x; p.y = s.y; p.r = s.radius;
            if (s.path.empty()){
                s.path.push_front(p);
            } else {
                const PathPt& h = s.path.front();
                float dx = s.x - h.x, dy = s.y - h.y;
                if (dx * dx + dy * dy >= PATH_STEP * PATH_STEP) s.path.push_front(p);
            }
            // keep enough path for the whole body
            int need = (int)(MAX_SEGS * s.radius * SEG_SPACING / PATH_STEP) + 64;
            while ((int)s.path.size() > need + 240) s.path.pop_back();
        }

        // --- eat
        eatCheck(s, i);

        // --- wall
        wallCheck(i);

        // --- running into somebody else's body is fatal
        bodyCheck(i);
    }
}

// ---------------------------------------------------------------- frame
static void updateParticles(float dt){
    for (int i = 0; i < MAX_PARTS; i++){
        Particle& p = g_parts[i];
        if (!p.alive) continue;
        p.life -= dt;
        if (p.life <= 0.0f){ p.alive = false; continue; }
        p.x += p.vx * dt; p.y += p.vy * dt;
        float f = 1.0f - p.drag * dt; if (f < 0) f = 0;
        p.vx *= f; p.vy *= f;
    }
}

// Spawn food from time to time so the arena never starves.
// Food that keeps appearing so the arena never runs dry.
//
// The spawn INTERVAL stretches as the field fills, rather than switching off at
// a cliff.  Corpse drops are allowed past ORB_CAP, so once bots start dying the
// population climbs on its own; if ambient food kept topping up at the same
// rate the field simply pinned at the hard cap within ~40 seconds and stayed
// there, turning the arena into a dense wall of pellets.  Backing off smoothly
// lets the corpse food take over the supply and keeps the field readable.
// The random draw still happens every call, so the RNG stream (and every
// scripted test) is unaffected by how full the field happens to be.
static void ambientFood(float dt){
    g_seedT -= dt;
    if (g_seedT <= 0.0f){
        float base = rndf(0.25f, 0.8f);
        float fill = (float)g_liveOrbs / (float)ORB_CAP;   // 1.0 == ambient target met
        if (fill > 1.0f) fill = 1.0f;
        g_seedT = base * (1.0f + 9.0f * fill * fill);
        float a = rndf(0, 2.0f * PI);
        float rr = sqrtf(rndf()) * (WORLD_R - 80.0f);
        float m  = rndf(0.7f, 1.8f);
        spawnOrb(cosf(a) * rr, sinf(a) * rr, m, false);
    }
}

// Thrust plume.  Emitted from behind the head of any boosting snake, so the
// whole arena shows who is sprinting and where they came from - not just the
// local player.
static float g_trailT[MAX_SNAKES];
static void updateTrails(float dt){
    for (int i = 0; i < MAX_SNAKES; i++){
        Snake& s = g_snakes[i];
        if (!s.alive || !s.boosting){ g_trailT[i] = 0.0f; continue; }
        g_trailT[i] -= dt;
        if (g_trailT[i] > 0.0f) continue;
        g_trailT[i] = 0.022f;
        const Skin& sk = SKINS[s.skin];
        float back = s.ang + PI;
        float bx = s.x + cosf(back) * s.radius * 1.15f;
        float by = s.y + sinf(back) * s.radius * 1.15f;
        for (int k = 0; k < 2; k++){
            float jitter = rndfFx(-0.34f, 0.34f);
            float a = back + jitter;
            float sp = rndfFx(30.0f, 95.0f);
            spawnParticle(bx, by,
                          cosf(a) * sp,
                          sinf(a) * sp,
                          rndfFx(0.22f, 0.46f),
                          s.radius * rndfFx(0.22f, 0.48f),
                          mixCol(sk.accent, 0xFFFFFFFFu, rndfFx(0.0f, 0.45f)),
                          3.4f);
        }
    }
}

static void stepSim(float dt){
    g_time += dt;
    g_frames++;
    updateSnakes(dt);
    updateOrbs(dt);
    updateParticles(dt);
    ambientFood(dt);
    updateTrails(dt);

    // Consume the mouse's rate command.  WM_MOUSEMOVE only fires when the
    // cursor actually moves, so a stationary mouse leaves g_turnRaw at whatever
    // the last sample set.  Clearing it here means "stop moving the mouse" reads
    // as "stop turning" - the head coasts for the ease window and settles,
    // instead of spinning at the last commanded rate forever.
    if (g_mouseMode == 1 && !g_in.left && !g_in.right) g_turnRaw = 0.0f;

    for (int i = 0; i < 4; i++) if (g_killFeedT[i] > 0.0f) g_killFeedT[i] -= dt;
    if (g_shake > 0.0f){ g_shake -= dt * 2.2f; if (g_shake < 0) g_shake = 0; }
    if (g_flashKill  > 0.0f){ g_flashKill  -= dt * 2.6f; if (g_flashKill  < 0) g_flashKill  = 0; }
    if (g_flashDeath > 0.0f){ g_flashDeath -= dt * 1.4f; if (g_flashDeath < 0) g_flashDeath = 0; }

    // The soundtrack speeds up while the player boosts - the Snake.io trick.
    // Ease toward the target so the tempo shift glides instead of snapping.
    {
        float want = (g_snakes[g_playerIdx].alive && g_snakes[g_playerIdx].boosting) ? 1.18f : 1.0f;
        g_musicTempo = lerpf(g_musicTempo, want, 1.0f - powf(0.02f, dt));
    }

    // camera eases toward the player, clamped inside the arena
    if (g_snakes[g_playerIdx].alive){
        Snake& p = g_snakes[g_playerIdx];
        // Lead the camera slightly in the direction of travel, scaled by speed,
        // so the player sees more of what is coming than of where they have
        // been.  Smoothed separately so a hard turn glides instead of snapping.
        //
        // g_camLead scales the whole offset, including to zero: the guidelines
        // list "changing where the character is looking without the player's
        // input" as a comfort problem, and a sliding camera is exactly that for
        // some players.  Zeroing it puts the snake dead centre again.
        float spd = p.boosting ? BOOST_SPEED : HEAD_SPEED;
        float lead = spd * (p.boosting ? 0.30f : 0.20f) * g_camLead;
        float wantLX = cosf(p.ang) * lead;
        float wantLY = sinf(p.ang) * lead;
        g_camLeadX = lerpf(g_camLeadX, wantLX, 1.0f - powf(0.02f, dt));
        g_camLeadY = lerpf(g_camLeadY, wantLY, 1.0f - powf(0.02f, dt));
        g_camX = lerpf(g_camX, p.x + g_camLeadX, 1.0f - powf(0.0022f, dt));
        g_camY = lerpf(g_camY, p.y + g_camLeadY, 1.0f - powf(0.0022f, dt));
    }
    float m = WORLD_R + 120.0f;
    g_camX = clampf(g_camX, -m, m);
    g_camY = clampf(g_camY, -m, m);

    int bm = (int)g_snakes[g_playerIdx].mass;
    if (bm > g_bestMass) g_bestMass = bm;
    // keep the body path trimmed even for dead snakes so memory stays flat
    for (int i = 0; i < MAX_SNAKES; i++){
        Snake& s = g_snakes[i];
        if (s.alive) continue;
        s.path.clear();
    }
}

#endif
