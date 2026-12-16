#include "kernel/kernel.h"

/* Equality is by reduction and conversion in the current open context.
   A neutral variable compares by identity, never by its printed name. */
static int eta(K *k, V fn, V rhs) {
  V x = fresh(k,"eta");
  V expanded = fn->op == PLAM ? at(k,rhs,x,X(fn,1)) : apply(k,rhs,x);
  return equal(k,inst(k,fn,x),expanded);
}

static V support(K *k, V walls) {
  V result = A(FALSITY);
  for (V w = walls; w->op == SIDE; w = X(w,2))
    result = N2(OR,X(w,0),result);
  return result;
}

static int same_face(K *k, V a, V b) {
  return under(k,a,b,A(TRUTH)) && under(k,b,a,A(TRUTH));
}

static int same_system(K *k, V a, V b) {
  if (!same_face(k,support(k,a),support(k,b))) return 0;
  for (V u = a; u->op == SIDE; u = X(u,2)) {
    for (V v = b; v->op == SIDE; v = X(v,2)) {
      V phi = N2(AND,X(u,0),X(v,0));
      if (!under(k,phi,X(u,1),X(v,1))) return 0;
    }
  }
  return 1;
}

static int equal_head(K *k, V a, V b) {
  if (k->diag.set) return 0;
  if (a == b) return 1;
  if (a->op == MEET || a->op == JOIN || b->op == MEET || b->op == JOIN ||
      a->op == DP || b->op == DP)
    return dim_equal(k,a,b);
  if (a->op != b->op) {
    if (a->op == LAM || a->op == PLAM) return eta(k,a,b);
    if (b->op == LAM || b->op == PLAM) return eta(k,b,a);
    if (a->op == GLUED || b->op == GLUED) {
      V p = a->op == GLUED ? a : b;
      V q = p == a ? b : a;
      V g = X(p,0);
      return under(k,X(g,1),X(p,1),q) && equal(k,X(p,2),N2(UNGLUE,g,q));
    }
    if (a->op == PAIR || b->op == PAIR) {
      V p = a->op == PAIR ? a : b;
      V q = p == a ? b : a;
      return equal(k,X(p,0),N1(FST,q)) && equal(k,X(p,1),N1(SND,q));
    }
    return 0;
  }
  if (a->op == VAR) return 0;
  if (a->op == NUM) return compare(a->num,b->num) == 0;
  if (a->op == HCOM) {
    for (int i = 0; i < 4; ++i) if (!equal(k,X(a,i),X(b,i))) return 0;
    return same_system(k,X(a,4),X(b,4));
  }
  if (a->op == GLUE) {
    V phi = X(a,1);
    return equal(k,X(a,0),X(b,0)) && same_face(k,phi,X(b,1)) &&
           under(k,phi,X(a,2),X(b,2)) && under(k,phi,X(a,3),X(b,3));
  }
  if (a->op == GLUED)
    return equal(k,X(a,0),X(b,0)) && equal(k,X(a,2),X(b,2)) &&
           under(k,X(X(a,0),1),X(a,1),X(b,1));
  if (binder(a)) {
    if (!equal(k,X(a,1),X(b,1))) return 0;
    V v = fresh(k,"alpha");
    return equal(k,inst(k,a,v),inst(k,b,v));
  }
  if (a->count != b->count) return 0;
  for (int i = 0; i < a->count; ++i)
    if (!equal(k,X(a,i),X(b,i))) return 0;
  return 1;
}

/* A shared function applied to convertible arguments has the same
   result. Check the spine from left to right. This also aligns the
   domains of later arguments in a dependent application. */
static int shared(K *k, V a, V b) {
  if (a == b) return 1;
  if (a->op != b->op || (a->op != APP && a->op != AT)) return 0;
  if (!enter(k)) return 0;
  int ok = shared(k,X(a,0),X(b,0)) && equal(k,X(a,1),X(b,1));
  k->depth--;
  return ok;
}

int equal(K *k, V a, V b) {
  if (!enter(k)) return 0;
  int ok = shared(k,a,b);
  if (!ok) {
    V left = wh(k,a);
    V right = wh(k,b);
    ok = equal_head(k,left,right);
  }
  k->depth--;
  return ok && !k->diag.set;
}

