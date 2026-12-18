#ifndef VIGIL_VERIFIER_PROOF_H
#define VIGIL_VERIFIER_PROOF_H

#include "verifier/code.h"

/* Digest slots are one word. Extension values use four separate
   registers in the basis 1, u, v, uv. The transcript and opening
   cursors do not alias the arithmetic workspace. */
enum {
  SINK11 = VP_FIRST, STATE11, ROOT11, BETA11 = ROOT11+ROOTS,
  GAMMA11 = BETA11+4, ALPHA11 = GAMMA11+4, MIX11 = ALPHA11+4,
  ETA11 = MIX11+36, LAST11 = ETA11+4*MAX_LAYERS,
  USED11 = LAST11+4, DRAW11, WORD11 = DRAW11+5, OFFSET11, SAMPLE11,
  WHICH11 = SAMPLE11+QUERIES+1, CUR11, AUX11, SAVED11,
  TAG11, HEAP11, HALF11, INDEX11, ORIGINAL11, SWAP11, SIDE11,
  TRACE11, Z11 = TRACE11+6, NEXT11 = Z11+8, BOTH11 = NEXT11+8,
  PUBLIC11 = BOTH11+16, X11 = PUBLIC11+16, VANISH11, NORM11, SHIFT11,
  POWER11, EXPONENT11, ACC11, EXPECT11, CHALLENGE11 = EXPECT11+4,
  POINT11, FOLD11 = POINT11+4*(V11_ARGUMENTS+V11_TERMS),
  INVERSE11 = FOLD11+8, WEIGHT11 = FOLD11+12
};

static inline void parameter(Code11 *g, unsigned i) { v11_op(g,VP_PARAM,i); }
static inline void require_constant(Code11 *g, unsigned n) {
  literal11(g,n); op(g,VP_EQ); check(g);
}
static inline void copy_word(Code11 *g, unsigned dst, unsigned src) {
  literal11(g,dst); literal11(g,src); op(g,VP_COPY);
}
static inline void read_bytes(Code11 *g, unsigned dst, unsigned from, unsigned n) {
  literal11(g,dst); literal11(g,from); v11_op(g,VP_READ,n);
}
static inline void copy_ext(Code11 *g, unsigned dst, unsigned src) {
  for (unsigned j = 0; j < 4; ++j) move(g,dst+j,src+j);
}
static inline void indexed(Code11 *g, unsigned base, unsigned index, unsigned stride) {
  get(g,index); literal11(g,32*stride); op(g,VP_MUL); plus_const(g,ADDRESS(base));
}

void v11_power(Code11 *g, unsigned exponent);
void v11_decode(Code11 *g, unsigned reg, unsigned offset, unsigned words);
void v11_arithmetic(Code11 *g);
void v11_equations(Code11 *g);
void v11_draw(Code11 *g);
void v11_transcript(Code11 *g);

#endif
