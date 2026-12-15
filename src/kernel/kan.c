/* Directional Kan operations. The only reversal of an equality path
   constructs a square. Dimensions themselves have no inverse. */
#include "kernel/kernel.h"

V path(K *k, V a, V l, V r) {
  return N3(PATH,constant(k,LAM,A(I),a),l,r);
}

V at(K *k, V p, V i, V type) {
  return N3(AT,p,i,type);
}

static V tube(K *k, V phi, V j, V body, V more) {
  return N3(SIDE,phi,N3(LAM,j,A(I),body),more);
}

V inverse(K *k, V p, V type) {
  V i = fresh(k,"i"), j = fresh(k,"j");
  V a = apply(k,X(type,0),A(ZERO_I));
  V x = X(type,1), y = X(type,2);
  V right = tube(k,N1(IS1,i),j,x,A(END));
  V walls = tube(k,N1(IS0,i),j,at(k,p,j,type),right);
  V box = N5(HCOM,a,A(ZERO_I),A(ONE_I),x,walls);
  return N3(PLAM,i,path(k,a,y,x),box);
}

static V coerce(K *k, V i, V type, V from, V to, V value) {
  return N4(COE,N3(LAM,i,A(I),type),from,to,value);
}

/* Move the argument back to each intermediate domain. Only then can
   the codomain be transported forwards. */
static V coe_pi(K *k, V i, V pi, V r, V s, V f) {
  V dom = X(pi,1);
  V input = subst(k,dom,i,s);
  V y = fresh(k,"y");
  V arg = coerce(k,i,dom,s,i,y);
  V result = inst(k,pi,arg);
  V start = apply(k,f,subst(k,arg,i,r));
  return N3(LAM,y,input,coerce(k,i,result,r,s,start));
}

static V coe_sigma(K *k, V i, V sig, V r, V s, V pair) {
  V a = coerce(k,i,X(sig,1),r,i,N1(FST,pair));
  V b = coerce(k,i,inst(k,sig,a),r,s,N1(SND,pair));
  return N2(PAIR,subst(k,a,i,s),b);
}

/* Transport a point of the path. The endpoints of the target path
   supply two extra tubes, transported from each intermediate fiber. */
static V coe_path(K *k, V i, V p, V r, V s, V value) {
  V j = fresh(k,"j"), t = fresh(k,"t");
  V family = apply(k,X(p,0),j);
  V cap = coerce(k,i,family,r,s,at(k,value,j,subst(k,p,i,r)));
  V walls = A(END);
  for (int d = 1; d >= 0; --d) {
    V endpoint = subst(k,X(p,d+1),i,t);
    V side_type = apply(k,X(p,0),A(d ? ONE_I : ZERO_I));
    V body = coerce(k,i,side_type,t,s,endpoint);
    walls = tube(k,N1(d ? IS1 : IS0,j),t,body,walls);
  }
  V result = N5(HCOM,subst(k,family,i,s),r,s,cap,walls);
  return N3(PLAM,j,subst(k,p,i,s),result);
}

static int apart(K *k, V r, V s) {
  V start = wh(k,r), finish = wh(k,s);
  return (start == A(ZERO_I) && finish == A(ONE_I)) ||
         (start == A(ONE_I) && finish == A(ZERO_I));
}

/* On the persistent face, move x in the local family. Align the
   transported base with the image of this filler. On the larger
   target face extend the resulting fiber element by contraction.
   Its second projection corrects the base for Glue introduction. */
static V coe_glue(K *k, V t, V i, V g, V r, V s, V x) {
  V before = subst(k,g,i,r), after = subst(k,g,i,s);
  V to_face = wh(k,X(after,1));
  V u = N2(UNGLUE,before,x);
  V base = coerce(k,i,X(g,0),r,s,u);
  if (to_face == A(FALSITY)) return base;
  V a = X(after,2), b = X(after,0), e = X(after,3);
  V f = N1(FST,e);
  /* Do not insert a correction across a possible future diagonal. */
  if (!apart(k,r,s)) {
    if (to_face == A(TRUTH) && wh(k,X(before,1)) == A(FALSITY))
      return N1(FST,center_at(k,e,base));
    return t;
  }
  V stable = throughout(k,i,X(g,1));
  V j = fresh(k,"j"), local = A(BAD);
  if (stable != A(FALSITY)) {
    V v = coerce(k,i,X(g,2),r,j,x);
    V image = apply(k,N1(FST,subst(k,X(g,3),i,j)),v);
    V filler = coerce(k,i,X(g,0),j,s,image);
    base = N5(HCOM,b,r,s,base,tube(k,stable,j,filler,A(END)));
    local = subst(k,v,j,s);
  }
  V center = center_at(k,e,base);
  V ext = center;
  if (stable != A(FALSITY)) {
    V fiber = fiber_type(k,a,b,f,base);
    V w = N3(PLAM,fresh(k,"z"),path(k,b,apply(k,f,local),base),base);
    V p = contract(k,e,base,local,w);
    V line = path(k,fiber,center,N2(PAIR,local,w));
    V wall = tube(k,stable,j,at(k,p,j,line),A(END));
    ext = N5(HCOM,fiber,A(ZERO_I),A(ONE_I),center,wall);
  }
  V result = N1(FST,ext);
  if (to_face == A(TRUTH)) return result;
  V align = path(k,b,apply(k,f,result),base);
  V wall = tube(k,to_face,j,at(k,N1(SND,ext),j,align),A(END));
  V corrected = N5(HCOM,b,A(ONE_I),A(ZERO_I),base,wall);
  return N3(GLUED,after,result,corrected);
}

