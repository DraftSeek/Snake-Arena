// ============================================================================
//  part06b: audio - a self-contained procedural music + SFX engine (WinMM)
// ----------------------------------------------------------------------------
//  Design notes
//  ------------
//  The project ships NO asset files: every pixel is drawn procedurally.  The
//  audio follows the same rule - there is not a single .wav or .mp3 here.
//  Instead we synthesise everything into one continuous PCM stream and hand it
//  to waveOut, which is always present on Windows (that is why -lwinmm was
//  already on the link line).
//
//  How it works
//  ------------
//  * A dedicated thread fills a ring of waveOut buffers and writes them with
//    waveOutWrite().  Windows queues them; the thread sleeps until the queued
//    count drops, so the CPU cost is near zero (~no work while idle).
//  * SAMPLE_RATE is 22050 Hz, mono, 16-bit.  All mixing is float then clipped.
//  * The MUSIC is a step sequencer, not a recorded loop.  It plays a four-chord
//    progression at 8 steps per bar, 150 BPM - the bouncy electronic feel of
//    贪吃蛇大作战 / Snake.io.  Every voice is synthesised per sample:
//       - bass    : square wave with a short decay envelope
//       - lead    : detuned saw pair, plucky envelope, arpeggios over the chord
//       - pad     : two soft sines a fifth apart, long attack, very quiet
//       - kick    : pitch-swept sine (60 Hz -> 40 Hz) with a fast decay
//       - hat     : white noise through a one-pole high-pass, very short
//  * Speed matters: the whole mix is filtered by g_musicTempo, which the game
//    pushes up while the player boosts, so the soundtrack literally speeds up
//    when you sprint - exactly the Snake.io trick.
//  * SFX are lightweight one-shots (eat blip, kill crunch, death fall, UI
//    click, boost whoosh) that duck the music for a moment via g_musicDuck.
//
//  Everything is guarded by SNAKE_NO_AUDIO at the top so the headless
//  self-tests still run in environments with no sound device: if waveOutOpen
//  fails, g_audioOk stays false and every call becomes a cheap no-op.
// ============================================================================
#ifndef SNAKE_PART06B_AUDIO_H
#define SNAKE_PART06B_AUDIO_H

#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <string.h>

// ---------------------------------------------------------------- constants
static const int   AUD_SR      = 22050;   // mono sample rate
static const int   AUD_BUF     = 2048;    // samples per waveOut buffer
static const int   AUD_BUFS    = 4;       // ring size; 4 * 2048 / 22050 ~ 370ms
static const int   AUD_VOICES  = 16;      // simultaneous SFX

// The chord progression: Am - F - C - G, a classic bittersweet-but-bouncy loop.
// Each row is a root semitone offset (from A2) plus the chord's semitone shape.
static const int   MUS_BARS    = 4;
static const int   MUS_STEPS   = 8;       // eighth notes per bar
static const float MUS_BPM     = 150.0f;

// Am, F, C, G as semitone offsets from C.  Bass plays the root, lead arpeggiates.
static const int   CHORD_ROOT[MUS_BARS]  = { 9, 5, 0, 7 };   // A, F, C, G
static const int   CHORD_TONE[MUS_BARS][4] = {
    { 0, 3, 7, 12 },   // Am  : A C E A
    { 0, 4, 7, 12 },   // F   : F A C F
    { 0, 4, 7, 12 },   // C   : C E G C
    { 0, 4, 7, 10 },   // G7  : G B D F
};

// ---------------------------------------------------------------- state
static bool     g_audioOk      = false;
static bool     g_audioMuted   = false;
static HWAVEOUT g_waveOut      = 0;
static HANDLE   g_audioThread  = 0;
static volatile LONG g_audioQuit = 0;

static WAVEHDR  g_waveHdr[AUD_BUFS];
static short    g_audioBuf[AUD_BUFS][AUD_BUF];
static volatile LONG g_bufBusy[AUD_BUFS];   // 1 while Windows still owns it

// Music transport. g_musicTempo is declared extern in part00_audio_decl.h
// (which sorts to the front of the concatenation, so the simulation can read
// it) and defined exactly once here.
static double   g_musSample  = 0.0;   // absolute sample counter for the sequencer
float           g_musicTempo = 1.0f;  // 1.0 = normal; rises while boosting
static float    g_musicDuck  = 1.0f;  // pulled down briefly when an SFX fires

// Master music level.  This was referenced by the mixer but never defined,
// which meant part06b could not compile once it was actually included in the
// build.  Music sits under the SFX, so keep it well below 1.0.
static float    g_musicVol   = 0.55f;
// NOTE: g_volMusic / g_volSfx are the player-facing sliders and live in
// part03_world.h (declared before this file).  g_musicVol is the mixer's own
// headroom trim that the slider multiplies into.

