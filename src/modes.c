#include <math.h>
#include <stdint.h>

#include "modes.h"
#include "crc.h"

bool modes_parse(const uint8_t msg[MODES_LONG_BYTES], modes_msg_t *out)
{
    if (msg == NULL || out == NULL) {
        return false;
    }
    if (crc24(msg, MODES_LONG_BYTES) != 0U) {
        return false;
    }

    out->df = (uint8_t)(msg[0] >> 3);
    if (out->df != 17U) {
        return false;
    }
    out->ca   = (uint8_t)(msg[0] & 0x07U);
    out->icao = ((uint32_t)msg[1] << 16) | ((uint32_t)msg[2] << 8) | msg[3];
    out->tc   = (uint8_t)(msg[4] >> 3);
    return true;
}

void modes_callsign(const uint8_t msg[MODES_LONG_BYTES], char out[9])
{
    static const char charset[] =
        "#ABCDEFGHIJKLMNOPQRSTUVWXYZ##### ###############0123456789######";

    uint64_t bits = 0U;
    for (int i = 5; i <= 10; i++) {
        bits = (bits << 8) | msg[i];
    }
    for (int c = 0; c < 8; c++) {
        unsigned shift = (unsigned)(42 - 6 * c);
        out[c] = charset[(bits >> shift) & 0x3FU];
    }
    out[8] = '\0';
}

bool modes_category(const uint8_t msg[MODES_LONG_BYTES], char out[3])
{
    if (msg == NULL || out == NULL) {
        return false;
    }
    uint8_t tc = (uint8_t)(msg[4] >> 3);
    uint8_t cat = (uint8_t)(msg[4] & 0x07U);
    if (tc < 1U || tc > 4U || cat == 0U) {
        return false;
    }
    out[0] = "DCBA"[tc - 1U];               /* TC 4 = A, 3 = B, 2 = C, 1 = D */
    out[1] = "01234567"[cat];
    out[2] = '\0';
    return true;
}

bool modes_altitude(const uint8_t msg[MODES_LONG_BYTES], int32_t *alt_ft)
{
    if (msg == NULL || alt_ft == NULL) {
        return false;
    }

    uint8_t tc = (uint8_t)(msg[4] >> 3);
    if (tc < 9U || tc > 18U) {
        return false;
    }

    /* 12-bit altitude field = ME bits 9..20 = msg[5] and upper nibble of msg[6] */
    uint32_t field = ((uint32_t)msg[5] << 4) | (uint32_t)(msg[6] >> 4);
    if (field == 0U) {
        return false;                       /* altitude not available */
    }
    if ((field & 0x10U) == 0U) {
        return false;                       /* Q = 0: Gillham code, unsupported */
    }

    /* Remove the Q bit (bit 4) and join the remaining 11 bits. */
    uint32_t n = ((field & 0x0FE0U) >> 1) | (field & 0x000FU);
    *alt_ft = ((int32_t)n * 25) - 1000;
    return true;
}

bool modes_velocity(const uint8_t *msg, double *speed_kt, double *track_deg, int32_t *vrate_fpm, bool *vrate_ok) {
    if(msg == NULL || speed_kt == NULL || track_deg == NULL ||
        vrate_fpm == NULL || vrate_ok == NULL) {
        return false;
    }
    if ((msg[4] >> 3) != 19U) {
        return false;
    }

    uint8_t subtype = (uint8_t)(msg[4] & 0x07U);
    if(subtype != 1U && subtype != 2U) {
        return false;
    }

    bool     west  = ((msg[5] >> 2) & 0x01U) != 0U;
    uint32_t ew    = ((uint32_t)(msg[5] & 0x03U) << 8) | msg[6];
    bool     south = ((msg[7] >> 7) & 0x01U) != 0U;
    uint32_t ns    = ((uint32_t)(msg[7] & 0x7FU) << 3) | (uint32_t)(msg[8] >> 5);
    if(ew == 0U || ns == 0U) {
        return false;                /* Velocity not avaible */
    }

    double scale = (subtype == 2U) ? 4.0 : 1.0;  /* supersonic: 4 kt steps */
    double v_ew = (double)(ew - 1U) * scale;
    double v_ns = (double)(ns - 1U) * scale;
    if (west) { v_ew = -v_ew; }
    if (south) { v_ns = -v_ns; }

    *speed_kt = sqrt((v_ew * v_ew) + (v_ns * v_ns));
    double trk = atan2(v_ew, v_ns) * (180.0 / 3.14159265358979323846);
    if(trk < 0.0) { trk += 360.0; }
    *track_deg = trk;

    uint32_t vr = ((uint32_t)(msg[8] & 0x07U) << 6) | (uint32_t)(msg[9] >> 2);
    if (vr == 0U) {
        *vrate_ok = false;
        *vrate_fpm = 0;
    } else {
        bool down = ((msg[8] >> 3) & 0x01U) != 0U;
        int32_t rate = ((int32_t)vr - 1) * 64;
        *vrate_fpm = down ? -rate : rate;
        *vrate_ok = true;
    }
    return true;
}

/* Number of longitude zones at a given latitude (NZ = 15). */
static int cpr_nl(double lat)
{
    const double pi = 3.14159265358979323846;
    double a = fabs(lat);
    if (a >= 87.0) {
        return (a > 87.0) ? 1 : 2;
    }
    if (a < 1e-9) {
        return 59;
    }
    double t = 1.0 - ((1.0 - cos(pi / 30.0)) / (cos(pi * a / 180.0) * cos(pi * a / 180.0)));
    return (int)floor((2.0 * pi) / acos(t));
}

static double cpr_mod(double x, double y)
{
    double r = fmod(x, y);
    return (r < 0.0) ? (r + y) : r;
}

bool modes_position_local(const uint8_t msg[MODES_LONG_BYTES],
                          double ref_lat, double ref_lon,
                          double *lat, double *lon)
{
    if (msg == NULL || lat == NULL || lon == NULL) {
        return false;
    }
    uint8_t tc = (uint8_t)(msg[4] >> 3);
    if (tc < 9U || tc > 18U) {
        return false;
    }

    int odd = (msg[6] >> 2) & 0x01;                       /* F flag */
    double lat_cpr = (double)(((uint32_t)(msg[6] & 0x03U) << 15) |
                              ((uint32_t)msg[7] << 7) | (uint32_t)(msg[8] >> 1)) / 131072.0;
    double lon_cpr = (double)(((uint32_t)(msg[8] & 0x01U) << 16) |
                              ((uint32_t)msg[9] << 8) | (uint32_t)msg[10]) / 131072.0;

    double dlat = 360.0 / ((odd != 0) ? 59.0 : 60.0);
    double j = floor(ref_lat / dlat) + floor(0.5 + (cpr_mod(ref_lat, dlat) / dlat) - lat_cpr);
    double rlat = dlat * (j + lat_cpr);

    int ni = cpr_nl(rlat) - odd;
    if (ni < 1) {
        ni = 1;
    }
    double dlon = 360.0 / (double)ni;
    double m = floor(ref_lon / dlon) + floor(0.5 + (cpr_mod(ref_lon, dlon) / dlon) - lon_cpr);
    double rlon = dlon * (m + lon_cpr);

    *lat = rlat;
    *lon = rlon;
    return true;
}




