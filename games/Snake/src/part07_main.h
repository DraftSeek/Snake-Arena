// ============================================================================
//  part07: Win32 shell, input, headless self-test, entry point
// ============================================================================
#ifndef SNAKE_PART07_MAIN_H
#define SNAKE_PART07_MAIN_H

static HWND  g_hwnd = 0;
static HDC   g_memdc = 0;      // holds the 1280x720 game DIB
static HBITMAP g_bmp = 0;
static void* g_dibBits = 0;
static HDC   g_backdc = 0;     // holds the composed client-sized frame
static HBITMAP g_backbmp = 0;
static WINDOWPLACEMENT g_savedPlace = {0};   // restored when leaving fullscreen
static void* g_backBits = 0;
static int   g_backW = 0, g_backH = 0;
static int   g_winW = 1280, g_winH = 720;
static int   g_offX = 0, g_offY = 0;
static int   g_drawW = 1280, g_drawH = 720;
static bool  g_quit = false;
static bool  g_mouseDown = false;

// Defined here (g_quit lives in this file) but declared in
// part04c_i18n_state.h, whose quit confirmation calls it.
static void requestQuit(){ g_quit = true; }
static int   g_flickFrames = -1;   // >=0 enables the frame-stability audit
static int   g_flickLimit = 0;
static int   g_flickBlack = 0;

// The back buffer is a 32-bit DIB section the size of the client area. It is
// rebuilt only when the client size actually changes.
static void ensureBackBuffer(int cw, int ch){
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    if (g_backdc && cw == g_backW && ch == g_backH) return;
    if (g_backdc){ DeleteDC(g_backdc); g_backdc = 0; }
    if (g_backbmp){ DeleteObject(g_backbmp); g_backbmp = 0; }
    HDC screen = GetDC(0);
    g_backdc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = cw;
    bi.bmiHeader.biHeight = -ch;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g_backbmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &g_backBits, 0, 0);
    ReleaseDC(0, screen);
    SelectObject(g_backdc, g_backbmp);
    g_backW = cw; g_backH = ch;
    (void)g_backBits;   // we draw via Blit; the DIB pointer is not read directly
}

// ---------------------------------------------------------------- fullscreen
// Borderless fullscreen: strip the window frame and cover the monitor.  Done by
// style swap rather than by changing the display mode, so it is instant, cannot
// leave the desktop in a broken resolution if the game is force-killed, and
// keeps Alt+Tab sane.  Declared before updateLayout's definition so the call
// inside it resolves; the definition follows updateLayout.
static void updateLayout();

// Set once the window actually carries the fullscreen style.  g_fullscreen is
// only the player's PREFERENCE - settingsLoad() writes it straight from the ini
// before any window exists - so it cannot be used to decide whether the window
// needs restyling.  Guarding on it made the boot-time restore a no-op: the flag
// already said "fullscreen" and the window was never touched.
static bool g_fsApplied = false;