static V arithmetic(K *k, V t) {
  V a = wh(k,X(t,0));
  V b = t->op == SUC ? numeral(k,number(1)) : wh(k,X(t,1));
  if (a->op == NUM && b->op == NUM) {
    Wide v;
    int order = compare(a->num,b->num);
    switch (t->op) {
      case SUB: return numeral(k,minus_nat(a->num,b->num));
      case LE: return A(order <= 0 ? YES : NO);
      case LT: return A(order < 0 ? YES : NO);
      case EQN: return A(!order ? YES : NO);
      case MUL: if (times(&v,a->num,b->num)) return numeral(k,v); break;
      default: if (plus(&v,a->num,b->num)) return numeral(k,v); break;
    }
    return fail(k,"SAFETY_WIDTH","natural result exceeds 256 bits");
  }
  int az = a->op == NUM && !compare(a->num,number(0));
  int bz = b->op == NUM && !compare(b->num,number(0));
  if (t->op == ADD && (az || bz)) return az ? b : a;
  if (t->op == SUB && (az || bz)) return a;
  if (t->op == MUL && (az || bz)) return az ? a : b;
  if (t->op == LE && az) return A(YES);
  if (t->op == LT && bz) return A(NO);
  /* Compare by peeling the left successor for <= and the right
     successor for <. A numeral may be a substituted successor. */
  if (t->op == LE && (a->op == SUC || a->op == NUM)) {
    V pred = a->op == SUC ? X(a,0) : numeral(k,minus_nat(a->num,number(1)));
    return N2(LT,pred,b);
  }
  if (t->op == LT && (b->op == SUC || b->op == NUM)) {
    V pred = b->op == SUC ? X(b,0) : numeral(k,minus_nat(b->num,number(1)));
    return N2(LE,a,pred);
  }
  if ((t->op == SUB || t->op == EQN) &&
      (a->op == SUC || (a->op == NUM && !az)) &&
      (b->op == SUC || (b->op == NUM && !bz))) {
    V la = a->op == SUC ? X(a,0) : numeral(k,minus_nat(a->num,number(1)));
    V lb = b->op == SUC ? X(b,0) : numeral(k,minus_nat(b->num,number(1)));
    return N2(t->op,la,lb);
  }
  return t;
}

static V recurse_nat(K *k, V t) {
  V motive = X(t,0), acc = X(t,1), step = X(t,2), count = wh(k,X(t,3));
  if (count->op == SUC) {
    V before = N4(NAT_REC,motive,acc,step,X(count,0));
    return apply(k,apply(k,step,X(count,0)),before);
  }
  if (count->op != NUM) return t;
  if (compare(count->num,number(MAX_REC)) > 0)
    return fail(k,"SAFETY_STEPS","natural recursion exceeds the static iteration bound");
  for (unsigned i = 0; i < count->num.w[0] && !k->diag.set; ++i) {
    V f = apply(k,step,numeral(k,number(i)));
    acc = wh(k,apply(k,f,acc));
  }
  return acc;
}

static V truncate_elim(K *k, V t) {
  V a = X(t,0), b = X(t,1), prop = X(t,2), f = X(t,3);
  V z = wh(k,X(t,4));
  if (z->op == HCOM) return trunc_box(k,t,b,z);
  if (z->op == INC) return apply(k,f,X(z,1));
  if (z->op == AT) {
    V p = wh(k,X(z,0));
    if (p->op == SQUASH) {
      V x = N5(TR_REC,a,b,prop,f,X(p,1));
      V y = N5(TR_REC,a,b,prop,f,X(p,2));
      return at(k,apply(k,apply(k,prop,x),y),X(z,1),path(k,b,x,y));
    }
  }
  return t;
}

V reduce(K *k, V t) {
  V a;
  switch (t->op) {
    case GLOBAL: return X(t,0);
    case FOLD_APP: return X(t,4);
    case APP:
      a = wh(k,X(t,0));
      return a->op == LAM ? inst(k,a,X(t,1)) : t;
    case FST: case SND:
      a = wh(k,X(t,0));
      return a->op == PAIR ? X(a,t->op == SND) : t;
    case UNIT_ELIM:
      return wh(k,X(t,2)) == A(ONE) ? X(t,1) : t;
    case BOOL_ELIM:
      a = wh(k,X(t,3));
      if (a == A(YES)) return X(t,2);
      if (a == A(NO)) return X(t,1);
      return t;
    case NAT_REC: return recurse_nat(k,t);
    case SUC: case ADD: case MUL: case SUB: case LE: case LT: case EQN:
      return arithmetic(k,t);
    case TR_REC: return truncate_elim(k,t);
    case EV_IND: return evidence_step(k,t);
    case SLH_VOTE: case SLH_RECOVER: return protocol_step(k,t);
    case PARTIAL:
      for (V w = X(t,0); w->op == SIDE; w = X(w,2))
        if (wh(k,X(w,0)) == A(TRUTH)) return X(w,1);
      return t;
    case POS: case NEG: case MEET: case JOIN: case IS0: case IS1:
    case AND: case OR: return dim_step(k,t);
    case AT: case COE: case HCOM: case GLUE: case GLUED: case UNGLUE:
      return cube_step(k,t);
    default: return t;
  }
}
