#include "stark/protocol.h"

/* Each committed trace column agrees with its execution values on
   H. Independent random polynomials hide its off-domain evaluations.
   Shift coefficients by g^i before the forward coset transform. */
static int conceal(F *x, unsigned n, unsigned len, FILE *rng) {
  if (!transform_base(x,n,1)) return 0;
  for (unsigned i = 0; i < MASK; ++i) {
    F r;
    if (!random_base(rng,&r)) return 0;
    x[i] = fp_sub(x[i],r);
    x[n+i] = r;
  }
  F shift = 1;
  for (unsigned i = 0; i < n+MASK; ++i) {
    x[i] = fp_mul(x[i],shift);
    shift = fp_mul(shift,GEN);
  }
  return transform_base(x,len,0);
}

static int coset(Ext *x, unsigned terms, unsigned len) {
  F shift = 1;
  for (unsigned i = 0; i < terms; ++i) {
    x[i] = scale(x[i],shift);
    shift = fp_mul(shift,GEN);
  }
  return transform(x,len,0);
}

int extend(Protocol *p, Columns *v, const Trace *t, FILE *rng) {
  for (unsigned j = 0; j < 3; ++j) {
    F *x = v->v[j] = calloc(p->length,sizeof(F));
    if (!x) return 0;
    for (unsigned i = 0; i < p->n; ++i) x[i] = t->row[i].v[j];
    if (!conceal(x,p->n,p->length,rng)) return 0;
  }
  return 1;
}

static Ext triple(const Protocol *p, const F *v, F a, F b, F c) {
  Ext x = xadd(xadd(base(v[0]),p->gamma),scale(p->beta,a));
  Ext y = xadd(xadd(base(v[1]),p->gamma),scale(p->beta,b));
  Ext z = xadd(xadd(base(v[2]),p->gamma),scale(p->beta,c));
  return xmul(xmul(x,y),z);
}

static Ext identity(const Protocol *p, const F *v, F x) {
  return triple(p,v,x,fp_mul(GEN,x),fp_mul(GEN*GEN,x));
}

int product_column(const Protocol *p, Columns *v, const Trace *t,
                   const Public *pub, FILE *rng) {
  const unsigned n = p->n;
  Ext *z = v->z = calloc(p->length,sizeof(Ext));
  if (!z) return 0;
  Ext acc = base(1);
  F omega = fp_pow(GEN,(PRIME-1)/n), h = 1;
  for (unsigned i = 0; i < n; ++i) {
    z[i] = acc;
    const F *a = t->row[i].v;
    Ext inv;
    if (!xinv(triple(p,a,pub->q[5][i],pub->q[6][i],pub->q[7][i]),&inv))
      return 0;
    acc = xmul(acc,xmul(identity(p,a,h),inv));
    h = fp_mul(h,omega);
  }
  if (!xeq(acc,base(1)) || !transform(z,n,1)) return 0;
  for (unsigned i = 0; i < MASK; ++i) {
    Ext r;
    if (!random_ext(rng,&r)) return 0;
    z[i] = xsub(z[i],r);
    z[i+n] = r;
  }
  return coset(z,n+MASK,p->length);
}

int divisor(unsigned n, F x, Divisor *d) {
  d->vanishing = fp_sub(fp_pow(x,n),1);
  if (!d->vanishing) return 0;
  d->reciprocal = fp_pow(d->vanishing,PRIME-2);
  d->norm = fp_mul(d->vanishing,fp_pow(n,PRIME-2));
  return 1;
}

/* gate + alpha * copy recurrence + alpha^2 * first-row boundary */
Ext numerator(const Protocol *p, const Point *r, const F *q, F x, F l0) {
  Ext perm = xsub(xmul(r->next,triple(p,r->v,q[5],q[6],q[7])),
                  xmul(r->z,identity(p,r->v,x)));
  Ext first = scale(xsub(r->z,base(1)),l0);
  return xadd(base(equation(q,r->v)),
              xmul(p->alpha,xadd(perm,xmul(p->alpha,first))));
}

/* Independently randomize each low column at its ordinary and
   shifted degree. R was committed before drawing these scalars. */
Ext batch(const Protocol *p, const Point *r, F shift) {
  Ext out = xadd(r->r,xmul(p->mix[0],r->q));
  for (unsigned i = 0; i < 4; ++i) {
    Ext k = xadd(p->mix[2*i+1],scale(p->mix[2*i+2],shift));
    out = xadd(out,i == 3 ? xmul(k,r->z) : scale(k,r->v[i]));
  }
  return out;
}

Ext fold_pair(Ext pos, Ext neg, F inverse, Ext eta) {
  Ext odd = scale(xsub(pos,neg),inverse);
  return scale(xadd(xadd(pos,neg),xmul(odd,eta)),HALF);
}

int public_coset(const Protocol *p, Public *pub) {
  const unsigned n = p->n, len = p->length;
  for (unsigned j = 0; j < SELECTORS; ++j) {
    F *q = pub->q[j];
    if (!transform_base(q,n,1)) return 0;
    F g = 1;
    for (unsigned i = 0; i < n; ++i) {
      q[i] = fp_mul(q[i],g);
      g = fp_mul(g,GEN);
    }
    if (!transform_base(q,len,0)) return 0;
  }
  return 1;
}

int quotient(const Protocol *p, Columns *v, Public *pub, FILE *rng) {
  const unsigned n = p->n, len = p->length;
  if (!public_coset(p,pub)) return 0;
  v->q = malloc(len*sizeof(Ext));
  v->r = calloc(len,sizeof(Ext));
  if (!v->q || !v->r) return 0;
  F step = fp_pow(GEN,(PRIME-1)/len), x = GEN;
  Divisor table[RATE];
  for (unsigned i = 0; i < len; ++i) {
    Divisor *d = &table[i % RATE];
    if (i < RATE && !divisor(n,x,d)) return 0;
    F l0 = fp_mul(d->norm,fp_pow(fp_sub(x,1),PRIME-2));
    F q[SELECTORS];
    for (unsigned j = 0; j < SELECTORS; ++j) q[j] = pub->q[j][i];
    Point r;
    for (unsigned j = 0; j < 3; ++j) r.v[j] = v->v[j][i];
    r.z = v->z[i];
    r.next = v->z[(i+RATE)%len];
    v->q[i] = scale(numerator(p,&r,q,x,l0),d->reciprocal);
    x = fp_mul(x,step);
  }
  for (unsigned i = 0; i < DEGREE*n; ++i)
    if (!random_ext(rng,&v->r[i])) return 0;
  return coset(v->r,DEGREE*n,len);
}

void release_columns(Columns *v) {
  for (unsigned i = 0; i < 3; ++i) free(v->v[i]);
  free(v->z);
  free(v->q);
  free(v->r);
}
