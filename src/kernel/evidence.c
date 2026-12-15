/* N190-201. One closed higher inductive type. Its facts are exactly
   (Bool x Bool) -> Bool. No name in the guest environment defines a rule. */
#include "kernel/elab.h"

static V nullary(K *k, int op) {
  return make(k,op,0,NULL,NULL,NULL,NULL,NULL,NULL);
}

static V fact_type(K *k) {
  V weather = constant(k,SIG,A(BOOL),A(BOOL));
  return constant(k,PI,weather,A(BOOL));
}

/* A path node carries its fact arguments followed by the smaller point. */
static V boundary(K *k, V p) {
  V a = X(p,0);
  V b = p->op == EV_SWAP ? X(p,1) : a;
  V s = X(p,p->op == EV_SWAP ? 2 : 1);
  V as = N2(EV_ADD,a,s);
  V left = N2(EV_ADD,a,N2(EV_ADD,b,s));
  V right = p->op == EV_SWAP ? N2(EV_ADD,b,as) : as;
  return path(k,nullary(k,EV_TYPE),left,right);
}

static V step_at(K *k, V step, V a, V s, V ih) {
  return apply(k,apply(k,apply(k,step,a),s),ih);
}

/* Lift the whole path, with the same induction hypothesis in both
   endpoints. The motive may vary in the interior of the path. */
static V lifted(K *k, V motive_fn, V step, V p, V ih) {
  V a = X(p,0);
  V b = p->op == EV_SWAP ? X(p,1) : a;
  V s = X(p,p->op == EV_SWAP ? 2 : 1);
  V i = fresh(k,"i");
  V point = at(k,p,i,boundary(k,p));
  V line = N3(LAM,i,A(I),apply(k,motive_fn,point));
  V left = step_at(k,step,a,N2(EV_ADD,b,s),step_at(k,step,b,s,ih));
  V right = step_at(k,step,a,s,ih);
  if (p->op == EV_SWAP) right = step_at(k,step,b,N2(EV_ADD,a,s),right);
  return N3(PATH,line,left,right);
}

static V branch_type(K *k, V m, V step, int op) {
  V a = fresh(k,"a"), s = fresh(k,"s"), ih = fresh(k,"ih");
  V result, b = NULL;
  if (op == EV_ADD) {
    result = apply(k,m,N2(EV_ADD,a,s));
  } else if (op == EV_SWAP) {
    b = fresh(k,"b");
    result = lifted(k,m,step,N3(EV_SWAP,a,b,s),ih);
  } else {
    result = lifted(k,m,step,N2(EV_RETRY,a,s),ih);
  }
  V tail = N3(PI,s,nullary(k,EV_TYPE),N3(PI,ih,apply(k,m,s),result));
  V fact = fact_type(k);
  if (b) tail = N3(PI,b,fact,tail);
  return N3(PI,a,fact,tail);
}

Typed evidence_form(K *k, int op, const Term **args) {
  V e = nullary(k,EV_TYPE);
  if (op == EV_TYPE) return typed(e,A(U0));
  if (op == EV_NONE) return typed(nullary(k,EV_NONE),e);
  if (op == EV_IND) {
    V m = check_at(k,args[0],constant(k,PI,e,A(U0)));
    V base = check_at(k,args[1],apply(k,m,nullary(k,EV_NONE)));
    V step = check_at(k,args[2],branch_type(k,m,NULL,EV_ADD));
    V exchange = check_at(k,args[3],branch_type(k,m,step,EV_SWAP));
    V retry = check_at(k,args[4],branch_type(k,m,step,EV_RETRY));
    V s = check_at(k,args[5],e);
    return typed(N6(EV_IND,m,base,step,exchange,retry,s),apply(k,m,s));
  }
  if (op != EV_ADD && op != EV_SWAP && op != EV_RETRY)
    return reject(k,"CORE_NODE","unknown Evidence operation");
  V fact = fact_type(k);
  V a = check_at(k,args[0],fact);
  V b = op == EV_SWAP ? check_at(k,args[1],fact) : a;
  V s = check_at(k,args[op == EV_SWAP ? 2 : 1],e);
  if (op == EV_ADD) return typed(N2(EV_ADD,a,s),e);
  V p = op == EV_SWAP ? N3(EV_SWAP,a,b,s) : N2(EV_RETRY,a,s);
  return typed(p,boundary(k,p));
}

static V induction(K *k, V t, V s) {
  return N6(EV_IND,X(t,0),X(t,1),X(t,2),X(t,3),X(t,4),s);
}

/* For a formal composition, transport each recursive answer along
   the filler to the destination fiber before composing the answers. */
static V map_walls(K *k, V t, V line, V end, V walls) {
  if (walls->op != SIDE) return A(END);
  if (!enter(k)) return A(BAD);
  V j = fresh(k,"j");
  V answer = induction(k,t,apply(k,X(walls,1),j));
  V moved = N4(COE,line,j,end,answer);
  V rest = map_walls(k,t,line,end,X(walls,2));
  return leave(k,N3(SIDE,X(walls,0),N3(LAM,j,A(I),moved),rest));
}

static V map_box(K *k, V t, V box) {
  V i = fresh(k,"i");
  V r = X(box,1), s = X(box,2), cap = X(box,3), walls = X(box,4);
  V fill = N5(HCOM,X(box,0),r,i,cap,walls);
  V line = N3(LAM,i,A(I),apply(k,X(t,0),fill));
  V start = N4(COE,line,r,s,induction(k,t,cap));
  V sides = map_walls(k,t,line,s,walls);
  return N5(HCOM,apply(k,X(t,0),box),r,s,start,sides);
}

V evidence_step(K *k, V t) {
  V z = wh(k,X(t,5));
  if (z->op == EV_NONE) return X(t,1);
  if (z->op == EV_ADD)
    return step_at(k,X(t,2),X(z,0),X(z,1),induction(k,t,X(z,1)));
  if (z->op == HCOM) return map_box(k,t,z);
  if (z->op != AT) return t;
  V p = wh(k,X(z,0));
  if (p->op != EV_SWAP && p->op != EV_RETRY) return t;
  int exchange = p->op == EV_SWAP;
  V branch = apply(k,X(t,exchange ? 3 : 4),X(p,0));
  if (exchange) branch = apply(k,branch,X(p,1));
  V s = X(p,exchange ? 2 : 1);
  V ih = induction(k,t,s);
  V line = apply(k,apply(k,branch,s),ih);
  return at(k,line,X(z,1),lifted(k,X(t,0),X(t,2),p,ih));
}
