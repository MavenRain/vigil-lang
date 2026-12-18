/* Message points form the subgroup of order ELL12. Code points are
   GEN times the subgroup of order N12. GEN generates the whole field
   group, so the two sets are disjoint. */
#include "ligero/internal.h"

static F eval(const F *a, unsigned n, F x) {
  F y = 0;
  while (n) y = fp_add(fp_mul(y,x),a[--n]);
  return y;
}

static void shift(F *v, unsigned n, F x) {
  F power = 1;
  for (unsigned i = 0; i < n; ++i) {
    v[i] = fp_mul(power,v[i]);
    power = fp_mul(power,x);
  }
}

static int extend(F *v, unsigned count) {
  shift(v,count,GEN);
  memset(v+count,0,(N12-count)*sizeof *v);
  return transform_base(v,N12,0);
}

static int recover(F *v, unsigned count, F *out) {
  if (!transform_base(v,N12,1)) return 0;
  for (unsigned i = count; i < N12; ++i) if (v[i]) return 0;
  shift(v,count,fp_pow(GEN,PRIME-2));
  memcpy(out,v,count*sizeof *v);
  return 1;
}

/* Reject the incomplete interval at the top of the 32-bit range. */
static int randomize(FILE *rng, F *dst, unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    unsigned char b[4];
    unsigned tries = 0;
    uint32_t x;
    do {
      if (++tries > 32 || fread(b,1,4,rng) != 4) return 0;
      x = unpack32(b);
    } while (x >= 2u*PRIME);
    dst[i] = x % PRIME;
  }
  return 1;
}

/* Starting with ELL12 coefficients, add (X^ell - 1) times a fresh
   polynomial. The shifted and unshifted terms can overlap. */
static int hide(FILE *rng, F *v, unsigned count) {
  F r[P12-ELL12];
  unsigned n = count-ELL12;
  if (!randomize(rng,r,n)) return 0;
  memset(v+ELL12,0,n*sizeof *v);
  for (unsigned i = n; i > 0; --i) {
    v[i-1+ELL12] = fp_add(v[i-1+ELL12],r[i-1]);
    v[i-1] = fp_sub(v[i-1],r[i-1]);
  }
  return extend(v,count);
}

int encode12(const Trace *t, Grid12 *grid, FILE *rng) {
  F (*a)[N12] = grid->values;
  if (!randomize(rng,a[0],K12) || !extend(a[0],K12) ||
      !randomize(rng,a[1]+1,Q12-1)) return 0;
  /* The sum on the subgroup is ell times the sum of coefficients
     whose indices are multiples of ell. */
  a[1][0] = 0;
  for (unsigned i = ELL12; i < Q12; i += ELL12)
    a[1][0] = fp_sub(a[1][0],a[1][i]);
  memset(a[2],0,ELL12*sizeof(F));
  if (!extend(a[1],Q12) || !hide(rng,a[2],P12)) return 0;
  for (unsigned g = 0; g < t->n/ELL12; ++g) {
    F (*lanes)[N12] = a+3+4*g;
    for (unsigned i = 0; i < ELL12; ++i) {
      const F *v = t->row[g*ELL12+i].v;
      for (unsigned j = 0; j < 3; ++j) lanes[j][i] = v[j];
      lanes[3][i] = fp_mul(v[0],v[1]);
    }
    for (unsigned j = 0; j < 4; ++j)
      if (!transform_base(lanes[j],ELL12,1) || !hide(rng,lanes[j],K12)) return 0;
  }
  return !ferror(rng);
}

/* Compute the three sums on the entire coset. Interpolate once per
   response, rejecting any nonzero coefficient above its bound. */
int responses12(const Layout12 *d, const Grid12 *grid,
                const Weights12 *w, F *out) {
  F v[N12], q[N12], p[N12], weight[N12];
  memcpy(v,grid->values[0],sizeof v);
  memcpy(q,grid->values[1],sizeof q);
  memcpy(p,grid->values[2],sizeof p);
  for (unsigned g = 0; g < d->groups; ++g) {
    const F (*lane)[N12] = grid->values+3+4*g;
    for (unsigned j = 0; j < 4; ++j) {
      unsigned row = 4*g+j;
      memcpy(weight,w->linear[row],ELL12*sizeof(F));
      if (!extend(weight,ELL12)) return 0;
      for (unsigned i = 0; i < N12; ++i) {
        v[i] = fp_add(v[i],fp_mul(w->code[row],lane[j][i]));
        q[i] = fp_add(q[i],fp_mul(weight[i],lane[j][i]));
      }
    }
    for (unsigned i = 0; i < N12; ++i) {
      F diff = fp_sub(fp_mul(lane[0][i],lane[1][i]),lane[3][i]);
      p[i] = fp_add(p[i],fp_mul(w->product[g],diff));
    }
  }
  return recover(v,K12,out) && recover(q,Q12,out+K12) &&
         recover(p,P12,out+K12+Q12);
}

int messages12(F constant, const F *response) {
  const F *q = response+K12, *p = q+Q12;
  F sum = constant, root = fp_pow(GEN,(PRIME-1)/ELL12), x = 1;
  for (unsigned i = 0; i < ELL12; ++i) {
    sum = fp_add(sum,eval(q,Q12,x));
    if (eval(p,P12,x)) return 0;
    x = fp_mul(x,root);
  }
  return sum == 0;
}

int opening12(const Layout12 *d, const Weights12 *w, unsigned index,
              const F *column, const F *response) {
  if (index >= N12) return 0;
  F x = fp_mul(GEN,fp_pow(GEN,index*((PRIME-1)/N12)));
  F v = column[0], q = column[1], p = column[2];
  for (unsigned g = 0; g < d->groups; ++g) {
    const F *lane = column+3+4*g;
    for (unsigned j = 0; j < 4; ++j) {
      unsigned row = 4*g+j;
      v = fp_add(v,fp_mul(w->code[row],lane[j]));
      q = fp_add(q,fp_mul(eval(w->linear[row],ELL12,x),lane[j]));
    }
    F diff = fp_sub(fp_mul(lane[0],lane[1]),lane[3]);
    p = fp_add(p,fp_mul(w->product[g],diff));
  }
  return v == eval(response,K12,x) && q == eval(response+K12,Q12,x) &&
         p == eval(response+K12+Q12,P12,x);
}
