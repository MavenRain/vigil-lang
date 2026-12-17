#include "stark/protocol.h"

/* Columns 0..4 select the row equation. Columns 5..7 hold the
   next position in a cycle through every use of the same wire.
   Position (row i, column j) has label g^j * omega^i. */
int selectors(Public *pub, const Trace *t, unsigned len) {
  if (len < t->n || len > RATE*MAX_ROWS) return 0;
  for (unsigned j = 0; j < SELECTORS; ++j) {
    pub->q[j] = calloc(len,sizeof(F));
    if (!pub->q[j]) return 0;
  }
  unsigned *last = calloc(t->wires,sizeof *last);
  if (!last) return 0;
  F omega = fp_pow(GEN,(PRIME-1)/t->n), x = 1;
  for (unsigned i = 0; i < t->n; ++i) {
    const Row *r = &t->row[i];
    for (unsigned j = 0; j < 5; ++j) pub->q[j][i] = r->q[j];
    F label = x;
    for (unsigned j = 0; j < 3; ++j) {
      unsigned id = r->wire[j];
      if (last[id]) {
        unsigned prev = last[id]-1;
        F *next = &pub->q[5+prev%3][prev/3];
        pub->q[5+j][i] = *next;
        *next = label;
      } else pub->q[5+j][i] = label;
      last[id] = 3*i+j+1;
      label = fp_mul(label,GEN);
    }
    x = fp_mul(x,omega);
  }
  free(last);
  return 1;
}

void release_public(Public *pub) {
  for (unsigned j = 0; j < SELECTORS; ++j) free(pub->q[j]);
}

int basis(Basis *a, unsigned n) {
  a->h = malloc(n*sizeof(F));
  a->prefix = malloc(n*sizeof(F));
  a->weight = malloc(n*sizeof(F));
  if (!a->h || !a->prefix || !a->weight) return 0;
  F step = fp_pow(GEN,(PRIME-1)/n);
  a->h[0] = 1;
  for (unsigned i = 1; i < n; ++i) a->h[i] = fp_mul(a->h[i-1],step);
  return 1;
}

void release_basis(Basis *a) {
  free(a->h);
  free(a->prefix);
  free(a->weight);
}

/* The verifier interpolates only at sampled pairs. Batch inversion
   gives all L_i(x) from one field inverse. For -x, rotate by n/2. */
int evaluate_public(const Public *pub, Basis *a, unsigned n, F x, F out[2][SELECTORS]) {
  F den = 1;
  for (unsigned j = 0; j < n; ++j) {
    a->prefix[j] = den;
    den = fp_mul(den,fp_sub(x,a->h[j]));
  }
  if (!den) return 0;
  F scale_inv = fp_pow(fp_mul(n,den),PRIME-2);
  F inv = fp_mul(fp_sub(fp_pow(x,n),1),scale_inv);
  for (unsigned j = n; j; --j) {
    unsigned i = j-1;
    a->weight[i] = fp_mul(a->h[i],fp_mul(a->prefix[i],inv));
    inv = fp_mul(inv,fp_sub(x,a->h[i]));
  }
  for (unsigned j = 0; j < SELECTORS; ++j) {
    F pos = 0, neg = 0;
    const F *q = pub->q[j];
    for (unsigned i = 0; i < n; ++i) {
      pos = fp_add(pos,fp_mul(q[i],a->weight[i]));
      neg = fp_add(neg,fp_mul(q[i],a->weight[i^(n/2)]));
    }
    out[0][j] = pos;
    out[1][j] = neg;
  }
  return 1;
}