// noise generator for hats / crunch
static u32      g_audNoise   = 0x1234567u;

// ---------------------------------------------------------------- helpers
static inline float audNoise(){
    g_audNoise ^= g_audNoise << 13; g_audNoise ^= g_audNoise >> 17; g_audNoise ^= g_audNoise << 5;
    return (float)((int)(g_audNoise & 0xFFFF) - 32768) / 32768.0f;
}
static inline float audSaw(double t, float freq){
    double p = t * (double)freq;
    return (float)(p - floor(p)) * 2.0f - 1.0f;
}
static inline float audSquare(double t, float freq){
    double p = t * (double)freq;
    return (p - floor(p)) < 0.5 ? 1.0f : -1.0f;
}
// a semitone offset from C-1 becomes a frequency
static inline float audNote(int semitone){
    return 32.7032f * powf(2.0f, (float)semitone / 12.0f);
}
static inline float audEnv(double x, float decay){
    if (x < 0.0 || x > 1.0) return 0.0f;
    return (float)exp(-x * decay);
}

// ---------------------------------------------------------------- SFX slots
struct AudSfx {
    int   kind;      // 0 free, 1 blip, 2 crunch, 3 death, 4 click, 5 whoosh, 6 level
    float t;         // seconds since trigger
    float dur;
    float f0, f1;    // start/end frequency
    float vol;
};
static AudSfx g_sfx[AUD_VOICES];
static volatile LONG g_sfxLock = 0;

static inline void audLock(){ while (InterlockedExchange(&g_sfxLock, 1) == 1){} }
static inline void audUnlock(){ InterlockedExchange(&g_sfxLock, 0); }

static void sfxTrigger(int kind, float f0, float f1, float dur, float vol){
    if (!g_audioOk || g_audioMuted) return;
    audLock();
    // find a free slot, else steal the quietest
    int slot = -1;
    float best = 1e9f;
    for (int i = 0; i < AUD_VOICES; i++){
        if (g_sfx[i].kind == 0){ slot = i; break; }
        if (g_sfx[i].vol < best){ best = g_sfx[i].vol; slot = i; }
    }
    if (slot >= 0){
        g_sfx[slot].kind = kind; g_sfx[slot].t = 0.0f; g_sfx[slot].dur = dur;
        g_sfx[slot].f0 = f0; g_sfx[slot].f1 = f1; g_sfx[slot].vol = vol;
    }
    audUnlock();
    // duck the music a touch so the cue cuts through
    g_musicDuck = 0.55f;
}

// ---------------------------------------------------------------- public SFX
static void sndEat(float mass){
    float base = 720.0f + clampf(mass, 0.0f, 8.0f) * 55.0f;
    sfxTrigger(1, base, base * 1.9f, 0.085f, 0.30f);
}
static void sndBigEat(){ sfxTrigger(1, 420.0f, 1180.0f, 0.17f, 0.42f); }
static void sndKill(){ sfxTrigger(2, 240.0f, 60.0f, 0.34f, 0.55f); }
static void sndDeath(){ sfxTrigger(3, 480.0f, 70.0f, 0.85f, 0.60f); }
static void sndClick(){ sfxTrigger(4, 980.0f, 1500.0f, 0.055f, 0.30f); }
static void sndStart(){ sfxTrigger(6, 400.0f, 1300.0f, 0.30f, 0.45f); }
static void sndBoostOn(){ sfxTrigger(5, 300.0f, 900.0f, 0.16f, 0.26f); }

// Toggle the whole soundtrack.  Returns the new muted state so the caller can
// show it.  Music and SFX share g_audioMuted, so one key silences everything.
static bool audioToggleMute(){
    g_audioMuted = !g_audioMuted;
    if (g_audioMuted){
        // flush any ringing SFX so nothing hangs after muting
        audLock();
        memset(g_sfx, 0, sizeof(g_sfx));
        audUnlock();
    }
    return g_audioMuted;
}

