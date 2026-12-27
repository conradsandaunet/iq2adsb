#include <stdio.h>
#include <string.h>
#include "aircraft.h"

static const uint8_t KLM[14]  = {0x8D,0x48,0x40,0xD6,0x20,0x2C,0xC3,0x71,0xC3,0x2C,0xE0,0x57,0x60,0x98};
static const uint8_t EVEN[14] = {0x8D,0x40,0x62,0x1D,0x58,0xC3,0x82,0xD6,0x90,0xC8,0xAC,0x28,0x63,0xA7};
static const uint8_t VEL[14]  = {0x8D,0x48,0x50,0x20,0x99,0x44,0x09,0x94,0x08,0x38,0x17,0x5B,0x28,0x4F};

static aircraft_table_t g_t;   /* large: keep off the stack */

static int check_update(void)
{
    aircraft_table_init(&g_t, 52.0, 4.0);

    if (!aircraft_update(&g_t, KLM, 10.0)) return 1;
    if (!aircraft_update(&g_t, EVEN, 11.0)) return 1;
    if (!aircraft_update(&g_t, VEL, 12.0)) return 1;
    if (aircraft_count(&g_t) != 3U) return 1;

    const aircraft_t *k = aircraft_find(&g_t, 0x4840D6U);
    if (k == NULL || !k->has_callsign || strcmp(k->callsign, "KLM1023") != 0) return 1;
    if (k->has_alt || k->has_pos || k->has_vel) return 1;

    const aircraft_t *p = aircraft_find(&g_t, 0x40621DU);
    if (p == NULL || !p->has_alt || p->alt_ft != 38000) return 1;
    if (!p->has_pos || p->lat < 52.25 || p->lat > 52.265) return 1;

    const aircraft_t *v = aircraft_find(&g_t, 0x485020U);
    if (v == NULL || !v->has_vel || !v->has_vrate || v->vrate_fpm != -832) return 1;

    /* the same aircraft again: no new entry, msgs counted */
    if (!aircraft_update(&g_t, KLM, 20.0)) return 1;
    if (aircraft_count(&g_t) != 3U || k->msgs != 2U) return 1;
    return 0;
}

static int check_reject(void)
{
    uint8_t bad[14];
    aircraft_table_init(&g_t, 52.0, 4.0);
    (void)memcpy(bad, KLM, sizeof bad);
    bad[13] ^= 0x01U;                           /* CRC fails */
    if (aircraft_update(&g_t, bad, 1.0)) return 1;
    if (aircraft_count(&g_t) != 0U) return 1;

    /* far away receiver: position is outside 180 NM and not stored */
    aircraft_table_init(&g_t, 60.0, 11.0);
    if (!aircraft_update(&g_t, EVEN, 1.0)) return 1;
    const aircraft_t *p = aircraft_find(&g_t, 0x40621DU);
    if (p == NULL || p->has_pos || !p->has_alt) return 1;
    return 0;
}

static int check_expire(void)
{
    aircraft_table_init(&g_t, 52.0, 4.0);
    (void)aircraft_update(&g_t, KLM, 10.0);
    (void)aircraft_update(&g_t, EVEN, 50.0);
    if (aircraft_expire(&g_t, 60.0, 60.0) != 0U) return 1;   /* both within 60 s */
    if (aircraft_expire(&g_t, 80.0, 60.0) != 1U) return 1;   /* KLM is 70 s old */
    if (aircraft_count(&g_t) != 1U) return 1;
    if (aircraft_find(&g_t, 0x4840D6U) != NULL) return 1;
    return 0;
}

static int check_full(void)
{
    aircraft_table_init(&g_t, 52.0, 4.0);
    for (size_t i = 0U; i < AIRCRAFT_MAX; i++) {
        g_t.ac[i].used = true;
        g_t.ac[i].icao = 0x100000U + (uint32_t)i;
        g_t.ac[i].last_seen = 100.0 + (double)i;
    }
    /* oldest is index 0 (100 s); a new aircraft replaces it */
    if (!aircraft_update(&g_t, KLM, 500.0)) return 1;
    if (aircraft_count(&g_t) != AIRCRAFT_MAX) return 1;
    if (aircraft_find(&g_t, 0x100000U) != NULL) return 1;
    if (aircraft_find(&g_t, 0x4840D6U) == NULL) return 1;
    return 0;
}

int main(void)
{
    if (check_update()) { puts("update FEIL"); return 1; }
    if (check_reject()) { puts("reject FEIL"); return 1; }
    if (check_expire()) { puts("expire FEIL"); return 1; }
    if (check_full())   { puts("full FEIL");   return 1; }
    puts("aircraft OK");
    return 0;
}