/* A neutral element stays neutral. On constructors, move the data
   and both ends of a squash. This commutes with a later r = s. */
static V coe_trunc(K *k, V t, V i, V a, V r, V s) {
  V z = wh(k,X(t,3));
  V end = subst(k,a,i,s);
  V ty = N1(TRUNC,end);
  if (z->op == INC)
    return N2(INC,end,coerce(k,i,a,r,s,X(z,1)));
  if (z->op == AT) {
    V p = wh(k,X(z,0));
    if (p->op == SQUASH) {
      V x = N4(COE,X(t,0),r,s,X(p,1));
      V y = N4(COE,X(t,0),r,s,X(p,2));
      return at(k,N3(SQUASH,end,x,y),X(z,1),path(k,ty,x,y));
    }
  }
  if (z->op == HCOM) return trunc_box(k,t,ty,z);
  return t;
}

/* Regularity holds in a small fiber. A universe box, even with a
   constant wall, computes by Glue. Keep that rule through large
   functions, pairs and paths, and when a large case is still open.
   No formed Pi, Sigma, Path or binder can take or return Type 1, so
   a neutral projection, application or variable type lives in Type 0.
   Eliminators and boxes stay non-small whenever their target is Type 1. */
static int small(K *k, V type) {
  if (!enter(k)) return 0;
  V a = wh(k,type);
  int ok = 0;
  switch (a->op) {
    case NAT: case BOOL: case UNIT: case EMPTY: case I: case D: case EV_TYPE:
    case GLUE: case TRUNC: case PARTIAL: case UNGLUE: case TR_REC:
    case VAR: case FST: case SND: case APP:
      ok = 1;
      break;
    case HCOM: case ABSURD: {
      V h = wh(k,X(a,0));
      ok = h != A(U1) && h != A(TOP);
      break;
    }
    case COE: {
      V dst = wh(k,apply(k,X(a,0),X(a,2)));
      ok = dst != A(U1) && dst != A(TOP);
      break;
    }
    case AT: {
      V fiber = wh(k,apply(k,X(X(a,2),0),X(a,1)));
      ok = fiber != A(U1) && fiber != A(TOP);
      break;
    }
    case PI: case SIG:
      ok = small(k,X(a,1)) && small(k,X(a,2));
      break;
    case PATH:
      ok = small(k,apply(k,X(a,0),fresh(k,"i")));
      break;
    case BOOL_ELIM: case NAT_REC: case UNIT_ELIM: {
      V m = wh(k,apply(k,X(a,0),fresh(k,"x")));
      ok = m != A(U1) && m != A(TOP);
      break;
    }
    default: break;
  }
  k->depth--;
  return ok && !k->diag.set;
}

static V transport(K *k, V t) {
  V line = X(t,0), r = X(t,1), s = X(t,2), x = X(t,3);
  if (dim_equal(k,r,s)) return x;
  V i = fresh(k,"i");
  V body = wh(k,apply(k,line,i));
  if (body == A(U0)) return x;
  if ((!occurs(k,body,i) || equal(k,body,subst(k,body,i,r))) && small(k,body))
    return x;
  switch (body->op) {
    case PI: return coe_pi(k,i,body,r,s,x);
    case SIG: return coe_sigma(k,i,body,r,s,x);
    case PATH: return coe_path(k,i,body,r,s,x);
    case GLUE: return coe_glue(k,t,i,body,r,s,x);
    case TRUNC: return coe_trunc(k,t,i,X(body,0),r,s);
    default: return t;
  }
}

/* Map a system under an elimination. For the second projection use
   the first filler as index and transport every wall to the end. */
static V project(K *k, int op, V u, V arg, V type) {
  switch (op) {
    case APP: return apply(k,u,arg);
    case AT: return at(k,u,arg,type);
    case UNGLUE: return N2(UNGLUE,type,u);
    case COE: return N4(COE,X(arg,0),X(arg,1),X(arg,2),u);
    case TR_REC: return N5(TR_REC,X(arg,0),X(arg,1),X(arg,2),X(arg,3),u);
    default: return N1(op,u);
  }
}

static V map_system(K *k, V walls, int op, V arg, V type) {
  if (walls->op != SIDE) return A(END);
  if (!enter(k)) return A(BAD);
  V j = fresh(k,"j");
  V body = project(k,op,apply(k,X(walls,1),j),arg,type);
  V more = map_system(k,X(walls,2),op,arg,type);
  return leave(k,tube(k,X(walls,0),j,body,more));
}

