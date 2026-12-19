/* Bidirectional elaboration. Only the operations in this table are
   primitive. A dimension is a binder sort, never a first-class type. */
#include <string.h>
#include "kernel/elab.h"

typedef struct { const char *name; int arity, op; } Form;
enum { SORT = -1, PRODUCT = -2, IF = -3, FOLD = -4, CUBICAL = -5,
       BOTH_BOOL = -6, EITHER_BOOL = -7, SYSTEM = -8 };
static const Form forms[] = {
  {"I",0,SORT}, {"D",0,SORT},
  {"Nat",0,NAT}, {"Bool",0,BOOL}, {"Flag",0,BOOL},
  {"Unit",0,UNIT}, {"Empty",0,EMPTY}, {"unit",0,ONE},
  {"true",0,YES}, {"false",0,NO}, {"flagYes",0,YES}, {"flagNo",0,NO},
  {"Prod",2,PRODUCT}, {"pair",2,PAIR}, {"pack",2,PAIR},
  {"first",1,FST}, {"second",1,SND}, {"witness",1,FST}, {"payload",1,SND},
  {"absurd",2,ABSURD}, {"unitElim",3,UNIT_ELIM}, {"boolElim",4,BOOL_ELIM},
  {"boolIf",3,IF}, {"flagIf",3,IF}, {"boolAnd",2,BOTH_BOOL}, {"boolOr",2,EITHER_BOOL},
  {"suc",1,SUC}, {"natAdd",2,ADD}, {"natMul",2,MUL}, {"natSub",2,SUB},
  {"natLe",2,LE}, {"natLt",2,LT}, {"natEq",2,EQN},
  {"natRec",4,NAT_REC}, {"fold",3,FOLD},
  {"i0",0,CUBICAL}, {"i1",0,CUBICAL}, {"meet",2,CUBICAL}, {"join",2,CUBICAL},
  {"d0",0,CUBICAL}, {"d1",0,CUBICAL}, {"both",0,CUBICAL}, {"neither",0,CUBICAL},
  {"reverse",1,CUBICAL}, {"dMeet",2,CUBICAL}, {"dJoin",2,CUBICAL},
  {"is0",1,SYSTEM}, {"is1",1,SYSTEM}, {"dir0",1,SYSTEM}, {"dir1",1,SYSTEM},
  {"inter",2,SYSTEM}, {"union",2,SYSTEM}, {"side",3,SYSTEM}, {"end",0,SYSTEM},
  {"Path",3,CUBICAL}, {"PathP",3,CUBICAL}, {"refl",0,CUBICAL}, {"at",2,CUBICAL},
  {"Eq",3,CUBICAL}, {"symm",1,CUBICAL}, {"trans",2,CUBICAL}, {"transport",3,CUBICAL},
  {"inv",1,CUBICAL}, {"cong",2,CUBICAL}, {"hcom",5,CUBICAL}, {"hcomp",5,CUBICAL},
  {"coe",4,CUBICAL}, {"Equiv",2,CUBICAL}, {"equiv",6,CUBICAL},
  {"forwardOf",1,CUBICAL}, {"backwardOf",1,CUBICAL}, {"ua",3,CUBICAL},
  {"retractOf",1,CUBICAL}, {"sectionOf",1,CUBICAL}, {"contractOf",4,CUBICAL},
  {"Glue",4,CUBICAL}, {"glue",6,CUBICAL}, {"unglue",5,CUBICAL},
  {"Trunc",1,CUBICAL}, {"inc",2,CUBICAL}, {"squash",3,CUBICAL}, {"truncRec",5,CUBICAL},
  {"Evidence",0,EV_TYPE}, {"evNone",0,EV_NONE}, {"evAdd",2,EV_ADD},
  {"evSwap",3,EV_SWAP}, {"evRetry",2,EV_RETRY}, {"evInd",6,EV_IND},
  {"slhVote",4,SLH_VOTE}, {"slhRecover",6,SLH_RECOVER}
};

