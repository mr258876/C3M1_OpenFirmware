#ifndef C3_FOCUS_H
#define C3_FOCUS_H
#include <stdint.h>
#ifndef C3_FOCUS_GREEN
#define C3_FOCUS_GREEN 0
#endif
#ifndef C3_FOCUS_RGB_RAM
#define C3_FOCUS_RGB_RAM 0
#endif
#ifndef C3_FOCUS_COLOR
#define C3_FOCUS_COLOR 0
#endif
#ifndef C3_FOCUS_COLOR_FAST
#define C3_FOCUS_COLOR_FAST 0
#endif
#ifndef C3_FOCUS_COLOR_565
#define C3_FOCUS_COLOR_565 0
#endif
#if C3_FOCUS_COLOR_565 && !C3_FOCUS_COLOR_FAST
#error RGB565 LUT requires fast color mode
#endif
#if C3_FOCUS_COLOR_FAST && !C3_FOCUS_COLOR
#error fast color gradients require color mode
#endif
#if C3_FOCUS_COLOR && !C3_FOCUS_RGB_RAM
#error color gradients require the unified RGB SRAM build
#endif
static inline __attribute__((always_inline)) uint8_t c3_green_luma(const uint8_t *p)
{ return (uint8_t)(((p[0]&7u)<<3)|(p[1]>>5)); }

/* Streamed focus peaking for QVGA RGB565, no frame buffer. The indicator
 * measures local gradients, NOT absolute focus or an autofocus lock.
 * A fixed 160x120 centre ROI supplies a relative, smoothed contrast score.
 */
enum {
    C3_SCORE_OFF = 0,
    C3_SCORE_CENTER = 1,
    C3_SCORE_CENTER_SPARSE = 2,
    C3_SCORE_FULL = 3,
    C3_SCORE_FULL_SPARSE = 4,
    C3_SCORE_COUNT = 5
};
#ifndef C3_SCORE_FULL_SP_ONLY
#define C3_SCORE_FULL_SP_ONLY 0
#endif
#if C3_SCORE_FULL_SP_ONLY && !(C3_FOCUS_GREEN || C3_FOCUS_RGB_RAM)
#error unified full sparse score requires matched GREEN or RGB RAM luma
#endif
#if C3_FOCUS_RGB_RAM && (!C3_SCORE_FULL_SP_ONLY || C3_FOCUS_GREEN)
#error RGB RAM luma requires unified full sparse score and excludes GREEN
#endif
/* Keep persisted v6 enum values. Any previous valid non-OFF setting is ON. */
static inline uint8_t c3_score_effective_mode(uint8_t mode)
{
#if C3_SCORE_FULL_SP_ONLY
    return mode > C3_SCORE_OFF && mode < C3_SCORE_COUNT ? C3_SCORE_FULL_SPARSE : C3_SCORE_OFF;
#else
    return mode < C3_SCORE_COUNT ? mode : C3_SCORE_OFF;
#endif
}
/* Unified FULL SP uses every point on the peaking 2x2 lattice.
 * Keep the legacy 4x4 modes for the other experimental builds. */
#if C3_SCORE_FULL_SP_ONLY
#define C3_SCORE_SPARSE_STEP 2u
#define C3_SCORE_SP_X0 2u
#else
#define C3_SCORE_SPARSE_STEP 4u
#define C3_SCORE_SP_X0 4u
#endif
/* Exclude the two 24-line bands regardless of OSD visibility. */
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
#if C3_FOCUS_COLOR_FAST && !C3_FOCUS_COLOR_565
    union { uint8_t prev_row[C3_FOCUS_W]; uint16_t color_prev[C3_FOCUS_W/2u]; };
#elif C3_FOCUS_COLOR
    union { uint8_t prev_row[C3_FOCUS_W]; uint32_t color_prev[C3_FOCUS_W/2u]; };
#else
    uint8_t prev_row[C3_FOCUS_W];
#endif
    uint8_t left_luma;
    uint8_t threshold;        /* adaptive gradient threshold, 6-bit luma scale */
    uint8_t score;            /* smoothed relative contrast, 0..99 */
    uint8_t settled;
    uint32_t roi_sum;
} c3_focus_t;

extern c3_focus_t c3_focus_state;

/* Independent streamed score. Peaking retains its own adaptive threshold
 * and ROI accumulator. Sample original sensor rows, not LCD overlays.
 * The separate luma row also permits mismatched score and peaking regions. */
