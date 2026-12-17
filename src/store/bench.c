/* An explicit comparison, with no path from the measured proofs to
   acceptance or storage. The production verifier has a fixed suite. */
#include <time.h>
#include "store/execution.h"

static double seconds(void) {
  clock_t t = clock();
  return t == (clock_t)-1 ? -1.0 : (double)t/(double)CLOCKS_PER_SEC;
}

static int measure(Plan *p, const Machine *m, const Suite *s,
                   const Execution *x, const Execution *y) {
  Proof proof = {0};
  double t0 = seconds();
  Hash def = definitions(p,m,s->definition);
  Hash claim = statement(s,def,x);
  double t1 = seconds();
  if (!stark_prove(&x->trace,s,claim,&proof))
    return fault(p->r,"PROOF_GENERATE",NULL,"candidate prover failed");
  double t2 = seconds();
  Hash check = definitions(p,m,s->definition);
  Hash expected = statement(s,check,y);
  double t3 = seconds();
  int ok = !memcmp(def.b,check.b,32) && !memcmp(claim.b,expected.b,32) &&
           stark_verify(&y->trace,s,expected,proof.bytes,proof.n);
  double t4 = seconds();
  free(proof.bytes);
  if (!ok) return fault(p->r,"PROOF_VERIFY",NULL,"candidate verification failed");
  if (t0 < 0 || t1 < t0 || t2 < t1 || t3 < t2 || t4 < t3)
    return fault(p->r,"IO",NULL,"cannot read CPU clock");
  if (printf("definition=%s trace=%s verifier=%s bytes=%u bind_s=%.6f "
             "prove_s=%.6f rebind_s=%.6f verify_s=%.6f\n",
             hash_name(s->definition),hash_name(s->trace),hash_name(s->verifier),
             proof.n,t1-t0,t2-t1,t3-t2,t4-t3) < 0 || fflush(stdout))
    return fault(p->r,"IO",NULL,"cannot print measurements");
  return 1;
}

int benchmark(const char *file, int argc, char **args, Report *r) {
  Claim c;
  if (!parse_claim(&c,1,argc,args,r)) return 0;
  Plan p = {0};
  Machine m = {0};
  Execution x = {0}, y = {0};
  p.r = r;
  kernel_init(&p.k);
  double start = seconds();
  int ok = source_machine(&p,&m,file);
  double admitted = seconds();
  Claim public_input;
  if (ok) ok = execution(&p,&m,&c,&x) && public_claim(&public_input,x.public_data) &&
               execution(&p,&m,&public_input,&y) && trace_satisfied(&x.trace);
  double built = seconds();
  if (ok && (start < 0 || admitted < start || built < admitted ||
             printf("entry=%s definitions=%d active=%u padded=%u wires=%u "
                    "admit_s=%.6f two_traces_s=%.6f\n",args[0],p.count,x.trace.used,
                    x.trace.n,x.trace.wires,admitted-start,built-admitted) < 0 ||
             fflush(stdout)))
    ok = fault(r,"IO",NULL,"cannot time checked program");
  for (unsigned i = 1; ok && i <= 3; ++i) {
    for (unsigned j = 1; ok && j <= 3; ++j) {
      if (i == j) continue;
      Suite s = {i,j,6-i-j};
      ok = measure(&p,&m,&s,&x,&y);
    }
  }
  free(y.trace.row);
  free(x.trace.row);
  arena_release(&p.k.arena);
  return ok || fault(r,"PROOF_TRACE",NULL,"claim does not satisfy the execution trace");
}