static const Form *form(const char *name) {
  for (size_t i = 0; i < sizeof forms / sizeof forms[0]; ++i)
    if (!strcmp(name,forms[i].name)) return &forms[i];
  return NULL;
}

int kernel_reserved(const char *name) { return form(name) != NULL || signature_literal(name); }

int remember(K *k, int kind, V face, V a, V b) {
  if (!k->journal) return 1;
  if (k->diag.set) return 0;
  Note *n = arena_alloc(&k->arena,sizeof *n);
  if (!n) {
    fail(k,"CHECK_MEMORY","no room for the conversion journal");
    return 0;
  }
  n->kind = kind;
  n->face = face;
  n->left = a;
  n->right = b;
  *k->journal = n;
  k->journal = &n->next;
  return 1;
}

V observed_head(K *k, V v) {
  V head = wh(k,v);
  if (!remember(k,EXPOSED,NULL,v,head)) return A(BAD);
  return head;
}

Typed typed(V term, V type) {
  Typed result = {term,type};
  return result;
}

Typed reject(K *k, const char *code, const char *message) {
  return typed(fail(k,code,message),A(BAD));
}

V check_at(K *k, const Term *t, V type) {
  return elab(k,t,type).val;
}

static int dim(V v) { return v->op == I || v->op == D; }

/* View an expected type only on the current face. Use a head rule
   when all pieces entail its premise. Never write this local result
   to the reduction cache. */
static V on_face(K *k, V t) {
  switch (t->op) {
    case AT:
      if (branch_same(k,X(t,1),A(ZERO_I))) return X(X(t,2),1);
      if (branch_same(k,X(t,1),A(ONE_I))) return X(X(t,2),2);
      break;
    case GLUE:
      if (branch_same(k,X(t,1),A(TRUTH))) return X(t,2);
      if (branch_same(k,X(t,1),A(FALSITY))) return X(t,0);
      break;
    case BOOL_ELIM:
      if (branch_same(k,X(t,3),A(NO))) return X(t,1);
      if (branch_same(k,X(t,3),A(YES))) return X(t,2);
      break;
    case UNIT_ELIM:
      if (branch_same(k,X(t,2),A(ONE))) return X(t,1);
      break;
    case COE:
      if (branch_same(k,X(t,1),X(t,2))) return X(t,3);
      break;
    case HCOM:
      if (branch_same(k,X(t,1),X(t,2))) return X(t,3);
      for (V w = X(t,4); w->op == SIDE; w = X(w,2))
        if (branch_same(k,X(w,0),A(TRUTH))) return apply(k,X(w,1),X(t,2));
      break;
    case PARTIAL:
      for (V w = X(t,0); w->op == SIDE; w = X(w,2))
        if (branch_same(k,X(w,0),A(TRUTH))) return X(w,1);
      break;
    default: break;
  }
  return t;
}

V expose(K *k, V type) {
  V t = observed_head(k,type);
  if (!k->restriction) return t;
  while (spend(k)) {
    V next = on_face(k,t);
    if (next == t || !branch_same(k,t,next)) return t;
    t = observed_head(k,next);
  }
  return A(BAD);
}

Typed type_of(K *k, const Term *t) {
  Typed r = elab(k,t,NULL);
  V u = expose(k,r.ty);
  if (u == A(TOP)) return reject(k,"TYPE_LEVEL","Type 1 has no higher universe");
  if (u != A(U0) && u != A(U1)) return reject(k,"TYPE_FORM","expected a type");
  return typed(r.val,u);
}

static Typed domain(K *k, const Term *t) {
  if (t->kind == TERM_VAR) {
    if (!strcmp(t->name,"I")) return typed(A(I),A(U0));
    if (!strcmp(t->name,"D")) return typed(A(D),A(U0));
  }
  return type_of(k,t);
}

static int push(K *k, Binding *b, const char *name, V v, V type) {
  if (k->diag.set) return 0;
  if (name && kernel_reserved(name)) {
    fail(k,"REFUSE_NAME","a primitive cannot be rebound");
    return 0;
  }
  b->name = name;
  b->line = k->line;
  b->col = k->col;
  b->item = typed(v,type);
  b->outer = k->env;
  k->env = b;
  return 1;
}

