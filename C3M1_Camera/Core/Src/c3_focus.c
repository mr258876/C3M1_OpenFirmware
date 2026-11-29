/* Copyright (C) 2026 mr258876
 * SPDX-License-Identifier: AGPL-3.0-only
 */
#include "c3_focus.h"
#include <string.h>

/* Keep the small conversion LUT in SRAM; read distance LUT from Flash. */
__attribute__((section(".data.c3_focus_color"), aligned(4)))
uint16_t c3_color_fast_lo[256] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79,
    80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143,
    144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 159,
    192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207,
    208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221, 222, 223,
    256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270, 271,
    272, 273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287,
    320, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 332, 333, 334, 335,
    336, 337, 338, 339, 340, 341, 342, 343, 344, 345, 346, 347, 348, 349, 350, 351,
    384, 385, 386, 387, 388, 389, 390, 391, 392, 393, 394, 395, 396, 397, 398, 399,
    400, 401, 402, 403, 404, 405, 406, 407, 408, 409, 410, 411, 412, 413, 414, 415,
    448, 449, 450, 451, 452, 453, 454, 455, 456, 457, 458, 459, 460, 461, 462, 463,
    464, 465, 466, 467, 468, 469, 470, 471, 472, 473, 474, 475, 476, 477, 478, 479,
};
_Alignas(4) const uint8_t c3_color_dist[C3_COLOR_DIST_COUNT] = {
#include "c3_color_dist_565.inc"
};

/* Streaming focus state. */
c3_focus_t c3_focus_state;

void c3_focus_reset(c3_focus_t *s)
{
    memset(s, 0, sizeof(*s));
    s->threshold = 24u;
}
void c3_focus_begin_frame(c3_focus_t *s)
{
    s->roi_sum = 0u;
}
void c3_focus_end_frame_area(c3_focus_t *s, uint32_t roi_sample_count)
{
    /* Normalise by actual samples, not enlarged display pixel count. */
    if (roi_sample_count == 0u) roi_sample_count = 1u;
    uint32_t mean = (s->roi_sum + roi_sample_count/2u) / roi_sample_count;
    uint32_t raw_score = mean * 4u;
    uint32_t target_threshold = 16u + mean * 2u;
    if (raw_score > 99u) raw_score = 99u;
    if (target_threshold < 22u) target_threshold = 22u;
    if (target_threshold > 55u) target_threshold = 55u;
    if (!s->settled) {
        s->score = (uint8_t)raw_score;
        s->threshold = (uint8_t)target_threshold;
        s->settled = 1u;
    } else {
        s->score = (uint8_t)((3u * s->score + raw_score + 2u) / 4u);
        s->threshold = (uint8_t)((3u * s->threshold + target_threshold + 2u) / 4u);
    }
}
/* Full 2x2 color score; use actual adjacent left/up neighbors. */
c3_score_t c3_score_state;

void c3_score_reset(c3_score_t *s)
{
    memset(s, 0, sizeof(*s));
}
void c3_score_begin_frame(c3_score_t *s, uint8_t mode)
{
    mode = c3_score_effective_mode(mode);
    if (s->mode != mode) {
        s->mode = mode;
        s->settled = 0u;
        s->score = 0u;
        s->skip_next = 0u;
    }
    s->sum = 0u;
    s->count = 0u;
}
uint8_t c3_score_schedule_frame(c3_score_t *s, uint8_t mode, uint8_t shared)
{
    c3_score_begin_frame(s, mode);
    if (s->mode == C3_SCORE_OFF) return 0u;
    (void)shared;
    s->skip_next = 0u;
    return 1u;
}
uint8_t c3_score_row_active(uint8_t mode, uint16_t y)
{
    if (mode == C3_SCORE_OFF || mode >= C3_SCORE_COUNT || y >= C3_FOCUS_HEIGHT)
        return 0u;
    if (y < C3_SCORE_SP_Y0-1u || y >= C3_SCORE_SP_Y1) return 0u;
    return (uint8_t)((y & 1u) == 0u || y+1u < C3_SCORE_SP_Y1);
}
void c3_score_sample_row(c3_score_t *s, uint16_t y, const uint8_t *raw_row)
{
    uint8_t mode = s->mode;
    if (!c3_score_row_active(mode,y)) return;
    if (y & 1u) {
        for (uint16_t x=C3_SCORE_SP_X0; x<C3_SCORE_SP_X1; x+=C3_SCORE_SPARSE_STEP)
            s->color_prev[x>>1] = c3_color_pack(raw_row+2u*x);
        return;
    }
    uint32_t sum = 0u;
    for (uint16_t x=C3_SCORE_SP_X0; x<C3_SCORE_SP_X1; x+=C3_SCORE_SPARSE_STEP) {
        const uint8_t *q=raw_row+2u*x;
        sum+=c3_color_edge(c3_color_pack(q),c3_color_pack(q-2),s->color_prev[x>>1]);
    }
    s->sum+=sum;
    s->count+=C3_SCORE_SP_ROW_COUNT;
}
void c3_score_end_frame(c3_score_t *s)
{
    if (!s->mode || !s->count) return;
    uint32_t mean = (s->sum+s->count/2u)/s->count;
    uint32_t score = mean*4u;
    if (score > 99u) score=99u;
    s->score = s->settled ? (uint8_t)((3u*s->score+score+2u)/4u) : (uint8_t)score;
    s->settled = 1u;
}
