#ifndef VIGIL_STARK_INTERNAL_H
#define VIGIL_STARK_INTERNAL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stark/stark.h"

/* p - 1 = 15 * 2^27. Extension basis 1, u, v, uv with u^2 = 31
   and v^2 = u. All field operations take reduced coordinates. */
enum {
  PRIME = 2013265921, GEN = 31, HALF = (PRIME+1)/2,
  RATE = 16, DEGREE = 4, QUERIES = 80, MASK = 4*QUERIES,
  MAX_LAYERS = 18, HEADER = 48, SELECTORS = 8
};
typedef struct { F a, b, c, d; } Ext;
static inline F fp_add(F a, F b) {
  F c = a+b;
  return c >= PRIME ? c-PRIME : c;
}
static inline F fp_sub(F a, F b) { return a >= b ? a-b : a+PRIME-b; }
static inline F fp_mul(F a, F b) { return (F)(((uint64_t)a*b) % PRIME); }
static inline Ext base(F a) { Ext x = {a,0,0,0}; return x; }
static inline int xeq(Ext x, Ext y) {
  return x.a==y.a && x.b==y.b && x.c==y.c && x.d==y.d;
}
static inline Ext xadd(Ext x, Ext y) {
  Ext z = {fp_add(x.a,y.a),fp_add(x.b,y.b),fp_add(x.c,y.c),fp_add(x.d,y.d)};
  return z;
}
static inline Ext xsub(Ext x, Ext y) {
  Ext z = {fp_sub(x.a,y.a),fp_sub(x.b,y.b),fp_sub(x.c,y.c),fp_sub(x.d,y.d)};
  return z;
}
static inline Ext scale(Ext x, F k) {
  Ext z = {fp_mul(x.a,k),fp_mul(x.b,k),fp_mul(x.c,k),fp_mul(x.d,k)};
  return z;
}
F fp_pow(F x, unsigned e);
const uint64_t *keccak_rounds(void);
const unsigned *keccak_rotations(void);
Ext xmul(Ext x, Ext y);
int xinv(Ext x, Ext *out);
int transform(Ext *a, unsigned n, int inverse);
int transform_base(F *a, unsigned n, int inverse);
void pack32(unsigned char *p, uint32_t x);
uint32_t unpack32(const unsigned char *p);
int trace_shape(const Trace *t);
F equation(const F *q, const F *v);

#endif