static V maximum(K *k, V l, V r) {
  return A(l->op == U1 || r->op == U1 ? U1 : U0);
}

static Typed former_group(K *k, const Term *t, Typed dom) {
  k->line = t->line;
  k->col = t->col;
  int op = t->kind == TERM_PI ? PI : SIG;
  if (dim(dom.val) && (op != PI || !t->name))
    return reject(k,"DIM_KIND","a dimension requires a named function binder");
  V x = fresh(k,t->name);
  Binding b;
  if (!push(k,&b,t->name,x,dom.val)) return typed(A(BAD),A(BAD));
  Typed body;
  if (t->right->kind == t->kind && t->right->grouped) {
    if (!enter(k)) {
      k->env = b.outer;
      return typed(A(BAD),A(BAD));
    }
    body = former_group(k,t->right,dom);
    remember(k,INFERRED,k->restriction,body.ty,NULL);
    k->depth--;
  } else {
    body = type_of(k,t->right);
  }
  k->env = b.outer;
  return typed(N3(op,x,dom.val,body.val),maximum(k,dom.ty,body.ty));
}

static Typed former(K *k, const Term *t) {
  Typed dom = domain(k,t->left);
  return former_group(k,t,dom);
}

static Typed abstract_one(K *k, const Term *t, V want, V suggested, V ann, int allow_u1) {
  k->line = t->line;
  k->col = t->col;
  V dom = suggested;
  int p = want && want->op == PATH;
  if (want) {
    if (want->op != PI && !p)
      return reject(k,"TYPE_MISMATCH","abstraction needs a function or a path");
    dom = p ? A(I) : X(want,1);
  }
  if (ann) {
    if (dom && !same(k,dom,ann))
      return reject(k,dim(ann) || dim(dom) ? "DIM_KIND" : "TYPE_MISMATCH",
                    "binder domain disagrees with the expected type");
    dom = ann;
  }
  if (!dom) return reject(k,"TYPE_INFER","give the binder a domain");
  V x = fresh(k,t->name);
  Binding b;
  if (!push(k,&b,t->name,x,dom)) return typed(A(BAD),A(BAD));
  V target = want ? (p ? apply(k,X(want,0),x) : inst(k,want,x)) : NULL;
  Typed body;
  if (t->right->kind == TERM_LAM && t->right->grouped) {
    if (!enter(k)) {
      k->env = b.outer;
      return typed(A(BAD),A(BAD));
    }
    V next_want = target ? expose(k,target) : NULL;
    body = abstract_one(k,t->right,next_want,NULL,ann,0);
    remember(k,INFERRED,k->restriction,body.ty,NULL);
    k->depth--;
  } else {
    body = elab(k,t->right,target);
  }
  k->env = b.outer;
  k->line = t->line;
  k->col = t->col;
  if (dim(body.ty)) return reject(k,"DIM_KIND","a dimension cannot escape as data");
  if (p) {
    if (!same(k,subst(k,body.val,x,A(ZERO_I)),X(want,1)) ||
        !same(k,subst(k,body.val,x,A(ONE_I)),X(want,2)))
      return reject(k,"PATH_BOUNDARY","path body misses an endpoint");
    return typed(N3(PLAM,x,want,body.val),want);
  }
  V bty = expose(k,body.ty);
  if (bty == A(TOP) || (!allow_u1 && bty == A(U1)))
    return reject(k,"TYPE_LEVEL","function would need Type 2");
  V pi = want ? want : N3(PI,x,dom,body.ty);
  return typed(N3(LAM,x,dom,body.val),pi);
}

static Typed abstract(K *k, const Term *t, V want, V suggested, int allow_u1) {
  V ann = t->left ? domain(k,t->left).val : NULL;
  return abstract_one(k,t,want,suggested,ann,allow_u1);
}

