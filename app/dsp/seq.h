/* PEAK: the step sequencer. Sixteen patterns of up to 64 steps, apart from the patches: any sound plays any pattern.
 * A step has up to four notes, a velocity, a length, a chance, 1 to 4 strikes and a slide; four lanes hold knob movements. */
#pragma once
#include "peak.h"

#define NPAT 16
#define NSTEP 64
#define NLANE 4
#define ST_ON 1u                         /* flags: the step sounds */
#define ST_SLIDE 2u                      /* it holds into the next, which glides from it */
#define ST_RAT(f) (((f) >> 4 & 3u) + 1u) /* bits 4-5: strikes, less one */
#define LN_NONE 255u                     /* a lane's step that moves nothing */

typedef struct {
    uint8_t note[4];                     /* 0: none */
    uint8_t vel, gate, prob, flags;      /* gate: 1..8 eighths of a step, 9.. whole steps from 2 up; prob: percent */
} step_t;
typedef struct {
    step_t s[NSTEP];
    uint8_t len, rate, dir, swing;       /* 1..64, a division (N_SYNC), SD_*, 50..80 */
    uint8_t trans, root, scale, mutate;  /* 64 +- 24 semitones, 0..11, SC_*, percent */
    uint8_t keys, next, reps, rsv[3], smooth, spare;     /* rsv: "PK", 1; smooth: the lanes glide from step to step. SK_*, the pattern after it (0: itself again), how often first */
    uint8_t lane_id[NLANE];              /* the parameter each lane moves (P_*), 255 none */
    uint8_t lane[NLANE][NSTEP];
} pat_t;
enum { SD_FWD, SD_REV, SD_PING, SD_RANDOM, SD_DRUNK, NSD };
enum { SK_PLAY, SK_TRANS, NSK };
enum { SC_OFF, SC_MAJOR, SC_MINOR, SC_DORIAN, SC_PHRYG, SC_MIXO, SC_HARM, SC_PENTA, SC_MAJP, SC_BLUES, SC_WHOLE, NSC };
enum { TL_RANDOM, TL_CLEAR, TL_COPY, TL_PASTE, TL_DOUBLE, TL_LEFT, TL_RIGHT, TL_UP, TL_DOWN, TL_REVERSE, TL_NOMOTION, TL_UNDO, NTOOL };

extern pat_t seq_pats[NPAT];
void eng_seq_sync(void);                 /* its sound's synced LFOs from their beginning */
int seq_leave(void);                     /* its sound changes hands: before, and after with what it said */
void seq_join(int was);
int seq_holds(int note);                 /* audio: a note of its own that sounds now */
void seq_init(void);                     /* the factory patterns */
void seq_forget(void);                   /* the simulator only: a restart */
void seq_check(pat_t *p);                /* a pattern from the flash: every value in its range */
int seq_playing(void);
int seq_recording(void);
void seq_play(int on);                   /* main or audio */
void seq_rec(int on);
int seq_cur(void);
int seq_cued(void);                      /* the pattern waiting for this one's end, -1 none */
void seq_select(int i);                  /* at once when stopped, else at the pattern's end */
int seq_step(void);                      /* the step sounding, -1 stopped */
extern volatile int seq_cursor;          /* the step being edited, or recorded next while stopped */
void seq_rest(void);                     /* step recording: a silent step, on to the next */
int seq_motion(int id, int was, int v);  /* a knob turned: 1 recorded; else the value a lane returns to, and an edit */
void seq_tool(int tool);                 /* main: do TL_* to the current pattern */
void seq_undo(void);                     /* main: back to before the last take or tool; again: forward */
void seq_step_clear(int i);              /* main: one step of the current pattern emptied */
int seq_used(int before);                /* the steps in use of the current pattern (or as UNDO has it): 0, nothing in it */
int seq_undo_of(void);                   /* the pattern that would change, -1 none */
void seq_erase(int on);                  /* live recording: the steps that pass are emptied */
extern volatile uint8_t seq_click;       /* what the metronome counts for: 0 never, 1 recording, 2 always */
extern volatile uint8_t seq_beat;        /* set at a beat to be heard: 1, 2 the first of four; the app clears it */
int seq_counting(void);                  /* the bar counted before a recording */
int seq_quant(const pat_t *p, int note); /* to the pattern's scale */
int seq_shift(const pat_t *p, int note, int d);   /* d semitones, or d steps of its scale */
uint32_t seq_wrote(void);                /* main: the patterns a recording wrote in since the last look, a bit each */
uint32_t seq_changes(void);              /* counts what a recording wrote */
uint32_t seq_moves(void);                /* counts the parameters its lanes moved, for the screen */
void seq_base(uint8_t *p);               /* the patch as it is without the lanes: to save it */
/* the engine's side (audio) */
void seq_run(float adv);                 /* the clock's ticks since the last look */
int seq_trans(int note, int vel);        /* a key; vel 0 lets go. 1: it moved the pattern, and does not sound */
void seq_key(int note, int vel);         /* a note played: recorded if REC is on */
void seq_loaded(const uint8_t *v);       /* a new patch: its values are the lanes' base now */
void seq_nokeys(void);                   /* no key is down any more: nothing waits for one to be let go */
void seq_transport(uint32_t st);         /* MIDI start, continue, stop */
void eng_seq_on(int note, int vel, int slide);
void eng_seq_off(int note);
void eng_seq_out(int note, int vel);     /* the app's: a sequencer note for the computer */
