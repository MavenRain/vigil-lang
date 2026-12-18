/* The reader fixes all offsets from the public trace. */
#include "ligero/ligero.h"

static int rejects(Trace *t, Hash claim, Proof *p, unsigned at, unsigned replacement) {
  unsigned char *b = p->bytes+at;
  unsigned old = unpack32(b);
  pack32(b,replacement);
  int ok = old != replacement &&
    !ligero_verify(t,&production_suite,claim,p->bytes,p->n);
  pack32(b,old);
  return ok;
}

static int protocol(Trace *t, Hash claim) {
  const Suite *s = &production_suite;
  Proof p = {0}, q = {0};
  enum { CODE = 64, LINEAR = CODE+4*512, QUAD = LINEAR+4*767,
         FIRST = QUAD+4*1023, BRANCH = 4*(3+4*8), STEP = BRANCH+32*12 };
  if (!ligero_prove(t,s,claim,&p) || !p.bytes || p.n != FIRST+128*STEP ||
      memcmp(p.bytes,"VLG1",4) || !ligero_verify(t,s,claim,p.bytes,p.n) ||
      !ligero_prove(t,s,claim,&q) || !q.bytes || q.n != p.n ||
      !memcmp(p.bytes+32,q.bytes+32,32)) goto fail;
  /* Bind each header word, the root, all responses, every mask,
     all four lanes and both ends of a path. */
  const unsigned pos[] = {0,4,8,12,16,20,24,28,32,60,CODE,LINEAR,QUAD,
    FIRST,FIRST+4,FIRST+8,FIRST+12,FIRST+16,FIRST+20,FIRST+24,
    FIRST+BRANCH,FIRST+STEP-4,FIRST+127*STEP+BRANCH};
  for (unsigned i = 0; i < sizeof pos/sizeof pos[0]; ++i)
    if (!rejects(t,claim,&p,pos[i],unpack32(p.bytes+pos[i])^1)) goto fail;
  const unsigned fields[] = {CODE,LINEAR-4,LINEAR,QUAD-4,QUAD,FIRST-4,
                              FIRST,FIRST+BRANCH-4,FIRST+127*STEP+BRANCH-4};
  for (unsigned i = 0; i < sizeof fields/sizeof fields[0]; ++i)
    if (!rejects(t,claim,&p,fields[i],PRIME)) goto fail;
  unsigned char keep[STEP];
  memcpy(keep,p.bytes+FIRST,STEP);
  memcpy(p.bytes+FIRST,p.bytes+FIRST+STEP,STEP);
  if (ligero_verify(t,s,claim,p.bytes,p.n)) goto fail;
  memcpy(p.bytes+FIRST,q.bytes+FIRST,STEP);
  if (ligero_verify(t,s,claim,p.bytes,p.n)) goto fail;
  memcpy(p.bytes+FIRST,keep,STEP);
  if (ligero_verify(t,s,claim,p.bytes,SIZE_MAX)) goto fail;
  /* Public shape changes can retain exactly the same witness. */
  t->used++;
  if (!trace_satisfied(t) || ligero_verify(t,s,claim,p.bytes,p.n)) goto fail;
  t->used--;
  t->wires++;
  t->row[4].wire[2] = 3;
  if (!trace_satisfied(t) || ligero_verify(t,s,claim,p.bytes,p.n)) goto fail;
  t->row[4].wire[2] = 0;
  t->wires--;
  Suite wrong = *s;
  wrong.verifier = H_SHA256;
  if (ligero_verify(t,&wrong,claim,p.bytes,p.n) ||
      !ligero_verify(t,s,claim,p.bytes,p.n)) goto fail;
  free(p.bytes);
  free(q.bytes);
  return 1;
fail:
  free(p.bytes);
  free(q.bytes);
  return 0;
}
