#include "demod.h"
#include "crc.h"


#include <math.h>
#include <stdint.h>
#include <string.h>

#define MAG_SCALE 100.0

static uint16_t g_lut[256U * 256U];

void demod_init(void) {

    for(unsigned i = 0U; i < 256U; i++) {
        for(unsigned q = 0U; q < 256U; q++) {
            double di = (double)i - 127.5;
            double dq = (double)q - 127.5;
            g_lut[(i << 8) | q] = (uint16_t)lround(hypot(di,dq) * MAG_SCALE);
        }
    }
}

void demod_magnitude(const uint8_t *iq, uint16_t *mag, size_t n) {
    for(size_t k = 0U; k < n; k++) {
        mag[k] = g_lut[((unsigned)iq[2U * k] << 8) | iq[(2U * k) + 1U]];
    }
}

/* Preamble: pulses at samples 0, 2, 7, 9 (1 us each); the rest is low. */
static int preamble_ok(const uint16_t *m)
{
    if (!((m[0] > m[1]) && (m[1] < m[2]) && (m[2] > m[3]) && (m[3] < m[0]) &&
          (m[4] < m[0]) && (m[5] < m[0]) && (m[6] < m[0]) &&
          (m[7] > m[8]) && (m[8] < m[9]) && (m[9] > m[6]))) {
        return 0;
    }

    uint32_t high = ((uint32_t)m[0] + m[2] + m[7] + m[9]) / 6U;
    if ((m[4] >= high) || (m[5] >= high)) {
        return 0;
    }
    if ((m[11] >= high) || (m[12] >= high) || (m[13] >= high) || (m[14] >= high)) {
        return 0;
    }
    return 1;
}

/* PPM: first half of the bit period high = 1, second half high = 0 */
static void extract_bits(const uint16_t *m, uint8_t msg[DEMOD_MSG_BYTES]) {
    (void)memset(msg, 0, DEMOD_MSG_BYTES);
    for(size_t bit = 0U; bit < 112U; bit++) {
        uint16_t a = m[DEMOD_PREAMBLE_SAMPLES + (2U * bit)];
        uint16_t b = m[DEMOD_PREAMBLE_SAMPLES + (2U * bit) + 1U];
        if(a > b) {
            msg[bit / 8U] |= (uint8_t)(0x80U >> (bit % 8U));
        }
    }
}

size_t demod_scan(const uint16_t *mag, size_t n, demod_cb_t cb, void *ctx, demod_stats_t *st) {
    size_t i = 0U;
    uint8_t msg[DEMOD_MSG_BYTES];

    while ((i + DEMOD_FRAME_SAMPLES) <= n) {
        const uint16_t *m = &mag[i];

        if (preamble_ok(m) == 0) {
            i++;
            continue;
        }
        st->preambles++;

        extract_bits(m, msg);
        if (((msg[0] >> 3) == 17U) && (crc24(msg, DEMOD_MSG_BYTES) == 0U)) {
            st->crc_ok++;
            cb(msg, ctx);
            i += DEMOD_FRAME_SAMPLES;
        } else {
            i++;
        }
    }
    return i;
}

static uint8_t g_raw[DEMOD_CHUNK_SAMPLES * 2U];
static uint16_t g_mag[DEMOD_CHUNK_SAMPLES + DEMOD_FRAME_SAMPLES];

int demod_run(FILE *f, demod_cb_t cb, demod_tick_t tick, void *ctx, demod_stats_t *st)
{
    size_t have = 0U;

    if ((f == NULL) || (cb == NULL) || (st == NULL)) {
        return -1;
    }

    for (;;) {
        size_t got = fread(g_raw, 2U, DEMOD_CHUNK_SAMPLES, f);
        if (got == 0U) {
            break;
        }
        demod_magnitude(g_raw, &g_mag[have], got);
        st->samples += got;
        if (tick != NULL) {
            tick(ctx);
        }

        size_t total = have + got;
        size_t used = demod_scan(g_mag, total, cb, ctx, st);
        have = total - used;
        (void)memmove(g_mag, &g_mag[used], have * sizeof(g_mag[0]));
    }
    return 0;
}


