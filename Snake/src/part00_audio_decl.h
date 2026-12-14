// =====================================================================
//  part00_audio_decl.h - forward declarations for the audio engine
// =====================================================================
//  build.py concatenates src/part*.h in ALPHABETICAL order, which puts
//  part05_update.h (the simulation, which wants to fire sound effects)
//  BEFORE part06b_audio.h (the engine that defines them).  Rather than
//  reorder the parts - the numbering is meaningful and other files rely
//  on it - this header sorts to the very front and declares just the
//  audio entry points the rest of the game calls.
//
//  The definitions live in part06b_audio.h; everything here is guarded
//  by g_audioOk inside those definitions, so a machine with no sound
//  device still runs.
// =====================================================================

#ifndef SNAKE_AUDIO_DECL_H
#define SNAKE_AUDIO_DECL_H

static bool audioInit();
static void audioShutdown();
static bool audioToggleMute();

static void sndEat(float mass);
static void sndBigEat();
static void sndKill();
static void sndDeath();
static void sndClick();
static void sndStart();
static void sndBoostOn();

// Music transport, shared with the sequencer in part06b_audio.h.
// Declared extern here and defined once in part06b_audio.h - a plain
// `static float g_musicTempo;` in this header would be a tentative
// definition and clash with the real one later in the concatenation.
extern float g_musicTempo;

// Count of buffers handed to waveOut, for the --audiotest stream check.
// LONG comes from <windows.h>, which part01_core.h pulls in - but this
// header sorts before that, so spell the type out.
extern volatile long g_audioWrites;
#endif // SNAKE_AUDIO_DECL_H
