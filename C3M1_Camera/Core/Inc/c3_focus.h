/* Copyright (C) 2026 mr258876
 * SPDX-License-Identifier: AGPL-3.0-only
 */
#ifndef C3_FOCUS_H
#define C3_FOCUS_H
#include <stdint.h>
/* Native RGB565 with one guard bit between components. The distance is
 * symmetric under exchanging the two pixels; use a single absolute index. */
#define C3_COLOR_DIST_COUNT 258016u
extern const uint8_t c3_color_dist[C3_COLOR_DIST_COUNT];
extern uint16_t c3_color_fast_lo[256];
static inline __attribute__((always_inline)) uint32_t c3_color_pack(const uint8_t *p)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    uint16_t v;
    __builtin_memcpy(&v,p,2);
    uint32_t hi=v&255u, lo=v>>8;
#else
    uint32_t hi=p[0], lo=p[1];
#endif
    return ((hi+(hi&0xf8u))<<9) | c3_color_fast_lo[lo];
}
static inline __attribute__((always_inline)) unsigned c3_color_edge(uint32_t p,uint32_t left,uint32_t up)
{
    unsigned dx=(unsigned)__builtin_abs((int)p-(int)left);
    unsigned dy=(unsigned)__builtin_abs((int)p-(int)up);
    return c3_color_dist[dx]+c3_color_dist[dy];
}
static inline __attribute__((always_inline)) uint8_t c3_color_visible(uint32_t p)
{
    /* Same black-pixel cutoff as RGB444; score uses all gradients. */
    return (p&((30u<<13)|(60u<<6)|30u))!=0u;
}

/* Streaming RGB565 gradients. A central ROI adapts the peaking threshold;
 * the displayed contrast score uses a full-area sparse grid. */
enum {
    C3_SCORE_OFF = 0,
    C3_SCORE_CENTER = 1,
    C3_SCORE_CENTER_SPARSE = 2,
    C3_SCORE_FULL = 3,
    C3_SCORE_FULL_SPARSE = 4,
    C3_SCORE_COUNT = 5
};
/* Keep persisted v6 enum values. Any previous valid non-OFF setting is ON. */
static inline uint8_t c3_score_effective_mode(uint8_t mode)
{
    return mode > C3_SCORE_OFF && mode < C3_SCORE_COUNT ? C3_SCORE_FULL_SPARSE : C3_SCORE_OFF;
}
#define C3_SCORE_SPARSE_STEP 2u
/* Align the score to FULL SP peaking's even/even sample lattice. Exclude
 * the two 24-line bands, regardless of OSD visibility, for exact sharing. */
#define C3_SCORE_SP_X0 2u
#define C3_SCORE_SP_X1 320u
#define C3_SCORE_SP_Y0 24u
#define C3_SCORE_SP_Y1 216u
#define C3_SCORE_SP_ROW_COUNT ((C3_SCORE_SP_X1-C3_SCORE_SP_X0)/C3_SCORE_SPARSE_STEP)
#define C3_SCORE_SP_COUNT (C3_SCORE_SP_ROW_COUNT*((C3_SCORE_SP_Y1-C3_SCORE_SP_Y0)/C3_SCORE_SPARSE_STEP))
#define C3_FOCUS_W 320u
#define C3_FOCUS_HEIGHT 240u
#define C3_FOCUS_ROI_X0 80u
#define C3_FOCUS_ROI_X1 240u  /* exclusive */
#define C3_FOCUS_ROI_Y0 60u
#define C3_FOCUS_ROI_Y1 180u  /* exclusive */
#define C3_FOCUS_ROI_AREA ((C3_FOCUS_ROI_X1-C3_FOCUS_ROI_X0) * (C3_FOCUS_ROI_Y1-C3_FOCUS_ROI_Y0))

typedef struct {
    uint32_t color_prev[C3_FOCUS_W/2u];
    uint8_t threshold;        /* adaptive gradient threshold, normalized channel gradient */
    uint8_t score;            /* smoothed relative contrast, 0..99 */
    uint8_t settled;
    uint32_t roi_sum;
} c3_focus_t;

extern c3_focus_t c3_focus_state;

/* Separate score state for use when peaking is disabled. */
typedef struct {
    uint32_t color_prev[C3_FOCUS_W/2u];
    uint32_t sum;
    uint32_t count;
    uint8_t mode, score, settled, skip_next;
} c3_score_t;
extern c3_score_t c3_score_state;
void c3_score_reset(c3_score_t *s);
void c3_score_begin_frame(c3_score_t *s, uint8_t mode);
/* Sparse sampling once per rendered frame. */
uint8_t c3_score_schedule_frame(c3_score_t *s, uint8_t mode, uint8_t shared);
uint8_t c3_score_row_active(uint8_t mode, uint16_t y);
void c3_score_sample_row(c3_score_t *s, uint16_t y, const uint8_t *raw_row);
void c3_score_end_frame(c3_score_t *s);
void c3_focus_reset(c3_focus_t *state);
void c3_focus_begin_frame(c3_focus_t *state);
/* 4x zoom analyses just 40x30 source samples in the displayed centre ROI.
 * Using their actual count preserves a meaningful normalised score. */
void c3_focus_end_frame_area(c3_focus_t *state, uint32_t roi_sample_count);

#endif