static void applyFullscreen(bool on){
    if (on == g_fsApplied) return;
    g_fullscreen = on;
    g_fsApplied  = on;
    if (on){
        GetWindowPlacement(g_hwnd, &g_savedPlace);
        MONITORINFO mi = {0};
        mi.cbSize = sizeof(mi);
        HMONITOR mon = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
        if (GetMonitorInfoA(mon, &mi)){
            SetWindowLongPtrA(g_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(g_hwnd, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_NOACTIVATE);
        }
    } else {
        SetWindowLongPtrA(g_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        if (g_savedPlace.length){
            SetWindowPlacement(g_hwnd, &g_savedPlace);
        }
        SetWindowPos(g_hwnd, 0, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
    }
    updateLayout();
}

static void updateLayout(){
    RECT rc; GetClientRect(g_hwnd, &rc);
    int cw = rc.right - rc.left, ch = rc.bottom - rc.top;
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    float s = (float)cw / (float)VW;
    float sy = (float)ch / (float)VH;
    if (sy < s) s = sy;
    g_drawW = (int)(VW * s); g_drawH = (int)(VH * s);
    g_offX = (cw - g_drawW) / 2; g_offY = (ch - g_drawH) / 2;
    ensureBackBuffer(cw, ch);
}

// Compose a whole frame into the back buffer: the 1280x720 game image scaled
// to fit the client area, centred, with the letterbox bars filled first.
// Everything is drawn into g_backdc, so the window itself is never touched
// until the single final blit - that is what stops the flicker.
static void composeFrame(const RECT& rc){
    if (!g_backdc) return;
    // The framebuffer may be RW x RH (rendered at a higher internal resolution).
    // Downsample it into the VW x VH staging DIB with HALFTONE, which averages
    // source pixels - that is what turns the extra internal detail into real
    // anti-aliasing on screen instead of a nearest-neighbour upscale.
    if (g_renderScale == 1){
        memcpy(g_dibBits, g_fb.px.data(), (size_t)VW * VH * 4);
    } else if ((size_t)RW * RH <= g_fb.px.size()) {
        // Source DC holds the full-resolution frame; g_memdc receives the
        // HALFTONE-downsampled VW x VH version in g_dibBits.  The size guard
        // above matters: if the framebuffer was allocated at a smaller scale
        // than RW/RH claims, the memcpy below would read past its end.
        HDC src = CreateCompatibleDC(g_memdc);
        BITMAPINFO bi = {0};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = RW;
        bi.bmiHeader.biHeight = -RH;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* bits = 0;
        HBITMAP dib = CreateDIBSection(g_memdc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
        if (dib && bits){
            memcpy(bits, g_fb.px.data(), (size_t)RW * RH * 4);
            HGDIOBJ old2 = SelectObject(src, dib);
            SetStretchBltMode(g_memdc, HALFTONE);
            SetBrushOrgEx(g_memdc, 0, 0, 0);
            StretchBlt(g_memdc, 0, 0, VW, VH, src, 0, 0, RW, RH, SRCCOPY);
            SelectObject(src, old2);
        }
        if (dib) DeleteObject(dib);
        DeleteDC(src);
    }
    // letterbox bars
    HBRUSH bb = (HBRUSH)GetStockObject(BLACK_BRUSH);
    FillRect(g_backdc, &rc, bb);
    if (g_drawW > 0 && g_drawH > 0){
        // When the internal render is already above the on-screen size, let GDI
        // filter it rather than dropping pixels with COLORONCOLOR.
        if (g_renderScale > 1 && g_drawW < VW){
            SetStretchBltMode(g_backdc, HALFTONE);
            SetBrushOrgEx(g_backdc, 0, 0, 0);
        } else {
            SetStretchBltMode(g_backdc, COLORONCOLOR);
        }
        StretchBlt(g_backdc, g_offX, g_offY, g_drawW, g_drawH, g_memdc, 0, 0, VW, VH, SRCCOPY);
    }
}

// Update the back buffer from the current game state. This does NOT touch the
// window: it only prepares the composed frame. WM_PAINT is the sole painter.
static void present(){
    if (!g_backdc) return;
    render();
    RECT rc; GetClientRect(g_hwnd, &rc);
    composeFrame(rc);
}

// ---------------------------------------------------------------- headless test
static void writeBMP(const char* file, const u32* px, int w, int h){
    FILE* f = fopen(file, "wb");
    if (!f) return;
    int rowBytes = w * 3;
    int pad = (4 - (rowBytes % 4)) % 4;
    int dataSize = (rowBytes + pad) * h;
    u8 hdr[54] = {0};
    hdr[0] = 'B'; hdr[1] = 'M';
    int fileSize = 54 + dataSize;
    memcpy(hdr + 2, &fileSize, 4);
    int off = 54; memcpy(hdr + 10, &off, 4);
    int ihs = 40; memcpy(hdr + 14, &ihs, 4);
    memcpy(hdr + 18, &w, 4);
    memcpy(hdr + 22, &h, 4);
    short one = 1; memcpy(hdr + 26, &one, 2);
    short bpp = 24; memcpy(hdr + 28, &bpp, 2);
    memcpy(hdr + 34, &dataSize, 4);
    fwrite(hdr, 1, 54, f);
    std::vector<u8> row(rowBytes + pad);
    for (int y = h - 1; y >= 0; y--){
        for (int x = 0; x < w; x++){
            u32 c = px[(size_t)y * w + x];
            row[x * 3 + 0] = (u8)cb(c);
            row[x * 3 + 1] = (u8)cg(c);
            row[x * 3 + 2] = (u8)cr(c);
        }
        for (int p = 0; p < pad; p++) row[rowBytes + p] = 0;
        fwrite(row.data(), 1, rowBytes + pad, f);
    }
    fclose(f);
}

static void aimAtNearestOrb(Snake& s){
    float best = 1e9f; float bx = s.x, by = s.y;
    for (int i = 0; i < MAX_ORBS; i++){
        if (!g_orbs[i].alive) continue;
        float d = sqr(g_orbs[i].x - s.x) + sqr(g_orbs[i].y - s.y);
        if (d < best){ best = d; bx = g_orbs[i].x; by = g_orbs[i].y; }
    }
    g_in.mouseValid = true;
    g_in.mouseX = bx; g_in.mouseY = by;
}

static int g_orbCountPre = 0;
static float g_probeAng0 = 0.0f;   // heading at the moment of the probe flick

static int g_shotScale = 0;
static void selfTest(const char* outBmp, float seconds, int action){
    fontInit();
    // Scenarios drive the head by setting a target POINT, which only has
    // meaning in absolute mode; and they must not inherit the player's saved
    // sensitivity or the regression numbers would drift per machine.
    g_rngState = 12345u;
    g_mouseMode = 0;
    g_sensTurn = 1.0f;
    // Load the rest of the settings (language, showFps, ...) BEFORE sizing the
    // framebuffer: settingsLoad() pushes the saved quality into the render
    // scale, and allocating first would leave a 1280x720 buffer behind a
    // 2560x1440 geometry - a heap overflow, not a graceful failure.
    langLoad();
    settingsLoad();
    g_mouseMode = 0;      // settingsLoad may have restored the saved value
    g_sensTurn = 1.0f;
    // The steering probe drives the relative-mouse model directly, so it has to
    // re-enable it after the two pins above.
    if (action == 15){ g_mouseMode = 1; g_sensMouse = 1.0f; }
    // Screenshots default to 1x so stored reference images stay 1280x720 and
    // remain directly comparable run to run; --scale N overrides for the
    // high-resolution quality check, and wins over the saved quality setting.
    setRenderScale(g_shotScale > 0 ? g_shotScale : 1);
    g_fb.alloc();
    if (action == 12){
        // Settings screen: no match needed, just a background to draw over.
        // --setrow N parks the highlight on a given row so each row's preview
        // column can be captured without driving the live window.
        startMatch(0); g_state = 3; g_setRow = clampi(g_shotRow, 0, SR_COUNT - 1);
        g_menuSkin = 3;
    }
    else if (action == 13 || action == 14){
        // Pause menu drawn over a live match.  14 = the quit confirmation.
        g_menuSkin = 3; startMatch(3);
        pauseOpen();
        g_pauseT = 1.0f;          // skip the fade-in so the shot is settled
        if (action == 14){ g_pauseRow = PR_QUIT; pauseActivate(); }
    }
    else if (action == 17){
        // Cinematic clip: a real 14-snake match, HUD suppressed, badge on.
        // The full arena is kept because the point of the clip is to show the
        // game as it actually is.
        g_menuSkin = 3; startMatch(3); g_state = 1;
        g_cine = true; g_cineT = 0.0f;
        g_menuT = 0.0f;
    }
    else if (action >= 6){
        // measurement scenarios: solo arena so nothing interferes
        g_menuSkin = 3;
        startMatch(3);
        g_state = 1;
        for (int i = 1; i < MAX_SNAKES; i++) g_snakes[i].alive = false;
        Snake& p0 = g_snakes[g_playerIdx];
        p0.mass = 12.0f;
        p0.radius = snakeRadius(12.0f);
        // clear a square of orbs ahead and lay a controlled orb straight in front
        for (int i = 0; i < MAX_ORBS; i++) g_orbs[i].alive = false;
        p0.ang = 0.0f;
        for (int k = 0; k < 9; k++) spawnOrb(p0.x + 140.0f + (float)k * 90.0f, p0.y, 1.4f, false);
        g_in.mouseValid = true;
        g_in.mouseX = p0.x + 4000.0f;
        g_in.mouseY = p0.y;
        if (action == 10){
            // park a fat bot snake across the player's path
            Snake& bot = g_snakes[1];
            spawnSnake(1, false, 4);
            bot.ang = PI * 0.5f;                 // lying vertically => a wall in the way
            bot.x = p0.x + 420.0f;
            bot.y = p0.y - 210.0f;
            bot.mass = 40.0f;
            bot.radius = snakeRadius(bot.mass);
            bot.path.clear();
            for (int k = 0; k < 520; k++){
                PathPt q;
                q.x = bot.x - cosf(bot.ang) * (float)k * PATH_STEP;
                q.y = bot.y - sinf(bot.ang) * (float)k * PATH_STEP;
                q.r = bot.radius;
                bot.path.push_back(q);
            }
            g_orbCountPre = 0;
            for (int i = 0; i < MAX_ORBS; i++) if (g_orbs[i].alive) g_orbCountPre++;
            // This scene exists to exercise the DEATH path: the player is
            // driven straight into a parked body.  The bot's ray-fan would
            // simply dodge out of the way now, so freeze its brain and let it
            // sit there as the obstacle it is meant to be.
            bot.alive = true;
            bot.thinkT = 1e9f;
            bot.frozen = true;
        }
    } else if (action == 4){ startMatch(0); g_state = 0; g_menuSkin = 3; }
    else { g_menuSkin = 3; startMatch(3); }

    int frames = (int)(seconds * 60.0f);
    for (int f = 0; f < frames; f++){
        g_menuT += DT;
        g_in.boost = false;
        if (action == 0){ /* idle */ }
        else if (action == 1){ aimAtNearestOrb(g_snakes[g_playerIdx]); }
        else if (action == 2){ aimAtNearestOrb(g_snakes[g_playerIdx]); g_in.boost = true; }
        else if (action == 3){ g_in.mouseValid = false; g_in.right = true; }
        else if (action == 4){ /* menu */ }
        else if (action == 12){ /* settings */ }
        else if (action == 5){
            aimAtNearestOrb(g_snakes[g_playerIdx]);
            // force a kill so the death screen shows
            if (f == 40){ int k = -1; if (!bodyHit(g_snakes[0], g_snakes[0].x, g_snakes[0].y, k)){ killSnake(0, 1); } else killSnake(0, k); }
        }
        else if (action == 6){ g_in.mouseX = g_snakes[g_playerIdx].x + 4000.0f; g_in.mouseY = g_snakes[g_playerIdx].y; }
        else if (action == 7){ g_in.mouseX = g_snakes[g_playerIdx].x + 4000.0f; g_in.mouseY = g_snakes[g_playerIdx].y; }
        else if (action == 8){ g_in.boost = true; g_in.mouseX = g_snakes[g_playerIdx].x + 4000.0f; g_in.mouseY = g_snakes[g_playerIdx].y; }
        else if (action == 9){ /* frozen: no steering, no boost */ }
        else if (action == 10){ aimAtNearestOrb(g_snakes[g_playerIdx]); }
        // action 16: drive the player straight at the wall so the proximity
        // warning can be observed ramping up.  Aiming outward from the origin
        // works regardless of where the player spawned.  Kept in the shipped
        // build: it is the only scenario that exercises the warning path, and
        // the self-test surface is documented in README.
        else if (action == 16){
            g_in.mouseValid = true;
            g_in.mouseX = g_snakes[g_playerIdx].x * 3.0f;
            g_in.mouseY = g_snakes[g_playerIdx].y * 3.0f;
        }
        // action 17: cinematic launch clip.  HUD off, badge on, camera drifting.
        // The player snake is steered toward food so the scene has something
        // happening in it; boost is toggled in a slow rhythm so the trail and
        // the body pulse both appear on camera.
        else if (action == 17){
            g_cine = true;
            g_cineT += DT;
            aimAtNearestOrb(g_snakes[g_playerIdx]);
            float cyc = fmodf(g_cineT, 5.0f);
            g_in.boost = (cyc > 2.2f && cyc < 4.1f);
        }
        // action 15: steering-response probe.  Hold the mouse perfectly still,
        // then at frame 30 inject one large flick, then let go.  Printed to the
        // log so the response curve can be compared before/after a tuning
        // change instead of being judged by feel.
        else if (action == 15){
            // A real flick spans many frames.  Simulate the cursor actually
            // travelling `travel` screen pixels per frame for 12 frames
            // (~200 ms), feeding the same expression WM_MOUSEMOVE uses.
            // --probe-px multiplies the baseline 26 px/frame of travel.
            const float base = 26.0f;
            if (f >= 30 && f < 42){
                float travel = base * ((g_probePx > 0.0f) ? g_probePx : 1.0f);
                g_turnRaw = clampf(travel / (base / g_sensMouse), -1.0f, 1.0f);
            }
            if (g_state == 1){
                float d = g_snakes[g_playerIdx].ang - g_probeAng0;
                while (d >  PI) d -= 2.0f * PI;
                while (d < -PI) d += 2.0f * PI;
                if (f == 30) g_probeAng0 = g_snakes[g_playerIdx].ang;
                if (f >= 30 && (f - 30) % 6 == 0){
                    printf("probe f=%3d  dAng=%7.4f rad  cmd=%6.3f  turn=%6.3f\n",
                           f - 30, d, g_turnCmd, g_snakes[g_playerIdx].turn);
                }
            }
        }
        if (g_state == 1) stepSim(DT);
        else { g_stateT += DT; g_menuT += DT; updateParticles(DT); }
    }
    // If the player died in action 5, let the death animation breathe.
    if (action == 5 && g_state == 2) g_stateT = 0.5f;

    render();
    // At scale 1 the framebuffer is exactly VW x VH and goes straight to the
    // BMP writer.  At scale 2 it is RW x RH and is box-filtered back down to
    // the logical size, which is exactly what the on-screen HALFTONE stretch
    // does - so the saved image shows what the player actually sees.
    if (g_renderScale == 1){
        writeBMP(outBmp, g_fb.px.data(), VW, VH);
    } else {
        std::vector<u32> ds((size_t)VW * VH);
        for (int y = 0; y < VH; y++){
            for (int x = 0; x < VW; x++){
                int r = 0, g = 0, b = 0;
                for (int j = 0; j < g_renderScale; j++){
                    const u32* row = &g_fb.px[(size_t)(y * g_renderScale + j) * RW];
                    for (int i = 0; i < g_renderScale; i++){
                        u32 c = row[x * g_renderScale + i];
                        r += cr(c); g += cg(c); b += cb(c);
                    }
                }
                int n = g_renderScale * g_renderScale;
                ds[(size_t)y * VW + x] = rgb(r / n, g / n, b / n);
            }
        }
        writeBMP(outBmp, ds.data(), VW, VH);
    }

    Snake& p = g_snakes[g_playerIdx];
    int alive = 0, orbs = 0;
    for (int i = 0; i < MAX_SNAKES; i++) if (g_snakes[i].alive) alive++;
    for (int i = 0; i < MAX_ORBS; i++) if (g_orbs[i].alive) orbs++;
    char line[512];
    sprintf(line, "wrote %s  t=%.1fs  state=%d  mass=%d  rank=%d/%d  kills=%d  bodies=%d  orbs=%d(+%d)  parts=%d  seed=%u",
            outBmp, g_time, g_state, (int)p.mass, g_rank, g_alive, p.kills, alive, orbs, orbs - g_orbCountPre, MAX_PARTS, g_rngState);
    FILE* log = fopen("snake_selftest.txt", "w");
    if (log){ fputs(line, log); fputc('\n', log); fclose(log); }
    // also emit on the inherited stdout when there is one
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut && hOut != INVALID_HANDLE_VALUE){
        DWORD wr = 0;
        std::string s = std::string(line) + "\n";
        WriteFile(hOut, s.c_str(), (DWORD)s.size(), &wr, 0);
    }
}

// Deterministic launch-clip recorder.
//
// Renders the cinematic scenario tick by tick and writes one BMP per frame plus
// a WAV of the mixed audio.  Everything runs off the game's own simulation and
// mixer - no screen capture, no sound-card capture - so the clip is identical
// run to run, never drops a frame, and its audio is sample-locked to the video.
static void writeWav(const char* path, const std::vector<short>& pcm){
    FILE* f = fopen(path, "wb");
    if (!f) return;
    unsigned int dataBytes = (unsigned int)(pcm.size() * sizeof(short));
    unsigned int chunk = 36 + dataBytes;
    unsigned short ch = 1, bits = 16;
    unsigned int sr = (unsigned int)AUD_SR;
    unsigned int byteRate = sr * ch * bits / 8;
    unsigned short align = (unsigned short)(ch * bits / 8);
    fwrite("RIFF", 1, 4, f); fwrite(&chunk, 4, 1, f); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    unsigned int fmtLen = 16; fwrite(&fmtLen, 4, 1, f);
    unsigned short pcmTag = 1; fwrite(&pcmTag, 2, 1, f);
    fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f);
    fwrite(&byteRate, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&dataBytes, 4, 1, f);
    if (dataBytes) fwrite(pcm.data(), 1, dataBytes, f);
    fclose(f);
}

static void clipRender(const char* outDir, float seconds, int scale){
    // writeBMP/writeWav fopen their target directly and give up silently when
    // the path does not resolve, so the directory has to exist up front -
    // otherwise the run reports a full frame count having written nothing.
    CreateDirectoryA(outDir, NULL);

    fontInit();
    g_rngState = 12345u;
    g_mouseMode = 0;
    g_sensTurn = 1.0f;
    langLoad();
    settingsLoad();
    g_mouseMode = 0;
    g_sensTurn = 1.0f;
    setRenderScale(scale);
    g_fb.alloc();

    // Same setup the cinematic self-test scenario uses.
    g_menuSkin = 3; startMatch(3); g_state = 1;
    g_cine = true; g_cineT = 0.0f; g_menuT = 0.0f;

    // Music and SFX must be live for the mix to contain anything.
    audioInit();
    g_audioMuted = false;

    const int   frames    = (int)(seconds / DT + 0.5f);
    const int   perFrame  = (int)((double)AUD_SR * DT + 0.5);   // 367 @22050 Hz
    std::vector<short> pcm;
    pcm.reserve((size_t)frames * perFrame);
    std::vector<u32> ds((size_t)VW * VH);
    std::vector<short> buf(perFrame);

    for (int f = 0; f < frames; f++){
        g_menuT += DT;
        g_in.boost = false;
        g_cineT += DT;
        aimAtNearestOrb(g_snakes[g_playerIdx]);
        float cyc = fmodf(g_cineT, 5.0f);
        g_in.boost = (cyc > 2.2f && cyc < 4.1f);

        if (g_state == 1) stepSim(DT);
        else { g_stateT += DT; updateParticles(DT); }

        render();

        // Downsample to the logical size exactly as the on-screen HALFTONE
        // stretch does, so the clip matches what a player sees at this scale.
        const u32* src;
        if (g_renderScale == 1) src = g_fb.px.data();
        else {
            for (int y = 0; y < VH; y++)
                for (int x = 0; x < VW; x++){
                    int r = 0, g = 0, b = 0;
                    for (int j = 0; j < g_renderScale; j++){
                        const u32* row = &g_fb.px[(size_t)(y * g_renderScale + j) * RW];
                        for (int i = 0; i < g_renderScale; i++){
                            u32 c = row[x * g_renderScale + i];
                            r += cr(c); g += cg(c); b += cb(c);
                        }
                    }
                    int n = g_renderScale * g_renderScale;
                    ds[(size_t)y * VW + x] = rgb(r / n, g / n, b / n);
                }
            src = ds.data();
        }
        char name[512];
        sprintf(name, "%s/f%05d.bmp", outDir, f);
        writeBMP(name, src, VW, VH);

        audFill(buf.data(), perFrame);
        pcm.insert(pcm.end(), buf.begin(), buf.end());
    }

    char wav[512];
    sprintf(wav, "%s/audio.wav", outDir);
    writeWav(wav, pcm);

    char line[512];
    sprintf(line, "clip: %d frames (%dx%d) + %d ms audio -> %s\n",
            frames, VW, VH, (int)(pcm.size() * 1000 / AUD_SR), outDir);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut && hOut != INVALID_HANDLE_VALUE){
        DWORD wr = 0;
        WriteFile(hOut, line, (DWORD)strlen(line), &wr, 0);
    }
}

// applyFullscreen lives here but is called from part04c_i18n_state.h too, so it
// is forward-declared there.  Toggling from the title bar has to persist the
// same way F11 does, or the window would come back windowed after a restart
// despite the player having gone fullscreen.
static void settingsSave();
static void toggleFullscreenPersist(){
    applyFullscreen(!g_fullscreen);
    settingsSave();
}

// ---------------------------------------------------------------- window
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp){
    switch (msg){
    case WM_CREATE:
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        // Sole painter. The loop has already rendered + composed into g_backdc,
        // so this is a pure memory-to-screen blit with no draw work and no
        // chance of a blank intermediate frame.
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        if (!g_backdc) updateLayout();
        if (g_backdc) BitBlt(hdc, 0, 0, rc.right, rc.bottom, g_backdc, 0, 0, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        updateLayout();
        return 0;
    // ---- title-bar buttons
    //
    // The caption's own maximise box is turned into a FULLSCREEN toggle rather
    // than a window zoom: a "maximised" window here would still be a 1280x720
    // image floating inside a frame with a title bar, which is strictly worse
    // than the borderless fill the game already knows how to do.  The click is
    // caught before DefWindowProc can act on it, so the button still animates
    // and hovers normally - it just means something more useful.
    case WM_NCLBUTTONDOWN:
        // Only the system menu box and the buttons matter; everything else in
        // the caption must fall through so the window stays draggable.
        if (wp == HTMAXBUTTON){ toggleFullscreenPersist(); return 0; }
        if (wp == HTMINBUTTON){ ShowWindow(hwnd, SW_MINIMIZE); return 0; }
        if (wp == HTCLOSE){ PostMessageA(hwnd, WM_CLOSE, 0, 0); return 0; }
        break;
    case WM_NCLBUTTONDBLCLK:
        // Double-clicking the caption is the other habitual "make it big"
        // gesture, so it gets the same meaning as the maximise box.
        if (wp == HTCAPTION){ toggleFullscreenPersist(); return 0; }
        break;
    case WM_SYSCOMMAND:
        // Alt+Space -> Maximize, and any other path that asks for a zoom.
        if ((wp & 0xFFF0) == SC_MAXIMIZE){ toggleFullscreenPersist(); return 0; }
        if ((wp & 0xFFF0) == SC_RESTORE && g_fullscreen){
            applyFullscreen(false); settingsSave(); return 0;
        }
        break;
    case WM_MOUSEMOVE: {
        int mx = (short)LOWORD(lp), my = (short)HIWORD(lp);
        float lxf = (float)(mx - g_offX) / ((float)g_drawW / VW);
        float lyf = (float)(my - g_offY) / ((float)g_drawH / VH);
        float wx = s2wx(lxf);
        float wy = s2wy(lyf);
        if (g_state == 3 && g_sliderRow >= 0 && g_mouseDown){
            // Dragging a slider knob: keep setting the value from the pointer
            // position until the button comes up.  Uses the same logical-space
            // conversion as the press, or a drag at any window size would jump.
            const int* b = g_setBarRect[g_sliderRow];
            if (b[2] > b[0]){
                float f = clampf((lxf - (float)(b[0] + 6)) /
                                 (float)(b[2] - b[0] - 12), 0.0f, 1.0f);
                settingsSetFrac(g_sliderRow, f);
            }
            g_in.mouseX = wx; g_in.mouseY = wy; g_in.mouseValid = true;
            return 0;
        }
        if (g_mouseMode == 1){
            // Relative mode: the cursor's displacement since the last event
            // becomes a TURN RATE COMMAND, not an accumulated angle.  Horizontal
            // movement is the main steering axis and vertical adds a little, so
            // a diagonal drag curves rather than snapping.  Dividing by g_zoom
            // converts the world-space delta back to screen pixels, which keeps
            // the feel constant however far the camera is zoomed out.
            float dx = wx - g_in.mouseX;
            float dy = wy - g_in.mouseY;
            if (g_state == 1){
                float scr = (dx + dy * 0.35f) * g_zoom;
                // Cursor travel needed for FULL turn rate, in screen pixels per
                // frame.  26 px at 60 Hz is ~1560 px/s, putting a screen-width
                // sweep at roughly half a turn per second - fast enough to dodge,
                // slow enough to aim.  The sensitivity slider scales this
                // distance inversely, so raising sensitivity means less travel
                // is needed to reach full rate.
                const float MOUSE_FULL_RATE_PX = 26.0f;
                g_turnRaw = clampf(scr / (MOUSE_FULL_RATE_PX / g_sensMouse),
                                   -1.0f, 1.0f);
            }
        }
        g_in.mouseX = wx;
        g_in.mouseY = wy;
        g_in.mouseValid = true;
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int mx = (short)LOWORD(lp), my = (short)HIWORD(lp);        // Every published UI rect (settings rows, pause rows, the title's
        // SETTINGS button, ...) is in LOGICAL 1280x720 design space, while the
        // message carries raw CLIENT pixels.  Hit-testing one against the other
        // only lines up when the window happens to be exactly VW x VH at offset
        // zero - at any other size every click lands somewhere else, which is
        // what made the settings screen look keyboard-only.  Convert once, here,
        // and use lx/ly for every hit test below.
        float lxf = (float)(mx - g_offX) / ((float)g_drawW / VW);
        float lyf = (float)(my - g_offY) / ((float)g_drawH / VH);
        int lx = (int)lxf, ly = (int)lyf;
        g_in.mouseX = s2wx(lxf);
        g_in.mouseY = s2wy(lyf);
        g_in.mouseValid = true;
        g_mouseDown = true;
        g_in.boost = true;
        sndBoostOn();
        if (g_state == 3){
            // Hit-test against the rects the renderer published this frame, so
            // a click can never land on a different row than the one drawn under
            // the cursor.  Clicking an already-selected row advances it, which
            // is what people expect from a list of toggles; clicking a slider
            // track jumps the value straight to where they clicked.
            int row = -1;
            for (int i = 0; i < SR_COUNT; i++){
                const int* r = g_setRowRect[i];
                if (lx >= r[0] && lx <= r[2] && ly >= r[1] && ly <= r[3]){ row = i; break; }
            }
            // A click on a section heading selects that block's first row, so
            // the five groups are targets in their own right.
            if (row < 0)
                for (int s = 0; s < SEC_COUNT; s++){
                    const int* h = g_setHeadRect[s];
                    if (lx >= h[0] && lx <= h[2] && ly >= h[1] && ly <= h[3]){
                        g_setRow = SET_SECTIONS[s].first;
                        sndClick();
                        break;
                    }
                }
            if (row >= 0){
                const int* b = g_setBarRect[row];
                bool onBar = (b[2] > b[0] &&
                              lx >= b[0] && lx <= b[2] && ly >= b[1] && ly <= b[3]);
                if (onBar){
                    float f = clampf((float)(lxf - (b[0] + 6)) /
                                     (float)(b[2] - b[0] - 12), 0.0f, 1.0f);
                    g_setRow = row;
                    settingsSetFrac(row, f);
                    g_sliderRow = row;      // keep scrubbing until the button is up
                    sndClick();
                } else {
                    // A click on a discrete row BOTH selects it and steps it.
                    //
                    // The earlier rule ("first click selects, second advances")
                    // made every toggle feel dead: clicking FULLSCREEN or
                    // COLOUR VISION once appeared to do nothing, because the
                    // click was spent on selection.  Selecting and stepping in
                    // one gesture is what a list of switches is expected to do,
                    // and it is also what the arrow keys already do once the row
                    // is focused - so the two input paths now agree.
                    g_setRow = row;
                    settingsAdjust(+1);
                    sndClick();
                }
                if (g_quitSettings){
                    g_quitSettings = false;
                    // Returning to wherever settings was opened from: the pause
                    // menu if a run is in progress, otherwise the title screen.
                    g_state = g_settingsFromPause ? 4 : 0;
                    g_settingsFromPause = false;
                    g_sliderRow = -1;
                    if (g_state == 0) g_menuTabT = g_menuT;
                }
            }
            // Do NOT clear g_mouseDown here: a slider that was just grabbed
            // needs the button to stay "held" so WM_MOUSEMOVE keeps scrubbing
            // it.  It is cleared in WM_LBUTTONUP.
            if (g_sliderRow < 0){ g_mouseDown = false; g_in.boost = false; }
            return 0;
        }
        // ---- pause menu: every entry is clickable, including the confirmation
        if (g_state == 4){
            if (g_confirmQuit){
                if (g_confirmBtnsValid){
                    for (int i = 0; i < 2; i++){
                        const int* r = g_confirmBtnRect[i];
                        if (lx >= r[0] && lx <= r[2] && ly >= r[1] && ly <= r[3]){
                            g_pauseRow = i;
                            pauseActivate();
                            break;
                        }
                    }
                }
            } else {                for (int i = 0; i < PR_COUNT; i++){
                    const int* r = g_pauseRect[i];
                    if (lx >= r[0] && lx <= r[2] && ly >= r[1] && ly <= r[3]){
                        g_pauseRow = i;
                        pauseActivate();
                        break;
                    }
                }
            }
            g_mouseDown = false; g_in.boost = false;
            return 0;
        }
        if (g_state == 0){
            // The SETTINGS button opens the settings screen without starting a
            // match, so the player can read the menu in their own language.
            const int* r = g_setBtnRect;
            if (r[2] > r[0] && lx >= r[0] && lx <= r[2] && ly >= r[1] && ly <= r[3]){
                g_state = 3; g_setRow = 0; g_settingsFromPause = false; sndClick();
                g_mouseDown = false; g_in.boost = false; return 0;
            }

            // Click a skin tile to pick it.  The tile grid wraps into rows and
            // scrolls, so the geometry comes from the renderer's published
            // values rather than a recomputed guess - a hardcoded single row
            // here silently stopped matching the moment the list wrapped.
            {
                int hit = -1;
                for (int r = 0; r < g_skinVisible; r++){
                    int row = g_skinScroll + r;
                    if (row >= g_skinRows) break;
                    int cy = g_skinBaseY + r * g_skinRowH;
                    // Same band the renderer draws the card in: y-6 .. y+54.
                    if (ly < cy - 10 || ly > cy + 58) continue;
                    for (int c = 0; c < g_skinPerRow; c++){
                        int i = row * g_skinPerRow + c;
                        if (i >= SKIN_COUNT) break;
                        int x = g_skinX0 + c * (g_skinCW + g_skinGap);
                        if (lx >= x - 8 && lx <= x + g_skinCW + 8){ hit = i; break; }
                    }
                    if (hit >= 0) break;
                }
                if (hit >= 0){
                    // A click on a tile only ever selects it.  Starting the
                    // match from here too made the first click on the
                    // already-selected tile launch the game instead of
                    // confirming the choice, which reads as a misfire; the play
                    // prompt and Enter are the explicit ways in.
                    g_menuSkin = hit;
                    settingsSave();
                    sndClick();
                    g_mouseDown = false; g_in.boost = false;
                    SetCapture(hwnd);
                    return 0;
                }
            }
            g_state = 1; g_stateT = 0;
            startMatch(g_menuSkin);
            sndStart();
        } else if (g_state == 2){
            g_state = 1; g_stateT = 0;
            startMatch(g_menuSkin);
            sndStart();
        }
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONUP:
        g_mouseDown = false;
        g_in.boost = false;
        g_sliderRow = -1;
        ReleaseCapture();
        return 0;
    case WM_KEYDOWN: {
        bool rep = (lp & (1 << 30)) != 0;
        if (wp == 'M' && !rep){ audioToggleMute(); return 0; }
        if (wp == VK_F11 && !rep){ toggleFullscreenPersist(); return 0; }
        // ---- settings screen owns every key while it is up
        if (g_state == 3){
            // Leaving settings returns to wherever it was opened from.  Opening
            // it mid-run used to drop the player onto the title screen, which
            // threw the match away.
            if (wp == VK_ESCAPE || (wp == VK_RETURN && g_setRow == SR_BACK)){
                g_state = g_settingsFromPause ? 4 : 0;
                g_settingsFromPause = false;
                g_sliderRow = -1;
                if (g_state == 0) g_menuTabT = g_menuT;
                sndClick();
                return 0;
            }
            if (!rep && wp == VK_UP)  { settingsMove(-1); sndClick(); return 0; }
            if (!rep && wp == VK_DOWN){ settingsMove(+1); sndClick(); return 0; }
            // Page keys hop a whole section: the four groups are addressable
            // directly instead of being a decoration on a long list.
            if (!rep && wp == VK_PRIOR){ settingsMoveSection(-1); sndClick(); return 0; }
            if (!rep && wp == VK_NEXT ){ settingsMoveSection(+1); sndClick(); return 0; }
            if (wp == VK_LEFT  || wp == 'A'){ settingsAdjust(-1); sndClick(); return 0; }
            if (wp == VK_RIGHT || wp == 'D'){ settingsAdjust(+1); sndClick(); return 0; }
            return 0;
        }
        // ---- pause menu owns every key while it is up
        if (g_state == 4){
            if (g_confirmQuit){
                // Only YES on the highlighted entry actually leaves.
                if (wp == VK_ESCAPE){ g_confirmQuit = false; sndClick(); return 0; }
                if (!rep && (wp == VK_LEFT  || wp == 'A')){ g_pauseRow = 0; sndClick(); return 0; }
                if (!rep && (wp == VK_RIGHT || wp == 'D')){ g_pauseRow = 1; sndClick(); return 0; }
                if (wp == VK_RETURN){
                    if (g_pauseRow == 0){ g_quit = true; }
                    else { g_confirmQuit = false; }
                    sndClick();
                    return 0;
                }
                return 0;
            }
            if (wp == VK_ESCAPE){ pauseResume(); sndClick(); return 0; }
            if (!rep && wp == VK_UP)  { pauseMove(-1); sndClick(); return 0; }
            if (!rep && wp == VK_DOWN){ pauseMove(+1); sndClick(); return 0; }
            if (wp == VK_RETURN){ pauseActivate(); return 0; }
            return 0;
        }
        // Esc no longer quits on the spot: it pauses, so a stray press can
        // never throw away a run that is still in progress.
        if (wp == VK_ESCAPE){
            if (g_state == 1) { pauseOpen(); sndClick(); return 0; }
            g_quit = true; return 0;
        }
        if (wp == 'R'){ g_state = 1; g_stateT = 0; startMatch(g_menuSkin); sndStart(); return 0; }
        if (wp == VK_SPACE){ if (!g_in.boost) sndBoostOn(); g_in.boost = true; return 0; }
        if (g_state == 0){
            // Menu keys are consumed here, before the in-game movement keys
            // below, otherwise LEFT/RIGHT would steer instead of changing the
            // skin.
            if (wp == VK_RETURN){ g_state = 1; g_stateT = 0; startMatch(g_menuSkin); sndStart(); return 0; }
            if (!rep && (wp == VK_UP || wp == VK_DOWN)){
                g_state = 3; g_setRow = 0; g_settingsFromPause = false; sndClick(); return 0;
            }
            // Skin is a separate row, so give it its own pair of keys rather
            // than making the player Tab between two focusable widgets.
            if (!rep && (wp == VK_LEFT  || wp == 'A')){ g_menuSkin = (g_menuSkin + SKIN_COUNT - 1) % SKIN_COUNT; settingsSave(); sndClick(); return 0; }
            if (!rep && (wp == VK_RIGHT || wp == 'D')){ g_menuSkin = (g_menuSkin + 1) % SKIN_COUNT; settingsSave(); sndClick(); return 0; }
            if (!rep && (wp == 'S' || wp == ',')){ g_state = 3; g_setRow = 0; g_settingsFromPause = false; sndClick(); return 0; }
            return 0;
        }
        if (g_state == 2){
            if (wp == VK_RETURN){ g_state = 1; g_stateT = 0; startMatch(g_menuSkin); sndStart(); return 0; }
            return 0;
        }
        // ---- in game
        if (wp == VK_LEFT || wp == 'A'){ g_in.left = true; return 0; }
        if (wp == VK_RIGHT || wp == 'D'){ g_in.right = true; return 0; }
        return 0;
    }
    case WM_KEYUP:
        if (wp == VK_SPACE) g_in.boost = false;
        if (wp == VK_LEFT || wp == 'A') g_in.left = false;
        if (wp == VK_RIGHT || wp == 'D') g_in.right = false;
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)lp;
        mm->ptMinTrackSize.x = 640; mm->ptMinTrackSize.y = 400;
        return 0;
    }
    case WM_DESTROY:
        g_quit = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmdLine, int){
    // ---- "--lang xx" forces a language, overriding the saved ini setting.
    // Used by the screenshot harness to render every language without having
    // to rewrite snake_arena.ini between runs.
    if (lpCmdLine){
        const char* lp = strstr(lpCmdLine, "--lang");
        if (lp){
            lp += 6;
            while (*lp == ' ') lp++;
            char code[8] = {0};
            int i = 0;
            while (*lp && *lp != ' ' && i < 7) code[i++] = *lp++;
            code[i] = 0;
            for (int k = 0; k < LANG_COUNT; k++){
                if (strcmp(code, LANGS[k].code) == 0){ g_lang = k; g_langForced = true; break; }
            }
        }
    }

    // ---- launch-clip recorder:  Snake.exe --clip DIR [seconds] [--scale N]
    // Must be tested before --shot: "--clip" and "--shot" are distinct, but the
    // trailing "--scale" parser below belongs to the shot path.
    if (lpCmdLine && strstr(lpCmdLine, "--clip")){
        char dir[256] = "clip";
        float secs = 15.0f;
        int scale = 1;
        const char* p = strstr(lpCmdLine, "--clip");
        p += 6;
        while (*p == ' ') p++;
        int n = 0;
        while (*p && *p != ' ' && n < 250) dir[n++] = *p++;
        dir[n] = 0;
        while (*p == ' ') p++;
        if (*p) secs = (float)atof(p);
        const char* sp = strstr(lpCmdLine, "--scale");
        if (sp){ sp += 7; while (*sp == ' ') sp++; scale = atoi(sp); }
        if (scale < 1) scale = 1;
        if (scale > 2) scale = 2;
        clipRender(dir, secs, scale);
        return 0;
    }

    // ---- headless self-test:  Snake.exe --shot out.bmp [seconds] [action]
    if (lpCmdLine && strstr(lpCmdLine, "--shot")){
        char file[256] = "shot.bmp";
        float secs = 4.0f; int action = 0;
        const char* p = strstr(lpCmdLine, "--shot");
        p += 6;
        while (*p == ' ') p++;
        int n = 0;
        while (*p && *p != ' ' && n < 250) file[n++] = *p++;
        file[n] = 0;
        while (*p == ' ') p++;
        if (*p){ secs = (float)atof(p); while (*p && *p != ' ') p++; while (*p == ' ') p++; if (*p) action = atoi(p); }
        // optional "--scale N" / "--probe-px F" trailing tokens.  Both are
        // searched for independently so they work in any order relative to
        // "--shot NAME SECONDS ACTION".
        const char* sp = strstr(lpCmdLine, "--scale");
        if (sp){ sp += 7; while (*sp == ' ') sp++; g_shotScale = atoi(sp); }
        const char* pp = strstr(lpCmdLine, "--probe-px");
        if (pp){ pp += 10; while (*pp == ' ') pp++; g_probePx = (float)atof(pp); }
        const char* sr = strstr(lpCmdLine, "--setrow");
        if (sr){ sr += 8; while (*sr == ' ') sr++; g_shotRow = atoi(sr); }
        selfTest(file, secs, action);
        return 0;
    }

    // ---- live audio stream test:  Snake.exe --audiotest [seconds]
    // Drives the REAL waveOut device through the REAL audio thread and reports
    // how many buffers land per second.  This is the only way to catch a
    // stalled stream: the offline --audio path below calls audFill() directly
    // and never exercises the buffer-recycling logic in audThread().
    // NOTE: this must be tested BEFORE --audio, because strstr("--audiotest",
    // "--audio") matches - "--audio" is a prefix of "--audiotest".
    if (lpCmdLine && strstr(lpCmdLine, "--audiotest")){
        float secs = 6.0f;
        const char* p = strstr(lpCmdLine, "--audiotest");
        p += 11;
        while (*p == ' ') p++;
        if (*p) secs = (float)atof(p);
        if (secs < 2.0f) secs = 2.0f;

        HANDLE ho = GetStdHandle(STD_OUTPUT_HANDLE);
        char msg[512];
        #define AUDIOTEST_SAY(s) do { if (ho && ho != INVALID_HANDLE_VALUE){ DWORD wr_ = 0; \
            WriteFile(ho, (s), (DWORD)strlen(s), &wr_, 0); } } while (0)

        if (!audioInit()){
            AUDIOTEST_SAY("audiotest: audioInit FAILED (no sound device) - SKIPPED\n");
            return 0;
        }

        // Healthy rate: sample rate / samples-per-buffer.
        double perSec = (double)AUD_SR / (double)AUD_BUF;
        sprintf(msg, "audiotest: sr=%d buf=%d bufs=%d -> expect ~%.0f buffers/sec\n",
                AUD_SR, AUD_BUF, AUD_BUFS, perSec);
        AUDIOTEST_SAY(msg);

        int whole = (int)secs;
        long prev = 0;
        int stalls = 0;
        for (int s = 0; s < whole; s++){
            Sleep(1000);
            long now = InterlockedCompareExchange(&g_audioWrites, 0, 0);
            long delta = now - prev;
            prev = now;
            bool bad = (delta < perSec * 0.25);
            if (bad) stalls++;
            sprintf(msg, "  t=%2ds  buffers=%3ld%s\n", s + 1, delta,
                    bad ? "   <-- STALLED" : "");
            AUDIOTEST_SAY(msg);
        }

        long total = InterlockedCompareExchange(&g_audioWrites, 0, 0);
        sprintf(msg, "audiotest: %ld buffers, %.2fs of audio queued, %d stalled second(s) -> %s\n",
                total, (double)total * AUD_BUF / AUD_SR, stalls,
                stalls == 0 ? "PASS (stream continuous)" : "FAIL (stream stalled)");
        AUDIOTEST_SAY(msg);
        #undef AUDIOTEST_SAY
        audioShutdown();
        return stalls == 0 ? 0 : 1;
    }

    // ---- offline audio render:  Snake.exe --audio out.raw [seconds] [mode]
    // Renders the soundtrack straight through the mixer, with no sound device
    // involved, so the waveform can be inspected on a machine with no audio
    // (and by CI).  mode 0 = title/idle, 1 = playing, 2 = boosting.
    if (lpCmdLine && strstr(lpCmdLine, "--audio")){
        char file[256] = "audio.raw";
        float secs = 3.0f; int mode = 1;
        const char* p = strstr(lpCmdLine, "--audio");
        p += 7;
        while (*p == ' ') p++;
        int n = 0;
        while (*p && *p != ' ' && n < 250) file[n++] = *p++;
        file[n] = 0;
        while (*p == ' ') p++;
        if (*p){ secs = (float)atof(p); while (*p && *p != ' ') p++; while (*p == ' ') p++; if (*p) mode = atoi(p); }

        // Force the engine "on" without touching waveOut.
        g_audioOk = true;
        g_audioMuted = false;
        if (mode == 2) g_musicTempo = 1.18f; else g_musicTempo = 1.0f;

        FILE* af = fopen(file, "wb");
        if (!af){ return 1; }
        const int BLK = 2048;
        std::vector<short> buf(BLK);
        long long total = (long long)(secs * AUD_SR);
        long long done = 0;
        // Fire a representative spread of effects so the render exercises the
        // SFX voices too, not just the music bed.
        while (done < total){
            int nn = BLK;
            if (total - done < nn) nn = (int)(total - done);
            // schedule a few one-shots at fixed offsets
            double tSec = (double)done / AUD_SR;
            static const double cues[] = { 0.10, 0.55, 1.05, 1.60, 2.10, 2.60 };
            static const int    ck[]   = { 0, 1, 3, 2, 5, 4 };
            for (int ci = 0; ci < 6; ci++){
                double c = cues[ci];
                if (tSec <= c && tSec + (double)nn / AUD_SR > c){
                    if      (ck[ci] == 0) sndEat(12.0f);
                    else if (ck[ci] == 1) sndBigEat();
                    else if (ck[ci] == 2) sndKill();
                    else if (ck[ci] == 3) sndClick();
                    else if (ck[ci] == 4) sndStart();
                    else                  sndBoostOn();
                }
            }
            audFill(buf.data(), nn);
            fwrite(buf.data(), sizeof(short), nn, af);
            done += nn;
        }
        fclose(af);

        char msg[256];
        sprintf(msg, "wrote %s  %.2fs  %lld samples  mode=%d  tempo=%.2f  sr=%d\n",
                file, secs, total, mode, g_musicTempo, AUD_SR);
        HANDLE ho = GetStdHandle(STD_OUTPUT_HANDLE);
        if (ho && ho != INVALID_HANDLE_VALUE){ DWORD wr = 0; WriteFile(ho, msg, (DWORD)strlen(msg), &wr, 0); }
        return 0;
    }

    fontInit();
    // Settings must load BEFORE the framebuffer is sized: settingsLoad()
    // applies the saved quality level, which changes RW/RH, and a buffer
    // allocated at the old geometry would be overrun by every draw call.
    langLoad();
    settingsLoad();
    g_fb.alloc();

    WNDCLASSEXA wc = {0};
    wc.cbSize = sizeof(wc);
    wc.style = 0;   // no CS_OWNDC (we never keep a window DC); no CS_*REDRAW
                    // (a resize is handled explicitly by updateLayout)
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    wc.hbrBackground = 0;   // never erase: WM_PAINT always covers the whole
                            // client area from the back buffer
    wc.lpszClassName = "SnakeArenaWnd";
    RegisterClassExA(&wc);

    RECT rc = {0, 0, g_winW, g_winH};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowExA(0, "SnakeArenaWnd", "SNAKE ARENA", WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                             0, 0, hInst, 0);
    if (!g_hwnd) return 1;

    HDC screen = GetDC(0);
    g_memdc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = VW;
    bi.bmiHeader.biHeight = -VH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    g_bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &g_dibBits, 0, 0);
    ReleaseDC(0, screen);
    SelectObject(g_memdc, g_bmp);

    // Build the back buffer before anything can paint.
    updateLayout();
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    // Honour the saved fullscreen flag.  settingsLoad() only reads it into
    // g_fullscreen; nothing applied it, so a player who quit while fullscreen
    // always came back to a windowed frame even though the ini said otherwise.
    // applyFullscreen() returns early when the state already matches, so this is
    // a no-op on a windowed boot.
    if (g_fullscreen) applyFullscreen(true);
    // NOTE: do NOT SetTimer(hwnd,1,1,0) here. WM_TIMER is a low-priority
    // generated message and Windows only synthesises WM_PAINT when the message
    // queue is otherwise empty. A 1ms timer never lets the queue drain, so
    // WM_PAINT was starved (measured: 116 WM_TIMER vs 1 WM_PAINT in 3s) and the
    // window stayed black while UpdateWindow's single paint was all it ever got.

    // Build the arena (startMatch sets g_state = 1) and then decide which
    // screen we actually open on. The default MUST be the title screen: only an
    // explicit "--play" token starts a live match. Note lpCmdLine can be a
    // non-null empty string, so test for the token rather than for emptiness.
    bool wantPlay = false;
    if (lpCmdLine){
        for (const char* q = lpCmdLine; *q; q++){
            if (strncmp(q, "--play", 6) == 0){ wantPlay = true; break; }
        }
    }
    startMatch(g_menuSkin);
    g_state = wantPlay ? 1 : 0;
    g_stateT = 0;

    // Language and settings were already restored before the framebuffer was
    // sized (see fontInit above), so nothing to do here.

    // Start the procedural soundtrack.  If there is no sound device this just
    // leaves g_audioOk false and every audio call becomes a cheap no-op, so the
    // headless self-tests and silent machines still work.
    audioInit();
    // "--flick N" runs the real window loop for N frames while auditing how
    // many of them were predominantly black (a flicker).
    if (strstr(lpCmdLine, "--flick")){
        g_flickFrames = 0;
        g_flickLimit = 600;
        const char* fp = strstr(lpCmdLine, "--flick");
        fp += 7;
        while (*fp == ' ') fp++;
        if (*fp) g_flickLimit = atoi(fp);
        if (g_flickLimit < 10) g_flickLimit = 600;
    }

    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);
    double acc = 0.0;

    while (!g_quit){
        MSG msg;
        while (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)){
            if (msg.message == WM_QUIT){ g_quit = true; break; }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (g_quit) break;

        QueryPerformanceCounter(&now);
        double el = (double)(now.QuadPart - prev.QuadPart) / (double)freq.QuadPart;
        prev = now;
        if (el > 0.25) el = 0.25;
        acc += el;

        int guard = 0;
        while (acc >= DT && guard++ < 6){
            acc -= DT;
            g_stateT += DT;
            if (g_state == 0){ g_menuT += DT; updateParticles(DT); }
            else if (g_state == 1){ stepSim(DT); }
            // Paused (4) and settings (3) must NOT advance the simulation: the
            // player is reading a menu, and a snake that keeps moving while
            // they do would kill them for changing a volume slider.  Particles
            // still animate so the frozen scene does not look broken.
            else { updateParticles(DT); }
        }

        // Compose the new frame into the back buffer, then ask the window to
        // repaint. WM_PAINT does the single blit - so there is exactly ONE
        // painter and nothing can race it (that race was the flicker).
        present();
        InvalidateRect(g_hwnd, 0, FALSE);

        // --- frame rate ----------------------------------------------------
        // Averaged over half a second so the number is readable instead of
        // flickering on every frame's jitter.
        g_fpsAccum += el; g_fpsFrames++;
        if (g_fpsAccum >= 0.5){
            g_fpsValue = (float)(g_fpsFrames / g_fpsAccum);
            g_fpsAccum = 0.0; g_fpsFrames = 0;
        }

        // --- flicker audit -------------------------------------------------
        // Sample the composed back buffer (what was actually just shown) and
        // count frames that are predominantly the black erase colour. A healthy
        // frame is never all-black once the game is drawing anything.
        if (g_flickFrames >= 0){
            int blk = 0, tot = 0;
            for (int y = 60; y < VH - 60; y += 37){
                for (int x = 60; x < VW - 60; x += 41){
                    // g_fb.get() maps logical coords onto the (possibly scaled)
                    // framebuffer, so this audit works at any render scale.
                    u32 c = g_fb.get(x, y);
                    tot++;
                    if (cr(c) < 6 && cg(c) < 6 && cb(c) < 6) blk++;
                }
            }
            if (tot > 0 && (float)blk / (float)tot > 0.98f) g_flickBlack++;
            g_flickFrames++;
            if (g_flickFrames >= g_flickLimit){
                char buf[256];
                sprintf(buf, "flick frames=%d blackFrames=%d\n", g_flickFrames, g_flickBlack);
                FILE* lf = fopen("flick_log.txt", "w");
                if (lf){ fputs(buf, lf); fclose(lf); }
                HANDLE ho = GetStdHandle(STD_OUTPUT_HANDLE);
                if (ho && ho != INVALID_HANDLE_VALUE){ DWORD wr = 0; WriteFile(ho, buf, (DWORD)strlen(buf), &wr, 0); }
                g_quit = true;
            }
        }
    }

    if (g_backdc) DeleteDC(g_backdc);
    if (g_backbmp) DeleteObject(g_backbmp);
    if (g_memdc) DeleteDC(g_memdc);
    if (g_bmp) DeleteObject(g_bmp);
    audioShutdown();
    return 0;
}

#endif
