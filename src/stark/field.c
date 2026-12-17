#include "stark/internal.h"

F fp_pow(F x, unsigned e) {
  F r = 1;
  while (e) {
    if (e & 1u) r = fp_mul(r,x);
    e >>= 1;
    x = fp_mul(x,x);
  }
  return r;
}

/* Multiply in Fp[u], then use one more quadratic extension. */
typedef struct { F a, b; } Quad;
static Quad product(F a, F b, F c, F d) {
  Quad z = {fp_add(fp_mul(a,c),fp_mul(GEN,fp_mul(b,d))),
            fp_add(fp_mul(a,d),fp_mul(b,c))};
  return z;
}
Ext xmul(Ext x, Ext y) {
  Quad l = product(x.a,x.b,y.a,y.b);
  Quad h = product(x.c,x.d,y.c,y.d);
  Quad m = product(fp_add(x.a,x.c),fp_add(x.b,x.d),
                   fp_add(y.a,y.c),fp_add(y.b,y.d));
  Ext z = {fp_add(l.a,fp_mul(GEN,h.b)),fp_add(l.b,h.a),
           fp_sub(m.a,fp_add(l.a,h.a)),fp_sub(m.b,fp_add(l.b,h.b))};
  return z;
}

int xinv(Ext x, Ext *out) {
  Quad l = product(x.a,x.b,x.a,x.b);
  Quad h = product(x.c,x.d,x.c,x.d);
  F a = fp_sub(l.a,fp_mul(GEN,h.b)), b = fp_sub(l.b,h.a);
  F norm = fp_sub(fp_mul(a,a),fp_mul(GEN,fp_mul(b,b)));
  if (!norm) return 0;
  F k = fp_pow(norm,PRIME-2);
  Ext y = {fp_mul(k,a),fp_mul(k,fp_sub(0,b)),0,0};
  Ext conj = {x.a,x.b,fp_sub(0,x.c),fp_sub(0,x.d)};
  *out = xmul(conj,y);
  return 1;
}

/* In place radix two transform in natural evaluation order. */
static int fft(F *f, Ext *e, unsigned n, int inverse) {
  if (!n || (n & (n-1)) || n > RATE*MAX_ROWS || (!f && !e)) return 0;
  for (unsigned i = 1, j = 0; i < n; ++i) {
    unsigned bit = n/2;
    while (bit && (j & bit)) { j ^= bit; bit >>= 1; }
    j ^= bit;
    if (i < j) {
      if (f) { F x = f[j]; f[j] = f[i]; f[i] = x; }
      else { Ext x = e[j]; e[j] = e[i]; e[i] = x; }
    }
  }
  for (unsigned len = 2; len <= n; len *= 2) {
    F root = fp_pow(GEN,(PRIME-1)/len);
    if (inverse) root = fp_pow(root,PRIME-2);
    for (unsigned j = 0; j < n; j += len) {
      F power = 1;
      for (unsigned i = j; i < j+len/2; ++i) {
        unsigned k = i+len/2;
        if (f) {
          F v = fp_mul(f[k],power);
          f[k] = fp_sub(f[i],v);
          f[i] = fp_add(f[i],v);
        } else {
          Ext v = scale(e[k],power);
          e[k] = xsub(e[i],v);
          e[i] = xadd(e[i],v);
        }
        power = fp_mul(power,root);
      }
    }
  }
  if (inverse) {
    F d = fp_pow(n,PRIME-2);
    for (unsigned i = 0; i < n; ++i) {
      if (f) f[i] = fp_mul(f[i],d);
      else e[i] = scale(e[i],d);
    }
  }
  return 1;
}

int transform(Ext *a, unsigned n, int inverse) { return fft(NULL,a,n,inverse); }
int transform_base(F *a, unsigned n, int inverse) { return fft(a,NULL,n,inverse); }