Typed motive(K *k, const Term *t, V dom) {
  Typed f = t->kind == TERM_LAM ? abstract(k,t,NULL,dom,1) : elab(k,t,NULL);
  if (t->kind == TERM_LAM) remember(k,INFERRED,k->restriction,f.ty,NULL);
  V pi = expose(k,f.ty);
  if (pi->op != PI || !same(k,X(pi,1),dom))
    return reject(k,dim(dom) ? "DIM_KIND" : "TYPE_MISMATCH","wrong family domain");
  V level = expose(k,X(pi,2));
  if (level != A(U0) && level != A(U1))
    return reject(k,"TYPE_FORM","family must return types");
  return typed(f.val,level);
}

static Typed product(K *k, const Term **a, V want) {
  if (want && want->op == SIG) {
    V x = check_at(k,a[0],X(want,1));
    V y = check_at(k,a[1],inst(k,want,x));
    return typed(N2(PAIR,x,y),want);
  }
  Typed x = elab(k,a[0],NULL);
  Typed y = elab(k,a[1],NULL);
  if (dim(x.ty) || dim(y.ty)) return reject(k,"DIM_KIND","cannot pair dimensions");
  V xt = expose(k,x.ty), yt = expose(k,y.ty);
  if (xt == A(U1) || yt == A(U1) || xt == A(TOP) || yt == A(TOP))
    return reject(k,"TYPE_LEVEL","pair would need Type 2");
  return typed(N2(PAIR,x.val,y.val),constant(k,SIG,x.ty,y.ty));
}

static Typed elimination(K *k, int op, const Term **a) {
  V type = A(op == NAT_REC ? NAT : op == BOOL_ELIM ? BOOL : UNIT);
  V f = motive(k,a[0],type).val;
  V zero = op == NAT_REC ? numeral(k,number(0)) : A(op == BOOL_ELIM ? NO : ONE);
  V base = check_at(k,a[1],apply(k,f,zero));
  V v = check_at(k,a[op == UNIT_ELIM ? 2 : 3],type);
  V ty = apply(k,f,v);
  if (op == UNIT_ELIM) return typed(N3(op,f,base,v),ty);
  V step_type;
  if (op == NAT_REC) {
    V n = fresh(k,"n");
    V step = constant(k,PI,apply(k,f,n),apply(k,f,N1(SUC,n)));
    step_type = N3(PI,n,type,step);
  } else {
    step_type = apply(k,f,A(YES));
  }
  V next = check_at(k,a[2],step_type);
  return typed(N4(op,f,base,next,v),ty);
}

static Typed conditional(K *k, int op, const Term **a, V want) {
  V cond = check_at(k,a[0],A(BOOL));
  V l, r, ty;
  if (op == IF) {
    Typed t = elab(k,a[1],want);
    ty = t.ty;
    if (dim(ty)) return reject(k,"DIM_KIND","a Boolean cannot select a dimension");
    if (expose(k,ty) == A(TOP)) return reject(k,"TYPE_LEVEL","case would need Type 2");
    r = t.val;
    l = check_at(k,a[2],ty);
  } else {
    ty = A(BOOL);
    V other = check_at(k,a[1],ty);
    l = op == BOTH_BOOL ? A(NO) : other;
    r = op == BOTH_BOOL ? other : A(YES);
  }
  return typed(N4(BOOL_ELIM,constant(k,LAM,A(BOOL),ty),l,r,cond),ty);
}

/* By induction a fixed translation starting at b yields b + n*c.
   The fresh accumulator must be absent from c, including inside any
   projections, arguments or types. Check both orders of addition. */
static V increment(K *k, V x, V field, V body) {
  if (body->op != ADD) return NULL;
  for (int side = 0; side < 2; ++side) {
    V c = X(body,1-side);
    if (!occurs(k,c,x) && branch_on(k,NULL,X(body,side),field)) return c;
  }
  return NULL;
}

static V fold_term(K *k, V ty, V init, V step, V count);

