#include "ligero/internal.h"

/* Check message restrictions independently of the transcript. */
static int algebra(void) {
  F v[RESP12] = {0}, x[WIDTH12] = {0};
  F *q = v+K12, *p = q+Q12;
  Layout12 d;
  Weights12 *w = calloc(1,sizeof *w);
  if (!w || !ligero_layout(MIN_ROWS,&d)) { free(w); return 0; }
  q[0] = 5;
  q[ELL12] = PRIME-4;
  p[0] = PRIME-1;
  p[ELL12] = 1;
  int ok = messages12(PRIME-ELL12,v) && !messages12(0,v);
  p[1] = 1;
  p[2] = PRIME-1;
  ok = ok && !messages12(PRIME-ELL12,v);
  memset(v,0,sizeof v);
  /* Column zero is evaluated at GEN. The product lane differs from
     A*B off the message domain. Include the final group and masks. */
  unsigned last = 4*d.groups-4;
  x[0] = 7;
  x[1] = 11;
  x[2] = 13;
  x[3+last] = 2;
  x[4+last] = 3;
  x[5+last] = 4;
  x[6+last] = 1;
  w->code[last+2] = 17;
  w->linear[last][1] = 19;
  w->product[d.groups-1] = 23;
  v[0] = 7+4*17;
  q[0] = 11;
  q[1] = 2*19;
  p[0] = 13+23*5;
  ok = ok && opening12(&d,w,0,x,v);
  const unsigned changes[] = {0,K12,K12+Q12};
  for (unsigned i = 0; i < 3; ++i) {
    ++v[changes[i]];
    ok = ok && !opening12(&d,w,0,x,v);
    --v[changes[i]];
  }
  x[6+last] = 6;
  ok = ok && !opening12(&d,w,0,x,v);
  free(w);
  return ok;
}
