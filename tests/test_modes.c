#include <stdio.h>
#include <string.h>
#include "modes.h"

static int check_klm(void) {
    const uint8_t msg[14] = {0x8D,0x48,0x40,0xD6,0x20,0x2C,0xC3,0x71,0xC3,0x2C,0xE0,0x57,0x60,0x98};
    modes_msg_t m;
    char cs[9];
    int32_t alt;
    if (!modes_parse(msg, &m)) return 1;
    modes_callsign(msg, cs);
    if (m.icao != 0x4840D6U || m.tc != 4U || strcmp(cs, "KLM1023 ") != 0) return 1;
    if (modes_altitude(msg, &alt)) return 1;   /* TC 4 has no altitude */
    return 0;
}

static int check_altitude(void) {
    /* airborne position, TC 11, 38000 ft */
    const uint8_t msg[14] = {0x8D,0x40,0x62,0x1D,0x58,0xC3,0x82,0xD6,0x90,0xC8,0xAC,0x28,0x63,0xA7};
    modes_msg_t m;
    int32_t alt = 0;
    uint8_t g[14];

    if (!modes_parse(msg, &m)) return 1;
    if (m.icao != 0x40621DU || m.tc != 11U) return 1;
    if (!modes_altitude(msg, &alt) || alt != 38000) return 1;

    /* Q = 0 (Gillham): rejected. Q is bit 4 of the field = LSB of msg[5]. */
    memcpy(g, msg, sizeof g);
    g[5] = (uint8_t)(g[5] & ~0x01U);
    if (modes_altitude(g, &alt)) return 1;

    /* field = 0: not available */
    g[5] = 0U;
    g[6] = (uint8_t)(g[6] & 0x0FU);
    if (modes_altitude(g, &alt)) return 1;
    return 0;
}

static int check_velocity(void) {
    /* TC 19 subtype 1: 159 kt, track 182.88 deg, -832 ft/min */
    const uint8_t msg[14] = {0x8D,0x48,0x50,0x20,0x99,0x44,0x09,0x94,0x08,0x38,0x17,0x5B,0x28,0x4F};
    double spd = 0.0, trk = 0.0;
    int32_t vr = 0;
    bool vr_ok = false;
    if (!modes_velocity(msg, &spd, &trk, &vr, &vr_ok)) return 1;
    if (spd < 158.9 || spd > 159.4) return 1;
    if (trk < 182.7 || trk > 183.0) return 1;
    if (!vr_ok || vr != -832) return 1;
    /* a position message is not a velocity message */
    const uint8_t alt_msg[14] = {0x8D,0x40,0x62,0x1D,0x58,0xC3,0x82,0xD6,0x90,0xC8,0xAC,0x28,0x63,0xA7};
    if (modes_velocity(alt_msg, &spd, &trk, &vr, &vr_ok)) return 1;
    return 0;
}

int main(void) {
    if (check_klm())      { puts("klm FEIL");      return 1; }
    if (check_altitude()) { puts("altitude FEIL"); return 1; }
    if (check_velocity()) { puts("velocity FEIL"); return 1; }
    puts("modes OK");
    return 0;
}