static Typed fold_nat(K *k, const Term **a) {
  Typed init = elab(k,a[1],NULL);
  V ty = expose(k,init.ty);
  int pair = ty->op == SIG && same(k,ty,constant(k,SIG,A(NAT),A(NAT)));
  if (ty != A(NAT) && !pair)
    return reject(k,"TYPE_MISMATCH","fold accumulator must be Nat or Prod Nat Nat");
  V step = check_at(k,a[0],constant(k,PI,ty,ty));
  V count = check_at(k,a[2],A(NAT));
  /* Specialization belongs here, before any application of an enclosing
     lambda. Never use a later argument to license an open step. */
  if (k->journal && !k->diag.set) {
    int closed = 1;
    for (Binding *b=k->env;b && closed;b=b->outer) {
      V x = b->item.val;
      if (x->op == VAR && (occurs(k,step,x) || occurs(k,ty,x))) closed = 0;
    }
    if (closed) return typed(stored_fold(k,ty,init.val,step,count),ty);
  }
  return typed(fold_term(k,ty,init.val,step,count),ty);
}

/* For a closed step the recipe keeps the four checked inputs. Recreate
   the fifth child, including the entire translation proof, on every load.
   Open steps record the individual decisions through the ordinary journal. */
V stored_fold(K *k, V ty, V init, V step, V count) {
  Note **saved = k->journal;
  k->journal = NULL;
  V code = fold_term(k,ty,init,step,count);
  k->journal = saved;
  return N5(FOLD_APP,ty,init,step,count,code);
}

static V fold_term(K *k, V ty, V init, V step, V count) {
  V x = fresh(k,"acc");
  V body = observed_head(k,apply(k,step,x));
  V f = constant(k,LAM,A(NAT),ty);
  V next = constant(k,LAM,A(NAT),step);
  V fold = N4(NAT_REC,f,init,next,count);
  if (ty->op != SIG) {
    V c = increment(k,x,x,body);
    return c ? N2(ADD,init,N2(MUL,count,c)) : fold;
  }
  /* A projected translation is independent of the other component.
     Keep the full structural fold for every unproved projection. */
  if (body->op != PAIR) return fold;
  V parts[2];
  for (int i = 0; i < 2; ++i) {
    int op = i == 0 ? FST : SND;
    V c = increment(k,x,N1(op,x),observed_head(k,X(body,i)));
    parts[i] = c ? N2(ADD,N1(op,init),N2(MUL,count,c)) : N1(op,fold);
  }
  return N2(PAIR,parts[0],parts[1]);
}

static Typed primitive(K *k, const Form *f, const Term **a, V want) {
  int op = f->op;
  switch (op) {
    case SORT: return reject(k,"DIM_KIND","dimension sorts are only legal on binders");
    case SYSTEM: return reject(k,"FACE_FORM","face syntax outside a system");
    case NAT: case UNIT: case BOOL: case EMPTY: return typed(A(op),A(U0));
    case YES: case NO: return typed(A(op),A(BOOL));
    case ONE: return typed(A(ONE),A(UNIT));
    case PRODUCT: {
      Typed l = type_of(k,a[0]);
      Typed r = type_of(k,a[1]);
      return typed(constant(k,SIG,l.val,r.val),maximum(k,l.ty,r.ty));
    }
    case PAIR: return product(k,a,want);
    case FST: case SND: {
      Typed s = elab(k,a[0],NULL);
      V sig = expose(k,s.ty);
      if (sig->op != SIG) return reject(k,"TYPE_MISMATCH","projection needs a pair");
      V type = op == FST ? X(sig,1) : inst(k,sig,N1(FST,s.val));
      return typed(N1(op,s.val),type);
    }
    case ABSURD: {
      V ty = type_of(k,a[0]).val;
      return typed(N2(ABSURD,ty,check_at(k,a[1],A(EMPTY))),ty);
    }
    case BOOL_ELIM: case UNIT_ELIM: case NAT_REC: return elimination(k,op,a);
    case SLH_VOTE: case SLH_RECOVER: return protocol_form(k,op,a);
    case EV_TYPE: case EV_NONE: case EV_ADD: case EV_SWAP: case EV_RETRY: case EV_IND:
      return evidence_form(k,op,a);
    case IF: case BOTH_BOOL: case EITHER_BOOL: return conditional(k,op,a,want);
    case FOLD: return fold_nat(k,a);
    case SUC: return typed(N1(SUC,check_at(k,a[0],A(NAT))),A(NAT));
    case ADD: case MUL: case SUB: case LE: case LT: case EQN: {
      V l = check_at(k,a[0],A(NAT));
      V r = check_at(k,a[1],A(NAT));
      return typed(N2(op,l,r),A(op == ADD || op == MUL || op == SUB ? NAT : BOOL));
    }
    default: return cube_form(k,f->name,a,want);
  }
}