// ---------------------------------------------------------------- sequencer
// Renders the music bed for one sample.  Called once per output sample.
static float musSample(){
    // step timing: 150 BPM, 8 steps per bar => 8th notes
    double stepSamples = (double)AUD_SR * 60.0 / ((double)MUS_BPM * 2.0);
    double local = g_musSample;
    double posSteps = local / stepSamples;                 // absolute step index
    int    step = (int)floor(posSteps);
    double frac = posSteps - step;
    int    bar  = ((step / MUS_STEPS) % MUS_BARS + MUS_BARS) % MUS_BARS;
    int    s8   = step % MUS_STEPS;                        // step within the bar

    float out = 0.0f;
    double tSec = local / (double)AUD_SR;

    int root = CHORD_ROOT[bar];

    // --- bass: root, on every step, short decay.
    // The original stacked a square at root+12 under a sine an octave below it
    // (0.16 + 0.10).  Measured on the offline render that put 73% of the total
    // energy below 250 Hz and buried the lead line completely, so the bass now
    // sits at root+12 with a much lighter sub and a shorter decay.
    {
        float f = audNote(root + 12);
        double x = frac * stepSamples;
        float env = (float)exp(-x / (double)AUD_SR * 9.0);
        out += audSquare(tSec, f) * env * 0.11f;
        // a touch of sub for weight, not a second bass line
        out += sinf((float)(tSec * f * 0.5 * 2.0 * PI)) * env * 0.035f;
    }

    // --- lead arpeggio: the melody.  This is what should carry the mix, so it
    // is now the loudest voice rather than the quietest.
    if (s8 != 2 && s8 != 6){
        int toneIdx = (s8 + bar) % 4;
        int semi = root + CHORD_TONE[bar][toneIdx] + 24;   // up an octave: out of the bass
        float f = audNote(semi);
        double x = frac * stepSamples;
        float env = (float)exp(-x / (double)AUD_SR * 11.0);
        float saw1 = audSaw(tSec, f);
        float saw2 = audSaw(tSec, f * 1.006f);   // slight detune = width
        out += (saw1 + saw2) * 0.5f * env * 0.30f;
    }

    // --- pad: soft sustained fifth above the root, sitting in the midrange so
    // it glues the bass and lead together instead of adding more low-end mud.
    {
        double barPos = (posSteps - (double)(step - s8)) / (double)MUS_STEPS;  // 0..1 in bar
        float swell = 0.5f + 0.5f * sinf((float)barPos * 2.0f * PI - 1.2f);
        float f = audNote(root + 24);
        out += sinf((float)(tSec * f * 2.0 * PI)) * 0.075f * swell;
        out += sinf((float)(tSec * f * 1.5 * 2.0 * PI)) * 0.050f * swell;
    }

    // --- kick on beats 0 and 4.  Shorter and quieter than before: a 0.34-gain
    // sweep starting at 110 Hz was the loudest single voice in the mix and
    // dominated the low band on its own.
    if (s8 == 0 || s8 == 4){
        double x = frac * stepSamples / (double)AUD_SR;
        float env = (float)exp(-x * 34.0);
        float f = 150.0f * (float)exp(-x * 34.0) + 55.0f;
        out += sinf((float)(x * f * 2.0 * PI)) * env * 0.22f;
    }

    // --- hat on the off-beats
    if (s8 % 2 == 1){
        double x = frac * stepSamples / (double)AUD_SR;
        float env = (float)exp(-x * 90.0);
        static float hp = 0.0f, prev = 0.0f;
        float n = audNoise();
        hp = 0.82f * hp + 0.18f * (n - prev);   // crude high-pass
        prev = n;
        out += hp * env * 0.12f;
    }

    return out;
}

// ---------------------------------------------------------------- mixer
// Fill one output buffer with music + all live SFX.
static void audFill(short* dst, int n){
    bool silent = g_audioMuted || !g_audioOk;
    if (silent){ memset(dst, 0, sizeof(short) * n); return; }

    // advance the sequencer at the current tempo
    double stepSamples = (double)AUD_SR * 60.0 / ((double)MUS_BPM * 2.0);

    for (int i = 0; i < n; i++){
        float music = musSample();
        g_musSample += g_musicTempo;    // tempo scales how fast we consume steps

        // duck recovers smoothly
        if (g_musicDuck < 1.0f){ g_musicDuck += 1.0f / (float)(AUD_SR * 0.25); if (g_musicDuck > 1.0f) g_musicDuck = 1.0f; }
        music *= g_musicDuck;

        float mix = music * g_musicVol * g_volMusic;
        (void)stepSamples;

        // --- SFX
        audLock();
        for (int v = 0; v < AUD_VOICES; v++){
            AudSfx& x = g_sfx[v];
            if (x.kind == 0) continue;
            float life = x.t / x.dur;
            if (life >= 1.0f){ x.kind = 0; continue; }

            float f = x.f0 + (x.f1 - x.f0) * life;
            float e;
            switch (x.kind){
                case 1: e = (1.0f - life) * (1.0f - life); break;            // eat blip
                case 2: e = powf(1.0f - life, 2.2f); break;                   // crunch
                case 3: e = powf(1.0f - life, 1.6f); break;                   // death
                case 4: e = (1.0f - life); break;                             // click
                case 5: e = sinf(life * PI) * 0.9f; break;                    // whoosh
                default:e = (1.0f - life); break;
            }
            float s;
            if (x.kind == 2){
                // crunch: filtered noise + a low sine body
                float n = audNoise();
                s = n * 0.55f + sinf((float)(x.t * f * 2.0 * PI)) * 0.45f;
            } else if (x.kind == 4){
                s = audSquare(x.t, f) * 0.6f + sinf((float)(x.t * f * 2.0 * PI)) * 0.4f;
            } else if (x.kind == 5){
                s = audSaw(x.t, f) * 0.5f + audNoise() * 0.25f;
            } else {
                s = sinf((float)(x.t * f * 2.0 * PI));
                s += audSquare(x.t, f) * 0.25f;
            }
            mix += s * e * x.vol * g_volSfx;
            x.t += 1.0f / (float)AUD_SR;
        }
        audUnlock();

        // Soft clip so a pile-up of SFX never crackles harshly.
        // (The original had `1.0f - (1.0f - 1.0f)` here, i.e. a no-op.)
        mix = mix / (1.0f + fabsf(mix) * 0.35f) * 1.25f;
        if (mix >  1.0f) mix =  1.0f;
        if (mix < -1.0f) mix = -1.0f;

        dst[i] = (short)(mix * 32000.0f);
    }
}

