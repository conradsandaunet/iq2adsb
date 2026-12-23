#ifndef CRC_H
#define CRC_H

#include <stddef.h>
#include <stdint.h>

uint32_t crc24(const uint8_t *msg, size_t len);

#endif
