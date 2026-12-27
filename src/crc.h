#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

uint32_t crc24(const uint8_t *msg, size_t len);

/* Finds which single bit was flipped in a message of `bits` bits, given its
 * non-zero crc24() remainder. Returns the bit index (0 = first bit sent) or
 * -1 if no single-bit error gives that remainder. */
int crc24_error_bit(uint32_t rem, int bits);

#endif