/* The formal box constructor of Trunc is mapped on all its faces. */
V trunc_box(K *k, V action, V target, V box) {
  V cap = project(k,action->op,X(box,3),action,NULL);
  V walls = map_system(k,X(box,4),action->op,action,NULL);
  return N5(HCOM,target,X(box,1),X(box,2),cap,walls);
}

static V transport_system(K *k, V walls, V i, V family, V s) {
  if (walls->op != SIDE) return A(END);
  if (!enter(k)) return A(BAD);
  V j = fresh(k,"j");
  V u = N1(SND,apply(k,X(walls,1),j));
  V body = coerce(k,i,family,j,s,u);
  V more = transport_system(k,X(walls,2),i,family,s);
  return leave(k,tube(k,X(walls,0),j,body,more));
}

static V compose_sigma(K *k, V sig, V r, V s, V cap, V walls) {
  V i = fresh(k,"i");
  V firsts = map_system(k,walls,FST,NULL,NULL);
  V fill = N5(HCOM,X(sig,1),r,i,N1(FST,cap),firsts);
  V family = inst(k,sig,fill);
  V seconds = transport_system(k,walls,i,family,s);
  V start = coerce(k,i,family,r,s,N1(SND,cap));
  V second = N5(HCOM,subst(k,family,i,s),r,s,start,seconds);
  return N2(PAIR,subst(k,fill,i,s),second);
}

static V compose_glue(K *k, V g, V r, V s, V cap, V walls) {
  V j = fresh(k,"j");
  V fill = N5(HCOM,X(g,2),r,j,cap,walls);
  V image = apply(k,N1(FST,X(g,3)),fill);
  V outside = map_system(k,walls,UNGLUE,NULL,g);
  V system = tube(k,X(g,1),j,image,outside);
  V base = N5(HCOM,X(g,0),r,s,N2(UNGLUE,g,cap),system);
  return N3(GLUED,g,subst(k,fill,j,s),base);
}

static V compose(K *k, V t) {
  V r = X(t,1), s = X(t,2), cap = X(t,3), walls = X(t,4);
  if (dim_equal(k,r,s)) return cap;
  V type = wh(k,X(t,0));
  int constant_walls = small(k,type), active = 0;
  V j = fresh(k,"j");
  for (V w = walls; w->op == SIDE; w = X(w,2)) {
    V phi = wh(k,X(w,0));
    if (phi == A(TRUTH)) return apply(k,X(w,1),s);
    if (phi == A(FALSITY)) continue;
    active = 1;
    if (constant_walls && !under(k,phi,apply(k,X(w,1),j),cap))
      constant_walls = 0;
  }
  /* The diagonal could become true later. Do not identify this box
     with a Glue type that has no diagonal face. Uniformly use Glue
     for apart endpoints, even if a type line is constant. */
  if (!active && type == A(U0)) return cap;
  if (type == A(U0)) return apart(k,r,s) ? universe_box(k,r,s,cap,walls) : t;
  if (constant_walls) return cap;
  if (type->op == SIG) return compose_sigma(k,type,r,s,cap,walls);
  if (type->op == GLUE) return compose_glue(k,type,r,s,cap,walls);
  if (type->op == PI || type->op == PATH) {
    int p = type->op == PATH;
    V x = fresh(k,"x");
    int op = p ? AT : APP;
    V boundary = map_system(k,walls,op,x,type);
    if (p) {
      boundary = tube(k,N1(IS0,x),j,X(type,1),boundary);
      boundary = tube(k,N1(IS1,x),j,X(type,2),boundary);
    }
    V start = project(k,op,cap,x,type);
    V target = p ? apply(k,X(type,0),x) : inst(k,type,x);
    V box = N5(HCOM,target,r,s,start,boundary);
    return N3(p ? PLAM : LAM,x,p ? type : X(type,1),box);
  }
  return t;
}

V cube_step(K *k, V t) {
  if (t->op == COE) return transport(k,t);
  if (t->op == HCOM) return compose(k,t);
  if (t->op == AT) {
    V i = wh(k,X(t,1));
    if (i == A(ZERO_I) || i == A(ONE_I)) return X(X(t,2),i == A(ZERO_I) ? 1 : 2);
    V p = wh(k,X(t,0));
    return p->op == PLAM ? inst(k,p,i) : t;
  }
  V g = t->op == GLUE ? t : X(t,0);
  V phi = wh(k,X(g,1));
  if (t->op == GLUE) {
    if (phi == A(TRUTH)) return X(g,2);
    if (phi == A(FALSITY)) return X(g,0);
  } else if (t->op == GLUED) {
    if (phi == A(TRUTH)) return X(t,1);
    if (phi == A(FALSITY)) return X(t,2);
  } else if (t->op == UNGLUE) {
    if (phi == A(TRUTH)) return apply(k,N1(FST,X(g,3)),X(t,1));
    if (phi == A(FALSITY)) return X(t,1);
    V val = wh(k,X(t,1));
    if (val->op == GLUED && equal(k,g,X(val,0))) return X(val,2);
  }
  return t;
}
