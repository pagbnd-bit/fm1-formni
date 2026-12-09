/* SPDX-License-Identifier: GPL-3.0-only */
/* OMNI app: the project (everything that is saved) and the app's entry points. Included by the unity
 * build after gfx.c (drawing helpers in scope) and by the host simulator. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "../dsp/omni.h"

#ifndef OM_VERSION                       /* a release build passes its own (tools/build.py --release) */
#define OM_VERSION "DEV"
#endif
#define PROJ_MAGIC 0x494E4D4Fu           /* "OMNI" */
#define PROJ_FORMAT 7u                   /* 7: scale, quantize, chord loop, the user's drum patterns; 6: the rhythm's
                                          * parts, swing, drum levels; 5: the drum sounds; 4: the keys'
                                          * own parameters; 3: the synth parameters;
                                          * 2: Lo-fi's slot became Chord rev; an older format loads (project_load
                                          * migrates it) */
#define OM_NKITS 6                       /* drum kits (ui.c) */
#define NPADS 11                         /* the black keys: chord buttons */

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];              /* omni.h P_* */
    uint8_t pad_root[NPADS], pad_type[NPADS];
    uint8_t hold;                        /* CHORD HOLD: the chord keeps playing after its button is let go */
    uint8_t sync;                        /* SYNC START: the rhythm starts with the first chord */
    uint8_t leds;                        /* lights: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint8_t strings;                     /* on a chord change, strings still ringing: 0 Ring (keep their notes),
                                          * 1 Follow (go on at the new chord's) */
    uint8_t kit;                         /* the drum kit last chosen on the Kit page (0 OM-84): the five drum sounds
                                          * can be changed one by one after, which shows as Custom */
    uint8_t rsv[11];                     /* room to grow: an older, shorter project loads (zeros here) */
    uint8_t user_len[OM_NUSER];          /* the user's drum patterns (rhythms 26 and 27): steps (16, 24, 32), */
    uint8_t user_drum[OM_NUSER][32];     /* and the drums of each step (bit: BD CL HH RD SD) */
    uint8_t prog_n, prog_len;            /* the chord loop: its chords, and its length in beats */
    uint8_t prog[OM_PROG_MAX][3];        /* ... each as beat, root, type */
} project_t;

extern project_t proj;

void project_defaults(void);
int project_load(void);                  /* 0 = loaded; else defaults are in place */
int project_save(void);                  /* 0 = saved and verified */
void project_apply(void);                /* every value to the engine (boot, load) */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);
