#ifndef VIGIL_SLH_H
#define VIGIL_SLH_H

#include <stddef.h>

enum {
  SLH_KEY = 32, SLH_SIG = 7856, SLH_ROSTER = 32,
  SLH_FRAME = 16, SLH_HEADER = 8 + 8 * SLH_FRAME,
  SLH_MESSAGE = SLH_HEADER + 3 * SLH_ROSTER * (SLH_KEY + 1) + 8
};

typedef struct {
  unsigned char signature[SLH_SIG];
  unsigned char message[SLH_MESSAGE];
} SlhEvidence;

/* The key lives inside the signed roster. Both buffers have fixed bounds. */
int slh_verify(const SlhEvidence *e, size_t bytes, size_t key_offset);

#endif