typedef struct {
#if C3_FOCUS_COLOR_FAST && !C3_FOCUS_COLOR_565
    union { uint8_t prev_row[C3_FOCUS_W]; uint16_t color_prev[C3_FOCUS_W/2u]; };
#elif C3_FOCUS_COLOR
    union { uint8_t prev_row[C3_FOCUS_W]; uint32_t color_prev[C3_FOCUS_W/2u]; };
#else
    uint8_t prev_row[C3_FOCUS_W];
#endif
    uint32_t sum;
    uint32_t count;
    uint8_t mode, score, settled, skip_next;
} c3_score_t;
extern c3_score_t c3_score_state;
void c3_score_reset(c3_score_t *s);
void c3_score_begin_frame(c3_score_t *s, uint8_t mode);
/* Full sampling on alternate rendered frames unless peaking supplies the
 * score for free; sparse sampling every rendered frame. */
uint8_t c3_score_schedule_frame(c3_score_t *s, uint8_t mode, uint8_t shared);
/* Exact RGB luma LUT shared by independent score and peak renderer.
 * In RGB RAM builds the initialized tables are copied to SRAM by startup. */
#if C3_FOCUS_RGB_RAM && !C3_FOCUS_COLOR
extern uint16_t c3_luma_hi[256];
extern uint8_t c3_luma_lo[256];
#else
extern const uint16_t c3_luma_hi[256];
extern const uint8_t c3_luma_lo[256];
#endif
static inline __attribute__((always_inline)) uint8_t c3_luma_at(const uint8_t *p)
{
    return (uint8_t)((c3_luma_hi[p[0]] + c3_luma_lo[p[1]]) >> 3u);
}
#if C3_FOCUS_COLOR_565
/* Native RGB565 with one guard bit between components. The distance is
 * symmetric under exchanging the two pixels; use a single absolute index. */
#define C3_COLOR_DIST_COUNT 258016u
extern const uint8_t c3_color_dist[C3_COLOR_DIST_COUNT];
extern uint16_t c3_color_fast_lo[256];
void c3_color_fast_init(void);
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
#elif C3_FOCUS_COLOR_FAST
/* RGB444 with one guard bit between channels. The largest possible
 * packed difference is 15*(1024+32+1)=15855. Global sign symmetry
 * permits one byte per non-negative difference, not 32768 entries. */
#define C3_COLOR_DIST_COUNT 15856u
extern uint8_t c3_color_dist[C3_COLOR_DIST_COUNT];
extern uint8_t c3_color_fast_lo[256];
void c3_color_fast_init(void);
static inline __attribute__((always_inline)) uint32_t c3_color_pack(const uint8_t *p)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    uint16_t v;
    __builtin_memcpy(&v,p,2);
    return ((uint32_t)(v&0xf7u)<<6) | c3_color_fast_lo[v>>8];
#else
    return ((uint32_t)(p[0]&0xf7u)<<6) | c3_color_fast_lo[p[1]];
#endif
}
static inline __attribute__((always_inline)) unsigned c3_color_edge(uint32_t p,uint32_t left,uint32_t up)
{
    /* The maximum is taken independently per spatial direction. This
     * avoids cancellation even when horizontal/vertical hues differ. */
    unsigned dx=(unsigned)__builtin_abs((int)p-(int)left);
    unsigned dy=(unsigned)__builtin_abs((int)p-(int)up);
    return c3_color_dist[dx]+c3_color_dist[dy];
}
static inline __attribute__((always_inline)) uint8_t c3_color_visible(uint32_t p)
{
    return p!=0u;
}
#elif C3_FOCUS_COLOR
/* RGB565 -> three 6-bit channels in separate byte lanes (R,G,B).
 * The guard bit in each lane prevents cross-channel borrows. */
extern uint32_t c3_color_hi[256], c3_color_lo[256];
static inline __attribute__((always_inline)) uint32_t c3_color_pack(const uint8_t *p)
{
    return c3_color_hi[p[0]] | c3_color_lo[p[1]];
}
static inline __attribute__((always_inline)) uint32_t c3_color_absdiff(uint32_t a,uint32_t b)
{
    uint32_t d=(a|0x00808080u)-b;
    uint32_t neg=(~d & 0x00808080u)>>7;
    return ((d ^ (neg*127u)) + neg) & 0x007f7f7fu;
}
/* Strongest channel's L1 spatial gradient, on the existing 0..126 scale.
 * Adding the two packed differences cannot carry into another byte. */
