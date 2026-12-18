#ifndef VIGIL_LIGERO_H
#define VIGIL_LIGERO_H

#include "stark/stark.h"

typedef struct {
  unsigned ell, groups, k, columns, queries, height;
  unsigned code, linear, quadratic, opening, bytes;
} Layout12;

int ligero_layout(unsigned rows, Layout12 *layout);
int ligero_prove(const Trace *t, const Suite *s, Hash claim, Proof *out);
int ligero_verify(const Trace *t, const Suite *s, Hash claim,
                  const unsigned char *proof, size_t size);

#endif
