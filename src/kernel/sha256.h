#ifndef VIGIL_SHA256_H
#define VIGIL_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t h[8];
  unsigned char block[64];
  uint64_t bytes;
} Sha256;

void sha256_start(Sha256 *d);
const uint32_t *sha256_rounds(void);
void sha256_write(Sha256 *d, const void *data, size_t n);
void sha256_end(Sha256 *d, unsigned char out[32]);

#endif
