#include "c3_focus.h"
#include <string.h>

/* Only one instance is used by the camera, but the functions take a state
 * pointer so the exact algorithm can also be tested on a host computer. */
c3_focus_t c3_focus_state;

void c3_focus_reset(c3_focus_t *s)
{
#if C3_FOCUS_COLOR_FAST
    c3_color_fast_init();
#endif
    memset(s, 0, sizeof(*s));
    s->threshold = 24u;
}
void c3_focus_begin_frame(c3_focus_t *s)
{
    s->left_luma = 0u;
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

void c3_focus_end_frame(c3_focus_t *s)
{
    c3_focus_end_frame_area(s, C3_FOCUS_ROI_AREA);
}

/* v0.1.90: exact dense luma/gradient, alternate dense frames and
 * sparse 4x4 sampling using the actual left and upper neighbors. */
c3_score_t c3_score_state;

void c3_score_reset(c3_score_t *s)
{
#if C3_FOCUS_COLOR_FAST
    c3_color_fast_init();
#endif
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
static inline uint8_t score_is_sparse(uint8_t mode)
{
    return (uint8_t)(mode == C3_SCORE_CENTER_SPARSE || mode == C3_SCORE_FULL_SPARSE);
}
uint8_t c3_score_schedule_frame(c3_score_t *s, uint8_t mode, uint8_t shared)
{
    c3_score_begin_frame(s, mode);
    if (s->mode == C3_SCORE_OFF) return 0u;
    if (shared || score_is_sparse(s->mode)) {
        s->skip_next = 0u;
        return 1u;
    }
    /* Preserve the previous visible score on the fast, unscored frame. */
    uint8_t sample = (uint8_t)(!s->skip_next || !s->settled);
    s->skip_next = sample;
    return sample;
}
uint8_t c3_score_row_active(uint8_t mode, uint16_t y)
{
    if (mode == C3_SCORE_OFF || mode >= C3_SCORE_COUNT || y >= C3_FOCUS_HEIGHT)
        return 0u;
#if C3_SCORE_FULL_SP_ONLY
    if (y < C3_SCORE_SP_Y0-1u || y >= C3_SCORE_SP_Y1) return 0u;
    const uint16_t phase = y & (C3_SCORE_SPARSE_STEP-1u);
    return (uint8_t)(phase == 0u || (phase == C3_SCORE_SPARSE_STEP-1u && y+1u < C3_SCORE_SP_Y1));
#else
    const uint16_t y0 = c3_score_is_center(mode) ? C3_FOCUS_ROI_Y0 : 1u;
    const uint16_t y1 = c3_score_is_center(mode) ? C3_FOCUS_ROI_Y1 : C3_FOCUS_HEIGHT;
    if (y < y0-1u || y >= y1) return 0u;
    /* Only the actual sampled row and its immediate upper neighbor. */
    if (!score_is_sparse(mode)) return 1u;
    const uint16_t phase=(y-(y0-1u)) & (C3_SCORE_SPARSE_STEP-1u);
    return (uint8_t)(phase == 1u || (phase == 0u && y+1u < y1));
#endif
}
/* Exact factorization of (4*R5 + 5*G6 + 2*B5)/8. Divide only after
 * summing both bytes: no rounding of individual color contributions. */
#if C3_FOCUS_RGB_RAM && !C3_FOCUS_COLOR
/* Keep the initialized lookup data in SRAM even with full LTO. */
#define C3_LUMA_TABLE __attribute__((section(".data.c3_focus_lut"), aligned(4)))
#else
#define C3_LUMA_TABLE const
#endif
C3_LUMA_TABLE uint16_t c3_luma_hi[256] = {
    0, 40, 80, 120, 160, 200, 240, 280, 4, 44, 84, 124, 164, 204, 244, 284,
    8, 48, 88, 128, 168, 208, 248, 288, 12, 52, 92, 132, 172, 212, 252, 292,
    16, 56, 96, 136, 176, 216, 256, 296, 20, 60, 100, 140, 180, 220, 260, 300,
    24, 64, 104, 144, 184, 224, 264, 304, 28, 68, 108, 148, 188, 228, 268, 308,
    32, 72, 112, 152, 192, 232, 272, 312, 36, 76, 116, 156, 196, 236, 276, 316,
    40, 80, 120, 160, 200, 240, 280, 320, 44, 84, 124, 164, 204, 244, 284, 324,
    48, 88, 128, 168, 208, 248, 288, 328, 52, 92, 132, 172, 212, 252, 292, 332,
    56, 96, 136, 176, 216, 256, 296, 336, 60, 100, 140, 180, 220, 260, 300, 340,
    64, 104, 144, 184, 224, 264, 304, 344, 68, 108, 148, 188, 228, 268, 308, 348,
    72, 112, 152, 192, 232, 272, 312, 352, 76, 116, 156, 196, 236, 276, 316, 356,
    80, 120, 160, 200, 240, 280, 320, 360, 84, 124, 164, 204, 244, 284, 324, 364,
    88, 128, 168, 208, 248, 288, 328, 368, 92, 132, 172, 212, 252, 292, 332, 372,
    96, 136, 176, 216, 256, 296, 336, 376, 100, 140, 180, 220, 260, 300, 340, 380,
    104, 144, 184, 224, 264, 304, 344, 384, 108, 148, 188, 228, 268, 308, 348, 388,
    112, 152, 192, 232, 272, 312, 352, 392, 116, 156, 196, 236, 276, 316, 356, 396,
    120, 160, 200, 240, 280, 320, 360, 400, 124, 164, 204, 244, 284, 324, 364, 404,
};
C3_LUMA_TABLE uint8_t c3_luma_lo[256] = {
    0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30,
    32, 34, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62,
    5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 35,
    37, 39, 41, 43, 45, 47, 49, 51, 53, 55, 57, 59, 61, 63, 65, 67,
    10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 34, 36, 38, 40,
    42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62, 64, 66, 68, 70, 72,
    15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, 43, 45,
    47, 49, 51, 53, 55, 57, 59, 61, 63, 65, 67, 69, 71, 73, 75, 77,
    20, 22, 24, 26, 28, 30, 32, 34, 36, 38, 40, 42, 44, 46, 48, 50,
    52, 54, 56, 58, 60, 62, 64, 66, 68, 70, 72, 74, 76, 78, 80, 82,
    25, 27, 29, 31, 33, 35, 37, 39, 41, 43, 45, 47, 49, 51, 53, 55,
    57, 59, 61, 63, 65, 67, 69, 71, 73, 75, 77, 79, 81, 83, 85, 87,
    30, 32, 34, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60,
    62, 64, 66, 68, 70, 72, 74, 76, 78, 80, 82, 84, 86, 88, 90, 92,
    35, 37, 39, 41, 43, 45, 47, 49, 51, 53, 55, 57, 59, 61, 63, 65,
    67, 69, 71, 73, 75, 77, 79, 81, 83, 85, 87, 89, 91, 93, 95, 97,
};
#undef C3_LUMA_TABLE
#if C3_FOCUS_COLOR_565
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
void c3_color_fast_init(void) { /* No runtime initialization needed. */ }
#elif C3_FOCUS_COLOR_FAST
/* Only the 256-byte input conversion table is stored in the image.
 * Generate the larger distance table once in BSS, outside preview. */
__attribute__((section(".data.c3_focus_color"), aligned(4)))
uint8_t c3_color_fast_lo[256] = {
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
    8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15,
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
    8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15,
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
    8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15,
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7,
    8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 15,
    32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39,
    40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
    32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39,
    40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
    32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39,
    40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
    32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39,
    40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
};
_Alignas(4) uint8_t c3_color_dist[C3_COLOR_DIST_COUNT];
void c3_color_fast_init(void)
{
    static uint8_t ready;
    if(ready)return;
    for(unsigned i=0;i<C3_COLOR_DIST_COUNT;++i){
        unsigned d=i+15u*32u+15u;
        unsigned r=d>>10;
        unsigned g=(unsigned)__builtin_abs((int)((d>>5)&31u)-15);
        unsigned b=(unsigned)__builtin_abs((int)(d&31u)-15);
        unsigned max=r>g?r:g;
        if(b>max)max=b;
        /* Scale 0..15 to 0..63, rounded. Invalid lane combinations are
         * unreachable from two valid packed colors. */
        c3_color_dist[i]=(uint8_t)((max*63u+7u)/15u);
    }
    ready=1u;
}
#elif C3_FOCUS_COLOR
/* Precompute exact lane expansion, copied to SRAM by startup. R/B are
 * doubled to 6-bit scale; G retains all six bits. */
__attribute__((section(".data.c3_focus_color"), aligned(4)))
uint32_t c3_color_hi[256] = {
    0x000000u, 0x000800u, 0x001000u, 0x001800u, 0x002000u, 0x002800u, 0x003000u, 0x003800u,
    0x000002u, 0x000802u, 0x001002u, 0x001802u, 0x002002u, 0x002802u, 0x003002u, 0x003802u,
    0x000004u, 0x000804u, 0x001004u, 0x001804u, 0x002004u, 0x002804u, 0x003004u, 0x003804u,
    0x000006u, 0x000806u, 0x001006u, 0x001806u, 0x002006u, 0x002806u, 0x003006u, 0x003806u,
    0x000008u, 0x000808u, 0x001008u, 0x001808u, 0x002008u, 0x002808u, 0x003008u, 0x003808u,
    0x00000au, 0x00080au, 0x00100au, 0x00180au, 0x00200au, 0x00280au, 0x00300au, 0x00380au,
    0x00000cu, 0x00080cu, 0x00100cu, 0x00180cu, 0x00200cu, 0x00280cu, 0x00300cu, 0x00380cu,
    0x00000eu, 0x00080eu, 0x00100eu, 0x00180eu, 0x00200eu, 0x00280eu, 0x00300eu, 0x00380eu,
    0x000010u, 0x000810u, 0x001010u, 0x001810u, 0x002010u, 0x002810u, 0x003010u, 0x003810u,
    0x000012u, 0x000812u, 0x001012u, 0x001812u, 0x002012u, 0x002812u, 0x003012u, 0x003812u,
    0x000014u, 0x000814u, 0x001014u, 0x001814u, 0x002014u, 0x002814u, 0x003014u, 0x003814u,
    0x000016u, 0x000816u, 0x001016u, 0x001816u, 0x002016u, 0x002816u, 0x003016u, 0x003816u,
    0x000018u, 0x000818u, 0x001018u, 0x001818u, 0x002018u, 0x002818u, 0x003018u, 0x003818u,
    0x00001au, 0x00081au, 0x00101au, 0x00181au, 0x00201au, 0x00281au, 0x00301au, 0x00381au,
    0x00001cu, 0x00081cu, 0x00101cu, 0x00181cu, 0x00201cu, 0x00281cu, 0x00301cu, 0x00381cu,
    0x00001eu, 0x00081eu, 0x00101eu, 0x00181eu, 0x00201eu, 0x00281eu, 0x00301eu, 0x00381eu,
    0x000020u, 0x000820u, 0x001020u, 0x001820u, 0x002020u, 0x002820u, 0x003020u, 0x003820u,
    0x000022u, 0x000822u, 0x001022u, 0x001822u, 0x002022u, 0x002822u, 0x003022u, 0x003822u,
    0x000024u, 0x000824u, 0x001024u, 0x001824u, 0x002024u, 0x002824u, 0x003024u, 0x003824u,
    0x000026u, 0x000826u, 0x001026u, 0x001826u, 0x002026u, 0x002826u, 0x003026u, 0x003826u,
    0x000028u, 0x000828u, 0x001028u, 0x001828u, 0x002028u, 0x002828u, 0x003028u, 0x003828u,
    0x00002au, 0x00082au, 0x00102au, 0x00182au, 0x00202au, 0x00282au, 0x00302au, 0x00382au,
    0x00002cu, 0x00082cu, 0x00102cu, 0x00182cu, 0x00202cu, 0x00282cu, 0x00302cu, 0x00382cu,
    0x00002eu, 0x00082eu, 0x00102eu, 0x00182eu, 0x00202eu, 0x00282eu, 0x00302eu, 0x00382eu,
    0x000030u, 0x000830u, 0x001030u, 0x001830u, 0x002030u, 0x002830u, 0x003030u, 0x003830u,
    0x000032u, 0x000832u, 0x001032u, 0x001832u, 0x002032u, 0x002832u, 0x003032u, 0x003832u,
    0x000034u, 0x000834u, 0x001034u, 0x001834u, 0x002034u, 0x002834u, 0x003034u, 0x003834u,
    0x000036u, 0x000836u, 0x001036u, 0x001836u, 0x002036u, 0x002836u, 0x003036u, 0x003836u,
    0x000038u, 0x000838u, 0x001038u, 0x001838u, 0x002038u, 0x002838u, 0x003038u, 0x003838u,
    0x00003au, 0x00083au, 0x00103au, 0x00183au, 0x00203au, 0x00283au, 0x00303au, 0x00383au,
    0x00003cu, 0x00083cu, 0x00103cu, 0x00183cu, 0x00203cu, 0x00283cu, 0x00303cu, 0x00383cu,
    0x00003eu, 0x00083eu, 0x00103eu, 0x00183eu, 0x00203eu, 0x00283eu, 0x00303eu, 0x00383eu,
};
__attribute__((section(".data.c3_focus_color"), aligned(4)))
uint32_t c3_color_lo[256] = {
    0x000000u, 0x020000u, 0x040000u, 0x060000u, 0x080000u, 0x0a0000u, 0x0c0000u, 0x0e0000u,
    0x100000u, 0x120000u, 0x140000u, 0x160000u, 0x180000u, 0x1a0000u, 0x1c0000u, 0x1e0000u,
    0x200000u, 0x220000u, 0x240000u, 0x260000u, 0x280000u, 0x2a0000u, 0x2c0000u, 0x2e0000u,
    0x300000u, 0x320000u, 0x340000u, 0x360000u, 0x380000u, 0x3a0000u, 0x3c0000u, 0x3e0000u,
    0x000100u, 0x020100u, 0x040100u, 0x060100u, 0x080100u, 0x0a0100u, 0x0c0100u, 0x0e0100u,
    0x100100u, 0x120100u, 0x140100u, 0x160100u, 0x180100u, 0x1a0100u, 0x1c0100u, 0x1e0100u,
    0x200100u, 0x220100u, 0x240100u, 0x260100u, 0x280100u, 0x2a0100u, 0x2c0100u, 0x2e0100u,
    0x300100u, 0x320100u, 0x340100u, 0x360100u, 0x380100u, 0x3a0100u, 0x3c0100u, 0x3e0100u,
    0x000200u, 0x020200u, 0x040200u, 0x060200u, 0x080200u, 0x0a0200u, 0x0c0200u, 0x0e0200u,
    0x100200u, 0x120200u, 0x140200u, 0x160200u, 0x180200u, 0x1a0200u, 0x1c0200u, 0x1e0200u,
    0x200200u, 0x220200u, 0x240200u, 0x260200u, 0x280200u, 0x2a0200u, 0x2c0200u, 0x2e0200u,
    0x300200u, 0x320200u, 0x340200u, 0x360200u, 0x380200u, 0x3a0200u, 0x3c0200u, 0x3e0200u,
    0x000300u, 0x020300u, 0x040300u, 0x060300u, 0x080300u, 0x0a0300u, 0x0c0300u, 0x0e0300u,
    0x100300u, 0x120300u, 0x140300u, 0x160300u, 0x180300u, 0x1a0300u, 0x1c0300u, 0x1e0300u,
    0x200300u, 0x220300u, 0x240300u, 0x260300u, 0x280300u, 0x2a0300u, 0x2c0300u, 0x2e0300u,
    0x300300u, 0x320300u, 0x340300u, 0x360300u, 0x380300u, 0x3a0300u, 0x3c0300u, 0x3e0300u,
    0x000400u, 0x020400u, 0x040400u, 0x060400u, 0x080400u, 0x0a0400u, 0x0c0400u, 0x0e0400u,
    0x100400u, 0x120400u, 0x140400u, 0x160400u, 0x180400u, 0x1a0400u, 0x1c0400u, 0x1e0400u,
    0x200400u, 0x220400u, 0x240400u, 0x260400u, 0x280400u, 0x2a0400u, 0x2c0400u, 0x2e0400u,
    0x300400u, 0x320400u, 0x340400u, 0x360400u, 0x380400u, 0x3a0400u, 0x3c0400u, 0x3e0400u,
    0x000500u, 0x020500u, 0x040500u, 0x060500u, 0x080500u, 0x0a0500u, 0x0c0500u, 0x0e0500u,
    0x100500u, 0x120500u, 0x140500u, 0x160500u, 0x180500u, 0x1a0500u, 0x1c0500u, 0x1e0500u,
    0x200500u, 0x220500u, 0x240500u, 0x260500u, 0x280500u, 0x2a0500u, 0x2c0500u, 0x2e0500u,
    0x300500u, 0x320500u, 0x340500u, 0x360500u, 0x380500u, 0x3a0500u, 0x3c0500u, 0x3e0500u,
    0x000600u, 0x020600u, 0x040600u, 0x060600u, 0x080600u, 0x0a0600u, 0x0c0600u, 0x0e0600u,
    0x100600u, 0x120600u, 0x140600u, 0x160600u, 0x180600u, 0x1a0600u, 0x1c0600u, 0x1e0600u,
    0x200600u, 0x220600u, 0x240600u, 0x260600u, 0x280600u, 0x2a0600u, 0x2c0600u, 0x2e0600u,
    0x300600u, 0x320600u, 0x340600u, 0x360600u, 0x380600u, 0x3a0600u, 0x3c0600u, 0x3e0600u,
    0x000700u, 0x020700u, 0x040700u, 0x060700u, 0x080700u, 0x0a0700u, 0x0c0700u, 0x0e0700u,
    0x100700u, 0x120700u, 0x140700u, 0x160700u, 0x180700u, 0x1a0700u, 0x1c0700u, 0x1e0700u,
    0x200700u, 0x220700u, 0x240700u, 0x260700u, 0x280700u, 0x2a0700u, 0x2c0700u, 0x2e0700u,
    0x300700u, 0x320700u, 0x340700u, 0x360700u, 0x380700u, 0x3a0700u, 0x3c0700u, 0x3e0700u,
};
#endif
static inline __attribute__((always_inline)) uint8_t score_luma(const uint8_t *p)
{
#if C3_FOCUS_GREEN
    return c3_green_luma(p);
#else
    return c3_luma_at(p);
#endif
}
/* Legacy exact RGB luma test helper, even in GREEN A/B. */
uint8_t c3_score_luma_bytes(uint8_t hi, uint8_t lo)
{
    return (uint8_t)((c3_luma_hi[hi] + c3_luma_lo[lo]) >> 3u);
}
static inline unsigned score_delta(uint8_t a, uint8_t b)
{
    return (unsigned)__builtin_abs((int)a-(int)b);
}
void c3_score_sample_row(c3_score_t *s, uint16_t y, const uint8_t *raw_row)
{
    uint8_t mode = s->mode;
    if (!c3_score_row_active(mode,y)) return;
#if C3_SCORE_FULL_SP_ONLY
    if (y & (C3_SCORE_SPARSE_STEP-1u)) {
        for (uint16_t x=C3_SCORE_SP_X0; x<C3_SCORE_SP_X1; x+=C3_SCORE_SPARSE_STEP)
#if C3_FOCUS_COLOR
            s->color_prev[x>>1] = c3_color_pack(raw_row+2u*x);
#else
            s->prev_row[x] = score_luma(raw_row+2u*x);
#endif
        return;
    }
    uint32_t sum = 0u;
    for (uint16_t x=C3_SCORE_SP_X0; x<C3_SCORE_SP_X1; x+=C3_SCORE_SPARSE_STEP) {
        const uint8_t *q=raw_row+2u*x;
#if C3_FOCUS_COLOR
        sum+=c3_color_edge(c3_color_pack(q),c3_color_pack(q-2),s->color_prev[x>>1]);
#else
        uint8_t lum=score_luma(q);
        sum+=score_delta(lum,score_luma(q-2))+score_delta(lum,s->prev_row[x]);
#endif
    }
    s->sum+=sum;
    s->count+=C3_SCORE_SP_ROW_COUNT;
#else
    const uint8_t center = c3_score_is_center(mode);
    const uint8_t sparse = score_is_sparse(mode);
    const uint16_t x0 = center ? C3_FOCUS_ROI_X0 : 1u;
    const uint16_t x1 = center ? C3_FOCUS_ROI_X1 : C3_FOCUS_W;
    const uint16_t y0 = center ? C3_FOCUS_ROI_Y0 : 1u;
    const uint8_t *p = raw_row+2u*x0;
    uint8_t *prev = s->prev_row+x0;
    const uint8_t *end = raw_row+2u*x1;
    uint32_t sum = 0u;
    if (sparse) {
        if (((y-(y0-1u)) & (C3_SCORE_SPARSE_STEP-1u)) == 0u) {
            for (uint16_t x=x0; x<x1; x+=C3_SCORE_SPARSE_STEP)
                s->prev_row[x] = score_luma(raw_row+2u*x);
            return;
        }
        for (uint16_t x=x0; x<x1; x+=C3_SCORE_SPARSE_STEP) {
            const uint8_t *q=raw_row+2u*x;
            uint8_t lum = score_luma(q);
            sum += score_delta(lum,score_luma(q-2)) + score_delta(lum,s->prev_row[x]);
        }
        s->count += ((uint32_t)x1-x0+C3_SCORE_SPARSE_STEP-1u)/C3_SCORE_SPARSE_STEP;
    } else {
        if (y < y0) {
            for (; p<end; p+=2, ++prev) *prev=score_luma(p);
            return;
        }
        uint8_t left = score_luma(p-2);
        for (; p<end; p+=2, ++prev) {
            uint8_t lum = score_luma(p);
            sum += score_delta(lum,left) + score_delta(lum,*prev);
            *prev = lum;
            left = lum;
        }
        s->count += (uint32_t)x1-x0;
    }
    s->sum += sum;
#endif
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
void c3_score_end_shared_center(c3_score_t *s, uint32_t roi_sum)
{
    /* The dense center peaking path already calculated these exact edges. */
    if (s->mode != C3_SCORE_CENTER) return;
    s->sum = roi_sum;
    s->count = C3_FOCUS_ROI_AREA;
    c3_score_end_frame(s);
}
