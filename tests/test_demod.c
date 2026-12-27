#undef NDEBUG       /* the asserts are the test: keep them in Release */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "demod.h"

#define TOTAL_SAMPLES (DEMOD_CHUNK_SAMPLES + 5000U)

static uint8_t g_iq[TOTAL_SAMPLES * 2U];
static uint8_t g_found[8][DEMOD_MSG_BYTES];
static int g_count;
static int g_ticks;

static const uint8_t KLM[DEMOD_MSG_BYTES] = {
    0x8D, 0x48, 0x40, 0xD6, 0x20, 0x2C, 0xC3,
    0x71, 0xC3, 0x2C, 0xE0, 0x57, 0x60, 0x98};

static const uint8_t POS[DEMOD_MSG_BYTES] = {
    0x8D, 0x40, 0x62, 0x1D, 0x58, 0xC3, 0x82,
    0xD6, 0x90, 0xC8, 0xAC, 0x28, 0x63, 0xA7};

static void on_msg(const uint8_t msg[DEMOD_MSG_BYTES], void *ctx)
{
    (void)ctx;
    if (g_count < 8) {
        (void)memcpy(g_found[g_count], msg, DEMOD_MSG_BYTES);
    }
    g_count++;
}

static void on_tick(void *ctx)
{
    (void)ctx;
    g_ticks++;
}

static void set_sample(size_t s, unsigned amp)
{
    g_iq[2U * s] = (uint8_t)(127U + amp);
}

static void put_msg(size_t at, const uint8_t *msg, unsigned amp)
{
    set_sample(at + 0U, amp);
    set_sample(at + 2U, amp);
    set_sample(at + 7U, amp);
    set_sample(at + 9U, amp);
    for (size_t bit = 0U; bit < 112U; bit++) {
        unsigned one = (msg[bit / 8U] >> (7U - (bit % 8U))) & 1U;
        set_sample(at + DEMOD_PREAMBLE_SAMPLES + (2U * bit) + (one ? 0U : 1U), amp);
    }
}

int main(void)
{
    demod_stats_t st = {0U, 0U, 0U, 0U};
    uint8_t one[DEMOD_MSG_BYTES];
    uint8_t two[DEMOD_MSG_BYTES];
    uint8_t other[DEMOD_MSG_BYTES];

    for (size_t s = 0U; s < TOTAL_SAMPLES; s++) {
        g_iq[2U * s]        = (uint8_t)(127U + (s % 3U));   /* small noise */
        g_iq[(2U * s) + 1U] = 127U;
    }

    (void)memcpy(one, KLM, sizeof one);
    one[5] ^= 0x01U;                    /* one wrong bit */
    (void)memcpy(two, one, sizeof two);
    two[9] ^= 0x10U;                    /* two wrong bits */
    (void)memcpy(other, POS, sizeof other);
    other[8] ^= 0x04U;                  /* one wrong bit, unknown aircraft */

    put_msg(500U, one, 100U);                           /* before KLM is known: rejected */
    put_msg(1000U, KLM, 100U);                          /* normal */
    put_msg(DEMOD_CHUNK_SAMPLES - 100U, KLM, 60U);      /* straddles chunk edge */
    put_msg(5000U, one, 100U);                          /* corrected */
    put_msg(6000U, two, 100U);                          /* rejected */
    put_msg(7000U, other, 100U);                        /* rejected */

    FILE *f = tmpfile();
    assert(f != NULL);
    assert(fwrite(g_iq, 2U, TOTAL_SAMPLES, f) == TOTAL_SAMPLES);
    rewind(f);

    demod_init();
    assert(demod_run(f, on_msg, on_tick, NULL, &st) == 0);
    (void)fclose(f);

    (void)printf("preambles=%llu crc_ok=%llu fixed=%llu found=%d\n",
                 (unsigned long long)st.preambles,
                 (unsigned long long)st.crc_ok,
                 (unsigned long long)st.fixed, g_count);
    assert(g_count == 3);
    assert(st.crc_ok == 2U);
    assert(st.fixed == 1U);
    assert(g_ticks == 2);                               /* one per block */
    assert(memcmp(g_found[0], KLM, DEMOD_MSG_BYTES) == 0);
    assert(memcmp(g_found[1], KLM, DEMOD_MSG_BYTES) == 0);
    assert(memcmp(g_found[2], KLM, DEMOD_MSG_BYTES) == 0);
    (void)puts("demod OK");
    return 0;
}
