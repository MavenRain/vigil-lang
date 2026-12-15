/* A universe box is Glue over its cap. The partial equivalence on
   each side is obtained from transport in both directions. */
#include "kernel/kernel.h"

/* For x in F(r), visit u and return to r. This varies in u.
   Connect the round trip at s to the one at r, which is x itself.
   Both arms start with the round trip at 0. */
static V back_at(K *k, V line, V r, V u, V x) {
  return N4(COE,line,u,r,N4(COE,line,r,u,x));
}

static V cancellation(K *k, V line, V r, V s) {
  V a = apply(k,line,r);
  V x = fresh(k,"x"), i = fresh(k,"i"), j = fresh(k,"j");
  V l = back_at(k,line,r,N2(MEET,s,j),x);
  V h = back_at(k,line,r,N2(MEET,r,j),x);
  V cap = back_at(k,line,r,A(ZERO_I),x);
  V right = N3(SIDE,N1(IS1,i),N3(LAM,j,A(I),h),A(END));
  V walls = N3(SIDE,N1(IS0,i),N3(LAM,j,A(I),l),right);
  V p = path(k,a,back_at(k,line,r,s,x),x);
  V fill = N5(HCOM,a,A(ZERO_I),A(ONE_I),cap,walls);
  return N3(LAM,x,a,N3(PLAM,i,p,fill));
}

static V equivalence(K *k, V line, V r, V s) {
  V a = apply(k,line,r), b = apply(k,line,s);
  V x = fresh(k,"x"), y = fresh(k,"y");
  V f = N3(LAM,x,a,N4(COE,line,r,s,x));
  V g = N3(LAM,y,b,N4(COE,line,s,r,y));
  V l = cancellation(k,line,r,s);
  V h = cancellation(k,line,s,r);
  return from_inverse(k,a,b,f,g,l,h);
}

V universe_box(K *k, V r, V s, V cap, V walls) {
  V domain = A(FALSITY), types = A(END), maps = A(END);
  for (V w = walls; w->op == SIDE; w = X(w,2)) {
    V phi = X(w,0), line = X(w,1);
    domain = N2(OR,domain,phi);
    types = N3(SIDE,phi,apply(k,line,s),types);
    maps = N3(SIDE,phi,equivalence(k,line,s,r),maps);
  }
  return N4(GLUE,cap,domain,N1(PARTIAL,types),N1(PARTIAL,maps));
}

/* The generic part of a face along i. For an endpoint equation
   monotonicity selects the extreme that must satisfy it. A union
   covers a generic name only if a branch covers that name. */
V throughout(K *k, V i, V phi) {
  if (!enter(k)) return A(BAD);
  V t = wh(k,phi);
  V result = t;
  if (t->op == AND || t->op == OR) {
    V a = throughout(k,i,X(t,0));
    V b = throughout(k,i,X(t,1));
    result = N2(t->op,a,b);
  } else if (t->op == IS0 || t->op == IS1) {
    result = subst(k,t,i,A(t->op == IS0 ? ONE_I : ZERO_I));
  }
  return leave(k,wh(k,result));
}