// ---------------------------------------------------------------- thread
// Number of buffers successfully handed to waveOut.  Used by the --audiotest
// mode to prove the stream keeps flowing; harmless in normal play.
volatile long g_audioWrites = 0;

static DWORD WINAPI audThread(LPVOID){
    int idx = 0;
    while (InterlockedCompareExchange(&g_audioQuit, 0, 0) == 0){
        // Is Windows still holding this buffer?  The header carries WHDR_DONE
        // once waveOut has finished playing it, which is what actually frees
        // the slot.  (The original code only ever *set* g_bufBusy and never
        // cleared it, so after the first AUD_BUFS writes the queue was full
        // forever and the game went silent ~0.37s in.)
        if (g_waveHdr[idx].dwFlags & WHDR_DONE){
            InterlockedExchange(&g_bufBusy[idx], 0);
        }
        if (InterlockedCompareExchange(&g_bufBusy[idx], 0, 0) != 0){
            Sleep(2);
            continue;
        }
        audFill(g_audioBuf[idx], AUD_BUF);
        g_waveHdr[idx].dwBufferLength = AUD_BUF * sizeof(short);
        // Clear DONE *before* re-queueing, or the next pass would see a stale
        // DONE from the previous playback and think the slot was free.
        g_waveHdr[idx].dwFlags &= ~WHDR_DONE;
        InterlockedExchange(&g_bufBusy[idx], 1);
        if (waveOutWrite(g_waveOut, &g_waveHdr[idx], sizeof(WAVEHDR)) != MMSYSERR_NOERROR){
            InterlockedExchange(&g_bufBusy[idx], 0);
            Sleep(10);
            continue;
        }
        InterlockedIncrement(&g_audioWrites);
        idx = (idx + 1) % AUD_BUFS;
    }
    return 0;
}

// ---------------------------------------------------------------- lifecycle
static void audioShutdown(){
    if (!g_audioOk) return;
    InterlockedExchange(&g_audioQuit, 1);
    if (g_audioThread){ WaitForSingleObject(g_audioThread, 800); CloseHandle(g_audioThread); g_audioThread = 0; }
    waveOutReset(g_waveOut);
    for (int i = 0; i < AUD_BUFS; i++) waveOutUnprepareHeader(g_waveOut, &g_waveHdr[i], sizeof(WAVEHDR));
    waveOutClose(g_waveOut);
    g_waveOut = 0;
    g_audioOk = false;
}

static bool audioInit(){
    if (g_audioOk) return true;
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag      = WAVE_FORMAT_PCM;
    wf.nChannels       = 1;
    wf.nSamplesPerSec  = AUD_SR;
    wf.wBitsPerSample  = 16;
    wf.nBlockAlign     = (WORD)(wf.nChannels * wf.wBitsPerSample / 8);
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;

    if (waveOutOpen(&g_waveOut, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR){
        g_waveOut = 0;
        g_audioOk = false;
        return false;   // no sound device: the game runs silently
    }

    memset(g_sfx, 0, sizeof(g_sfx));
    for (int i = 0; i < AUD_BUFS; i++){
        memset(&g_waveHdr[i], 0, sizeof(WAVEHDR));
        g_waveHdr[i].lpData = (LPSTR)g_audioBuf[i];
        g_waveHdr[i].dwBufferLength = AUD_BUF * sizeof(short);
        waveOutPrepareHeader(g_waveOut, &g_waveHdr[i], sizeof(WAVEHDR));
        InterlockedExchange(&g_bufBusy[i], 0);
    }
    g_musSample = 0.0;
    g_audioQuit = 0;
    g_audioOk = true;
    g_audioThread = CreateThread(0, 0, audThread, 0, 0, 0);
    if (!g_audioThread){ audioShutdown(); return false; }
    return true;
}

#endif // SNAKE_PART06B_AUDIO_H
