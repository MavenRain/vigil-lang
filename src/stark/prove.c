#include "stark/protocol.h"

static int folds(Protocol *p, Tree *trees, const Columns *v, FILE *rng, Ext *layer) {
  unsigned len = p->length;
  const unsigned delta = DEGREE*p->n-(p->n+MASK);
  F g = GEN, omega = fp_pow(GEN,(PRIME-1)/len);
  F weight = fp_pow(g,delta), step = fp_pow(omega,delta);
  for (unsigned i = 0; i < len; ++i) {
    Point r;
    for (unsigned j = 0; j < 3; ++j) r.v[j] = v->v[j][i];
    r.z = v->z[i];
    r.q = v->q[i];
    r.r = v->r[i];
    layer[i] = batch(p,&r,weight);
    weight = fp_mul(weight,step);
  }
  for (unsigned j = 0; j < p->rounds; ++j) {
    F inverse = fp_pow(g,PRIME-2), inc = fp_pow(omega,PRIME-2);
    len /= 2;
    for (unsigned i = 0; i < len; ++i) {
      layer[i] = fold_pair(layer[i],layer[i+len],inverse,p->eta[j]);
      inverse = fp_mul(inverse,inc);
    }
    if (j+1 < p->rounds) {
      unsigned tag = T_BOTH+j+1;
      if (!commit(p,&trees[tag],rng,tag,NULL,layer)) return 0;
    }
    g = fp_mul(g,g);
    omega = fp_mul(omega,omega);
  }
  if (len != RATE/DEGREE) return 0;
  p->last = layer[0];
  for (unsigned i = 1; i < len; ++i) if (!xeq(p->last,layer[i])) return 0;
  return sample(p);
}

static int encode_proof(const Protocol *p, const Tree *trees, Cursor *w) {
  if (!put(w,p->header,HEADER)) return 0;
  for (unsigned i = 1; i <= p->rounds+2; ++i)
    if (!put(w,p->roots[i].b,32)) return 0;
  unsigned char last[16];
  pack_ext(last,p->last);
  if (!put(w,last,sizeof last)) return 0;
  for (unsigned j = 0; j < QUERIES; ++j) {
    unsigned i = p->query[j];
    if (!emit_opening(w,&trees[T_VALUES],i) ||
        !emit_opening(w,&trees[T_PRODUCT],i) ||
        !emit_opening(w,&trees[T_PRODUCT],(i+RATE)%(p->length/2)) ||
        !emit_opening(w,&trees[T_BOTH],i)) return 0;
    for (unsigned k = 1; k < p->rounds; ++k) {
      const Tree *t = &trees[T_BOTH+k];
      if (!emit_opening(w,t,i%t->leaves)) return 0;
    }
  }
  return w->pos == w->size;
}

int stark_prove(const Trace *t, const Suite *s, Hash claim, Proof *out) {
  Protocol p;
  if (!initialize(&p,t,s,claim) || !trace_satisfied(t)) return 0;
  FILE *rng = fopen("/dev/urandom","rb");
  if (!rng) return 0;
  Public pub = {0};
  Columns v = {0};
  Tree trees[ROOTS] = {0};
  Ext *layer = malloc(p.length*sizeof *layer);
  Cursor w = {0,p.size,malloc(p.size),NULL};
  int ok = w.out && layer && selectors(&pub,t,p.length) &&
           extend(&p,&v,t,rng) &&
           commit(&p,&trees[T_VALUES],rng,T_VALUES,&v,NULL) &&
           product_column(&p,&v,t,&pub,rng) &&
           commit(&p,&trees[T_PRODUCT],rng,T_PRODUCT,&v,NULL) &&
           quotient(&p,&v,&pub,rng) &&
           commit(&p,&trees[T_BOTH],rng,T_BOTH,&v,NULL) &&
           folds(&p,trees,&v,rng,layer) && encode_proof(&p,trees,&w);
  if (fclose(rng)) ok = 0;
  free(layer);
  release_columns(&v);
  release_public(&pub);
  for (unsigned i = 1; i < ROOTS; ++i) release_tree(&trees[i]);
  if (!ok) { free(w.out); return 0; }
  out->bytes = w.out;
  out->n = w.size;
  return 1;
}
