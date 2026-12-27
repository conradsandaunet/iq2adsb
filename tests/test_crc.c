#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "crc.h"

static const uint8_t KLM[14] = {0x8D,0x48,0x40,0xD6,0x20,0x2C,0xC3,0x71,0xC3,0x2C,0xE0,0x57,0x60,0x98};

static void flip(uint8_t *m, int bit) {
	m[bit / 8] ^= (uint8_t)(0x80U >> ((unsigned)bit % 8U));
}

int main(void) {
	uint8_t m[14];

	if (crc24(KLM, 14) != 0U) { puts("crc FEIL"); return 1; }

	(void)memcpy(m, KLM, sizeof m);
	for (int a = 0; a < 112; a++) {
		flip(m, a);
		/* every single-bit error is located exactly */
		if (crc24_error_bit(crc24(m, 14), 112) != a) { puts("1 bit FEIL"); return 1; }
		/* no two-bit error is mistaken for a single-bit error */
		for (int b = a + 1; b < 112; b++) {
			flip(m, b);
			uint32_t r = crc24(m, 14);
			if (r == 0U || crc24_error_bit(r, 112) != -1) { puts("2 bit FEIL"); return 1; }
			flip(m, b);
		}
		flip(m, a);
	}
	puts("crc OK");
	return 0;
}
