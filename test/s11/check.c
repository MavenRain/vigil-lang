/* Cross-check the admitted expression on extension values. Rebuild
   the public commitment after moving one copy to another wire. The
   test-only circuit must still reject the original proof even with
   fully consistent paths to the changed public polynomials. */
#include "verifier/code.h"
#include <inttypes.h>

static int evaluate_formula(const V11Formula *f, Ext *values) {
  if (f->arguments > V11_ARGUMENTS || f->count > V11_TERMS) return 0;
  for (unsigned i = 0; i < f->count; ++i) {
    const V11Term *t = &f->term[i];
    unsigned at = f->arguments+i;
    if (t->left >= at || t->right >= at || t->op > V11_TIMES) return 0;
    Ext a = values[t->left], b = values[t->right];
    values[at] = t->op == V11_TIMES ? xmul(a,b) : t->op == V11_PLUS ? xadd(a,b) : xsub(a,b);
  }
  return f->first < f->arguments+f->count && f->second < f->arguments+f->count;
}

static Ext coordinate(unsigned i) {
  F a = fp_pow(GEN,i);
  Ext v = {a,fp_sub(0,a),fp_mul(a,a),fp_add(a,1)};
  return v;
}

static int field_cases(const V11Guest *g) {
  if (g->draws != 16 || g->blocks != 128 || g->queries != QUERIES ||
      g->point.arguments != 33 || g->fold.arguments != 5) return 0;
  for (unsigned t = 0; t < 128; ++t) {
    Protocol p = {0};
    Point r;
    F selectors_at[SELECTORS];
    Ext v[V11_ARGUMENTS+V11_TERMS] = {{0}};
    for (unsigned j = 0; j < 3; ++j) r.v[j] = (v[j] = base(coordinate(t+j).a)).a;
    r.z = v[3] = coordinate(t+3);
    r.next = v[4] = coordinate(t+4);
    r.q = v[5] = coordinate(t+5);
    r.r = v[6] = coordinate(t+6);
    for (unsigned j = 0; j < SELECTORS; ++j)
      selectors_at[j] = (v[7+j] = base(coordinate(t+7+j).d)).a;
    v[15] = base(coordinate(t+15).a);
    p.beta = v[16] = coordinate(t+16);
    p.gamma = v[17] = coordinate(t+17);
    p.alpha = v[18] = coordinate(t+18);
    v[19] = base(coordinate(t+19).a);
    v[20] = base(coordinate(t+20).b);
    v[21] = base(coordinate(t+21).c);
    v[22] = base(1);
    v[23] = base(GEN);
    for (unsigned i = 0; i < 9; ++i) p.mix[i] = v[24+i] = coordinate(t+24+i);
    if (!evaluate_formula(&g->point,v)) return 0;
    Ext h = numerator(&p,&r,selectors_at,v[15].a,v[20].a);
    if (!xeq(v[g->point.first],xsub(h,scale(r.q,v[19].a))) ||
        !xeq(v[g->point.second],batch(&p,&r,v[21].a))) return 0;
    v[0] = r.q;
    v[1] = r.r;
    v[2] = base(coordinate(t+2).b);
    v[3] = p.beta;
    v[4] = base(HALF);
    if (!evaluate_formula(&g->fold,v) ||
        !xeq(v[g->fold.first],fold_pair(r.q,r.r,v[2].a,p.beta))) return 0;
  }
  return 1;
}

static int compare_openings(const Protocol *p, const unsigned char *proof,
                            const Public *pub, const Tree *t, Basis *a) {
  Protocol work = *p;
  unsigned cursor = HEADER;
  for (unsigned i = 1; i <= p->rounds+2; ++i) {
    memcpy(work.roots[i].b,proof+cursor,32);
    cursor += 32;
    if (!challenge(&work,i)) return 0;
  }
  if (!unpack_ext(proof+cursor,&work.last) || !sample(&work)) return 0;
  F step = fp_pow(GEN,(PRIME-1)/p->length);
  for (unsigned i = 0; i < QUERIES; ++i) {
    unsigned index = work.query[i];
    F q[2][SELECTORS];
    if (index >= t->leaves ||
        !evaluate_public(pub,a,p->n,fp_mul(GEN,fp_pow(step,index)),q)) return 0;
    for (unsigned j = 0; j < 2; ++j)
      for (unsigned k = 0; k < SELECTORS; ++k)
        if (q[j][k] != unpack32(t->data+index*64+j*32+k*4)) return 0;
  }
  return 1;
}

