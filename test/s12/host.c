/* Run this fixture first as a control with the S10 implementation.
   The two builds use the same Trace, Suite, claim and assertions. */
#include "stark/internal.h"

#if defined(S12_CONTROL)
#define make_proof stark_prove
#define check_proof stark_verify
#elif defined(S12_LIGERO)
#include "ligero/ligero.h"
#define make_proof ligero_prove
#define check_proof ligero_verify
#else
#error Choose the prover under test
#endif

/* The public input is 7 and the output is 49. Row four has a copy
   constraint only. The padded suffix belongs to the zero wire. */
static int square(Trace *t) {
  if (!trace_begin(t)) return 0;
  const Row r[] = {
    {{0,1,0,0,0},{0,0,0},{0,0,0}},
    {{0,1,0,0,PRIME-7},{1,0,0},{7,0,0}},
    {{1,0,0,PRIME-1,0},{1,1,2},{7,7,49}},
    {{0,1,0,0,PRIME-49},{2,0,0},{49,0,0}},
    {{0,0,0,0,0},{1,0,0},{7,0,0}}
  };
  memcpy(t->row,r,sizeof r);
  t->used = 5;
  t->wires = 3;
  t->n = MIN_ROWS;
  return trace_satisfied(t);
}

static int reject_value(Trace *t, Hash claim, unsigned row, F value) {
  Proof p = {0};
  F saved = t->row[row].v[0];
  t->row[row].v[0] = value;
  int ok = !trace_satisfied(t) && !make_proof(t,&production_suite,claim,&p);
  t->row[row].v[0] = saved;
  free(p.bytes);
  return ok;
}

static int public_checks(Trace *t, Hash claim, const Proof *p) {
  const Suite *s = &production_suite;
  unsigned char *b = p->bytes;
  unsigned n = p->n;
  if (!b || !n || n > MAX_PROOF) return 0;
  /* Poison every private cell. The verifier must use the public
     selectors, wire numbers, dimensions and claim only. */
  for (unsigned i = 0; i < t->n; ++i)
    for (unsigned j = 0; j < 3; ++j) t->row[i].v[j] = PRIME;
  if (!trace_shape(t) || trace_satisfied(t) || !check_proof(t,s,claim,b,n) ||
      check_proof(t,s,claim,NULL,n) || check_proof(t,s,claim,b,0) ||
      check_proof(t,s,claim,b,n-1)) return 0;
  unsigned char *extended = calloc(MAX_PROOF+1u,1);
  if (!extended) return 0;
  memcpy(extended,b,n);
  int bad = check_proof(t,s,claim,extended,n+1u) ||
            check_proof(t,s,claim,extended,MAX_PROOF+1u);
  free(extended);
  if (bad) return 0;
  const unsigned spots[] = {0,n/2,n-1};
  for (unsigned i = 0; i < sizeof spots / sizeof spots[0]; ++i) {
    b[spots[i]] ^= 1;
    bad = check_proof(t,s,claim,b,n);
    b[spots[i]] ^= 1;
    if (bad) return 0;
  }
  claim.b[31] ^= 1;
  if (check_proof(t,s,claim,b,n)) return 0;
  claim.b[31] ^= 1;
  t->row[3].q[4]++;
  if (check_proof(t,s,claim,b,n)) return 0;
  t->row[3].q[4]--;
  t->row[2].wire[0] = 2;
  if (check_proof(t,s,claim,b,n)) return 0;
  t->row[2].wire[0] = 1;
  t->row[t->n-1].q[4] = 1;
  if (check_proof(t,s,claim,b,n)) return 0;
  t->row[t->n-1].q[4] = 0;
  t->row[t->n-1].wire[2] = 1;
  if (check_proof(t,s,claim,b,n)) return 0;
  t->row[t->n-1].wire[2] = 0;
  return check_proof(t,s,claim,b,n);
}

#if defined(S12_LIGERO)
#include "protocol_cases.h"
#include "algebra.h"

static int all_sizes(Trace *t, Hash claim) {
  const Suite *s = &production_suite;
  for (unsigned n = MIN_ROWS; n <= MAX_ROWS; n *= 2) {
    /* The last active row shares a nonzero wire with the first group.
       The final row of the final group is still padding. */
    t->n = n;
    t->used = n-1;
    t->row[n-2] = t->row[4];
    Layout12 d;
    Proof p = {0};
    int ok = reject_value(t,claim,n-2,8) && ligero_layout(n,&d) &&
             ligero_prove(t,s,claim,&p) && p.n == d.bytes &&
             ligero_verify(t,s,claim,p.bytes,p.n);
    if (ok) {
      t->row[n-2].wire[0] = 2;
      ok = !ligero_verify(t,s,claim,p.bytes,p.n);
    }
    free(p.bytes);
    memset(&t->row[n-2],0,sizeof(Row));
    if (!ok || printf("checked %u rows, %u bytes\n",n,d.bytes) < 0) return 0;
  }
  t->n = MIN_ROWS;
  t->used = 5;
  return 1;
}
#endif

int main(void) {
  Trace t = {0};
  Proof a = {0}, b = {0};
  const Suite *s = &production_suite;
  Hash claim = {{1}};
  int ok = square(&t) &&
#if defined(S12_LIGERO)
           algebra() && protocol(&t,claim) && all_sizes(&t,claim) &&
#endif
           reject_value(&t,claim,2,6) &&
           reject_value(&t,claim,4,8) && reject_value(&t,claim,t.n-1,1) &&
           make_proof(&t,s,claim,&a) && make_proof(&t,s,claim,&b) &&
           a.bytes && b.bytes && a.n && a.n <= MAX_PROOF && a.n == b.n &&
           memcmp(a.bytes,b.bytes,a.n) != 0 &&
           check_proof(&t,s,claim,b.bytes,b.n) && public_checks(&t,claim,&a);
  free(a.bytes);
  free(b.bytes);
  free(t.row);
  if (!ok) return 1;
  return puts("ok shared trace and public verification") < 0 ? 2 : 0;
}