static Typed lookup(K *k, const char *name) {
  for (Binding *b = k->env; b; b = b->outer) {
    if (!spend(k)) return typed(A(BAD),A(BAD));
    if (b->name && !strcmp(name,b->name)) return b->item;
  }
  if (k->name && !strcmp(k->name,name))
    return reject(k,"REFUSE_REC","self reference has no decreasing argument");
  diag_fail(&k->diag,"NAME_UNKNOWN",k->name,"%d:%d: unknown name %s",k->line,k->col,name);
  return typed(A(BAD),A(BAD));
}

static Typed application(K *k, const Term *t, V want) {
  const Term *head = t, *args[6];
  int n = 0;
  while (head->kind == TERM_APP && n <= 6) {
    head = head->left;
    ++n;
  }
  const Form *f = head->kind == TERM_VAR ? form(head->name) : NULL;
  if (f && n <= f->arity) {
    if (n != f->arity)
      return reject(k,"ELIM_ARITY","primitive requires every argument and case");
    const Term *cur = t;
    for (int i = n-1; i >= 0; --i) {
      args[i] = cur->right;
      cur = cur->left;
    }
    return primitive(k,f,args,want);
  }
  if (t->kind == TERM_VAR && signature_literal(t->name)) return decode_signature(k,t->name);
  if (t->kind == TERM_VAR) return lookup(k,t->name);
  Typed fn = elab(k,t->left,NULL);
  V pi = expose(k,fn.ty);
  if (pi->op != PI) return reject(k,"TYPE_APPLY","expected a function");
  V x = check_at(k,t->right,X(pi,1));
  /* Retain the checked application. Beta reduction is demand driven.
     A projection may only need the head of a large proof. */
  return typed(N2(APP,fn.val,x),inst(k,pi,x));
}

unsigned char *endpoint_at(const EndpointMap *map, const Term *t) {
  if (!map || t->line < 1 || (size_t)t->line > map->lines || t->col < 1) return NULL;
  size_t i = (size_t)map->start[t->line-1] + (size_t)t->col-1;
  return i < map->bytes ? map->mark+i : NULL;
}

static Typed infer(K *k, const Term *t, V want) {
  switch (t->kind) {
    case TERM_NAT:
      if (want == A(I) && t->nat < 2) {
        /* The sealed fiber proof has its own source positions. */
        if (k->endpoints && !k->checking_proof) {
          unsigned char *mark = endpoint_at(k->endpoints,t);
          if (mark) *mark = 1;
        }
        return typed(A(t->nat ? ONE_I : ZERO_I),A(I));
      }
      return typed(numeral(k,number(t->nat)),A(NAT));
    case TERM_UNIV:
      if (t->nat > 1) return reject(k,"TYPE_LEVEL","only Type 0 and Type 1 exist");
      return t->nat ? typed(A(U1),A(TOP)) : typed(A(U0),A(U1));
    case TERM_PI: case TERM_SIGMA: return former(k,t);
    case TERM_LAM: return abstract(k,t,want,NULL,0);
    case TERM_APP: case TERM_VAR: return application(k,t,want);
  }
  return reject(k,"CORE_NODE","invalid syntax tag");
}