static int tree_for(const Trace *trace, const Protocol *p, const unsigned char *proof, Tree *t) {
  Public coeff = {0}, direct = {0};
  Basis a = {0};
  int ok = selectors(&coeff,trace,p->length) && selectors(&direct,trace,p->n) &&
           basis(&a,p->n) && public_coset(p,&coeff) && public_tree(p,&coeff,t) &&
           compare_openings(p,proof,&direct,t,&a);
  release_public(&coeff);
  release_public(&direct);
  release_basis(&a);
  return ok;
}

static int mutation(Plan *p, Machine *m, Execution *x, V11Guest *guest,
                    const char *input, const char *stem, const char *data) {
  V11Spec spec = {0};
  Protocol *v = &spec.protocol;
  const Suite *h = &production_suite;
  spec.program = definitions(p,m,h->definition);
  Hash claim = statement(h,spec.program,x);
  if (!initialize(v,&x->trace,h,claim) || x->trace.wires < 2) return 0;
  spec.size = v->size+QUERIES*(64+32*(v->rounds+1));
  Tree good = {0}, changed = {0};
  unsigned char *proof = malloc(v->size);
  V11Output *out = calloc(1,sizeof *out);
  FILE *f = fopen(input,"rb");
  int ok = f && proof && out && fread(proof,1,v->size,f) == v->size &&
           fgetc(f) == EOF && !ferror(f);
  if (f && fclose(f)) ok = 0;
  ok = ok && stark_verify(&x->trace,h,claim,proof,v->size) &&
       tree_for(&x->trace,v,proof,&good);
  x->trace.row[1].wire[0] = x->trace.row[1].wire[0] ? 0 : 1;
  ok = ok && trace_shape(&x->trace) &&
       !stark_verify(&x->trace,h,claim,proof,v->size) &&
       tree_for(&x->trace,v,proof,&changed) && memcmp(good.node[1].b,changed.node[1].b,32);
  if (ok) {
    spec.columns = changed.node[1];
    ok = v11_build(&spec,guest,out,p->r) && v11_artifacts(&spec,out,stem,p->r) &&
         v11_package(&spec,&changed,input,data,p->r);
  }
  release_tree(&changed);
  release_tree(&good);
  free(out);
  free(proof);
  return ok;
}

/* Exercise every padded size using an anchored zero trace. No
   artifact leaves this function. These are cost calculations only.
   Header contents and digest bytes cannot affect opcode charges. */
static int costs(void) {
  V11Guest guest;
  Trace t = {0};
  Report r = {0};
  V11Output *out = calloc(1,sizeof *out);
  int ok = out && v11_guest(&guest) && trace_begin(&t);
  uint64_t prev = 0;
  for (unsigned n = MIN_ROWS; ok && n <= MAX_ROWS; n *= 2) {
    V11Spec spec = {0};
    Protocol *p = &spec.protocol;
    t.used = t.n = n;
    if (!initialize(p,&t,&production_suite,spec.program)) { ok = 0; break; }
    spec.size = p->size+QUERIES*(64+32*(p->rounds+1));
    memset(out,0,sizeof *out);
    if (!v11_build(&spec,&guest,out,&r) || out->gas <= prev) { ok = 0; break; }
    prev = out->gas;
    uint64_t call = 21000+16*spec.size+out->gas, floor = 21000+40*spec.size;
    ok = printf("%u %u %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
                n,spec.size,out->fixed,out->query,out->gas,call > floor ? call : floor) > 0;
  }
  free(out);
  free(t.row);
  return ok && !fflush(stdout);
}

int main(int argc, char **argv) {
  if (argc == 2 && !strcmp(argv[1],"costs")) return costs() ? 0 : 1;
  if (argc != 5) return 2;
  Plan p = {0};
  Report report = {0};
  Machine m = {0};
  V11Guest guest;
  Execution x = {0};
  Claim claim = {0};
  char *args[] = {"forecast","484","0","1","1","1","1","0","0","0","1","0"};
  p.r = &report;
  kernel_init(&p.k);
  int ok = v11_guest(&guest) && field_cases(&guest) && source_machine(&p,&m,argv[1]) &&
           parse_claim(&claim,0,12,args,p.r) && execution(&p,&m,&claim,&x) &&
           mutation(&p,&m,&x,&guest,argv[2],argv[3],argv[4]);
  free(x.trace.row);
  arena_release(&p.k.arena);
  if (!ok) {
    fprintf(stderr,"S11 host check failed %s %s\n",report.code,report.message);
    return 1;
  }
  return puts("S11 field formulas and both public trees checked") < 0 || fflush(stdout) ? 1 : 0;
}
