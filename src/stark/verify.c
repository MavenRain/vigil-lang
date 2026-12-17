#include "stark/protocol.h"

static int read_commitments(Protocol *p, Cursor *r) {
  const unsigned char *head = take(r,HEADER);
  if (!head || memcmp(head,p->header,HEADER)) return 0;
  for (unsigned tag = 1; tag <= p->rounds+2; ++tag) {
    const unsigned char *root = take(r,32);
    if (!root) return 0;
    memcpy(p->roots[tag].b,root,32);
    if (!challenge(p,tag)) return 0;
  }
  const unsigned char *end = take(r,16);
  return end && unpack_ext(end,&p->last) && sample(p);
}

static int check_points(Cursor *c, const Protocol *p, unsigned i, F x,
                        const Public *pub, Basis *a, Ext pair[2]) {
  PairOpening values, product, shifted, both;
  unsigned shift = i+RATE, half = p->length/2;
  if (!authenticate(c,p,T_VALUES,i,&values) ||
      !authenticate(c,p,T_PRODUCT,i,&product) ||
      !authenticate(c,p,T_PRODUCT,shift%half,&shifted) ||
      !authenticate(c,p,T_BOTH,i,&both)) return 0;
  F q[2][SELECTORS];
  Divisor d;
  if (!evaluate_public(pub,a,p->n,x,q) || !divisor(p->n,x,&d)) return 0;
  for (unsigned side = 0; side < 2; ++side) {
    Point r;
    for (unsigned k = 0; k < 3; ++k) r.v[k] = values.abc[side][k];
    r.z = product.left[side];
    r.next = shifted.left[side^(shift >= half)];
    r.q = both.left[side];
    r.r = both.right[side];
    F arg = side ? fp_sub(0,x) : x;
    F l0 = fp_mul(d.norm,fp_pow(fp_sub(arg,1),PRIME-2));
    if (!xeq(numerator(p,&r,q[side],arg,l0),scale(r.q,d.vanishing))) return 0;
    pair[side] = batch(p,&r,fp_pow(arg,DEGREE*p->n-(p->n+MASK)));
  }
  return 1;
}

/* Map the selected position into each squared domain. A point
   in the second half must agree with the negative opening. */
static int check_query(Cursor *c, const Protocol *p, unsigned index, F step,
                       const Public *pub, Basis *a) {
  F x = fp_mul(GEN,fp_pow(step,index));
  Ext pair[2];
  if (!check_points(c,p,index,x,pub,a,pair)) return 0;
  Ext expect = fold_pair(pair[0],pair[1],fp_pow(x,PRIME-2),p->eta[0]);
  for (unsigned j = 1; j < p->rounds; ++j) {
    PairOpening layer;
    unsigned half = (p->length/2) >> j;
    unsigned side = index >= half;
    index %= half;
    if (!authenticate(c,p,T_BOTH+j,index,&layer) ||
        !xeq(expect,layer.left[side])) return 0;
    x = fp_mul(x,x);
    if (side) x = fp_sub(0,x);
    expect = fold_pair(layer.left[0],layer.left[1],fp_pow(x,PRIME-2),p->eta[j]);
  }
  return xeq(expect,p->last);
}

int stark_verify(const Trace *t, const Suite *s, Hash claim,
                 const unsigned char *proof, size_t size) {
  Protocol p;
  if (!proof || size > MAX_PROOF || !initialize(&p,t,s,claim) ||
      size != p.size) return 0;
  Cursor r = {0,p.size,NULL,proof};
  if (!read_commitments(&p,&r)) return 0;
  Public pub = {0};
  Basis a = {0};
  int ok = selectors(&pub,t,p.n) && basis(&a,p.n);
  F step = fp_pow(GEN,(PRIME-1)/p.length);
  for (unsigned i = 0; ok && i < QUERIES; ++i)
    ok = check_query(&r,&p,p.query[i],step,&pub,&a);
  release_basis(&a);
  release_public(&pub);
  return ok && r.pos == r.size;
}