Typed elab(K *k, const Term *t, V expected) {
  if (!enter(k)) return typed(A(BAD),A(BAD));
  k->line = t->line;
  k->col = t->col;
  V want = expected ? expose(k,expected) : NULL;
  Typed r = infer(k,t,want);
  remember(k,INFERRED,k->restriction,r.ty,NULL);
  k->line = t->line;
  k->col = t->col;
  if (want && !same(k,r.ty,want)) {
    if (r.ty == A(TOP)) reject(k,"TYPE_LEVEL","Type 1 does not inhabit itself");
    if (dim(want) || dim(r.ty)) reject(k,"DIM_KIND","wrong kind of dimension");
    reject(k,"TYPE_MISMATCH","term does not have the expected type");
  }
  k->depth--;
  return k->diag.set ? typed(A(BAD),A(BAD)) : r;
}

int check_definition(K *k, const Decl *d) {
  k->name = d->name;
  k->line = d->line;
  k->col = d->col;
  if (d->kind != DECL_DEF || d->is_rec) {
    if (d->kind == DECL_AXIOM) fail(k,"REFUSE_AXIOM","provide a checked definition");
    else if (d->kind == DECL_FAMILY) fail(k,"REFUSE_DATA","unlicensed type former");
    else fail(k,"REFUSE_REC","use structural natural recursion");
    return 0;
  }
  if (kernel_reserved(d->name) || strlen(d->name) >= sizeof k->diag.def) {
    fail(k,"REFUSE_NAME","reserved name or name longer than 63 bytes");
    return 0;
  }
  for (size_t i = 0; i < k->count; ++i) {
    if (!strcmp(k->defs[i]->name,d->name)) {
      fail(k,"REFUSE_NAME","duplicate definition");
      return 0;
    }
  }
  V ty = d->type->kind == TERM_UNIV && d->type->nat == 1
           ? A(U1) : type_of(k,d->type).val;
  V v = check_at(k,d->body,ty);
  if (k->diag.set) return 0;
  Binding *b = arena_alloc(&k->arena,sizeof *b);
  if (!b) {
    fail(k,"CHECK_MEMORY","definition arena exhausted");
    return 0;
  }
  if (k->count >= MAX_DEFS) {
    fail(k,"CHECK_LIMIT","more than 2048 definitions");
    return 0;
  }
  if (!push(k,b,d->name,v,ty)) return 0;
  b->line = d->line;
  b->col = d->col;
  k->defs[k->count++] = b;
  return 1;
}

int parse_declarations(K *k, const char *file, const char *src, size_t size, DeclList *out) {
  enum { SOURCE_MAX = 1048576 };
  TokenList ts;
  if (k->diag.set) return 0;
  if (size > SOURCE_MAX)
    return diag_fail(&k->diag,"IO_SIZE",NULL,"source exceeds 1 MiB");
  if (size > 0 && memchr(src,0,size))
    return diag_fail(&k->diag,"LEX_NUL",NULL,"NUL in source");
  return lex_source(&k->arena,file,src,size,&ts,&k->diag) &&
         parse_source(&k->arena,file,ORIGIN_PROGRAM,&ts,out,&k->diag);
}

int check_source(K *k, const char *file, const char *src, size_t size) {
  return check_syntax(k,file,src,size,NULL);
}

int check_syntax(K *k, const char *file, const char *src, size_t size, DeclList *syntax) {
  DeclList list = {0};
  int parsed = parse_declarations(k,file,src,size,&list);
  if (syntax) *syntax = list;
  if (!parsed) return 0;
  if (k->count > MAX_DEFS || list.count > MAX_DEFS - k->count)
    return diag_fail(&k->diag,"CHECK_LIMIT",NULL,"more than %d definitions",MAX_DEFS);
  /* From a closed context without a face restriction, each declaration
     may refer only to closed predecessors. Its binders scope their
     bodies, so a later substitution cannot affect either root. Refine
     just these two free-variable masks. Instantiation still visits the
     body with its own mask. */
  int closed = !k->restriction;
  for (Binding *b = k->env; b && closed; b = b->outer)
    if (!b->item.ty || !b->item.val || b->item.ty->vars || b->item.val->vars)
      closed = 0;
  for (size_t i = 0; i < list.count; ++i) {
    if (!check_definition(k,&list.items[i])) return 0;
    if (closed) {
      k->env->item.ty->vars = 0;
      k->env->item.val->vars = 0;
    }
  }
  return !k->diag.set;
}