static inline __attribute__((always_inline)) unsigned c3_color_edge(uint32_t p,uint32_t left,uint32_t up)
{
    uint32_t d=c3_color_absdiff(p,left)+c3_color_absdiff(p,up);
    unsigned r=d&127u,g=(d>>8)&127u,b=d>>16;
    unsigned rg=r>g?r:g;
    return rg>b?rg:b;
}
static inline __attribute__((always_inline)) uint8_t c3_color_visible(uint32_t p)
{
    return (uint8_t)(((p+0x007c7c7cu)&0x00808080u)!=0u);
}
#endif
uint8_t c3_score_luma_bytes(uint8_t hi, uint8_t lo);
uint8_t c3_score_row_active(uint8_t mode, uint16_t y);
void c3_score_sample_row(c3_score_t *s, uint16_t y, const uint8_t *raw_row);
void c3_score_end_frame(c3_score_t *s);
void c3_score_end_shared_center(c3_score_t *s, uint32_t roi_sum);
static inline uint8_t c3_score_is_center(uint8_t mode)
{
#if C3_SCORE_FULL_SP_ONLY
    (void)mode;
    return 0u;
#else
    return (uint8_t)(mode == C3_SCORE_CENTER || mode == C3_SCORE_CENTER_SPARSE);
#endif
}
void c3_focus_reset(c3_focus_t *state);
void c3_focus_begin_frame(c3_focus_t *state);
void c3_focus_end_frame(c3_focus_t *state);
/* 4x zoom analyses just 40x30 source samples in the displayed centre ROI.
 * Using their actual count preserves a meaningful normalised score. */
void c3_focus_end_frame_area(c3_focus_t *state, uint32_t roi_sample_count);

/* Returns 1 to paint a red peaking highlight. Always feed the original
 * camera pixel (before monochrome conversion, grid or OSD), so neither the
 * highlight nor previous rows feed back into the gradient estimator.
 * Compiled inline in the OPTIONAL peaking-only preview loop.
 */
static inline __attribute__((always_inline)) uint8_t
c3_focus_sample(c3_focus_t *s, uint16_t x, uint16_t y, uint16_t rgb565,
                uint8_t threshold)
{
    uint8_t r6 = (uint8_t)(((rgb565 >> 11) & 31u) << 1);
    uint8_t g6 = (uint8_t)((rgb565 >> 5) & 63u);
    uint8_t b6 = (uint8_t)((rgb565 & 31u) << 1);
    uint8_t lum = (uint8_t)((2u * r6 + 5u * g6 + b6) >> 3);
    uint8_t up = s->prev_row[x];
    uint8_t left = s->left_luma;
    s->prev_row[x] = lum;
    s->left_luma = lum;
    if (x == 0u || y == 0u) return 0u;
    uint8_t dx = lum >= left ? (uint8_t)(lum - left) : (uint8_t)(left - lum);
    uint8_t dy = lum >= up ? (uint8_t)(lum - up) : (uint8_t)(up - lum);
    uint8_t edge = (uint8_t)(dx + dy); /* max 126, never overflows */
    if (x >= C3_FOCUS_ROI_X0 && x < C3_FOCUS_ROI_X1 &&
        y >= C3_FOCUS_ROI_Y0 && y < C3_FOCUS_ROI_Y1) {
        s->roi_sum += edge;
    }
    /* Exclude dimmed OSD bands. 6-bit luminance > 3 rejects black noise. */
    return (uint8_t)(y >= 24u && y < 216u && lum > 3u && edge >= threshold);
}

/* Four corner brackets identify the region used for score calculation. */
static inline __attribute__((always_inline)) uint8_t
c3_focus_roi_corner(uint16_t x, uint16_t y)
{
    if (y < C3_FOCUS_ROI_Y0 || y >= C3_FOCUS_ROI_Y1 ||
        x < C3_FOCUS_ROI_X0 || x >= C3_FOCUS_ROI_X1) return 0u;
    if ((y == C3_FOCUS_ROI_Y0 || y == C3_FOCUS_ROI_Y1 - 1u) &&
        (x < C3_FOCUS_ROI_X0 + 13u || x >= C3_FOCUS_ROI_X1 - 13u)) return 1u;
    if ((x == C3_FOCUS_ROI_X0 || x == C3_FOCUS_ROI_X1 - 1u) &&
        (y < C3_FOCUS_ROI_Y0 + 13u || y >= C3_FOCUS_ROI_Y1 - 13u)) return 1u;
    return 0u;
}
#endif
