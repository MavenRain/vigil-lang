#include <string.h>

#include "kernel/elab.h"

static int named(const char *s, const char *word) { return strcmp(s,word) == 0; }

static const char *split(const Term *t, const Term **args, int arity) {
  for (int i = arity-1; i >= 0; --i) {
    if (t->kind != TERM_APP) return "";
    args[i] = t->right;
    t = t->left;
  }
  return t->kind == TERM_VAR ? t->name : "";
}

static V read_face(K *k, const Term *t) {
  if (!enter(k)) return A(BAD);
  const Term *a[2];
  const char *s = split(t,a,1);
  V result;
  if (named(s,"is0") || named(s,"is1")) {
    result = face(k,check_at(k,a[0],A(I)),named(s,"is1"),0);
  } else if (named(s,"dir0") || named(s,"dir1")) {
    result = face(k,check_at(k,a[0],A(D)),named(s,"dir1"),1);
  } else {
    s = split(t,a,2);
    if (named(s,"inter") || named(s,"union")) {
      V left = read_face(k,a[0]);
      V right = read_face(k,a[1]);
      result = N2(named(s,"inter") ? AND : OR,left,right);
    } else {
      result = fail(k,"FACE_FORM","expected a boundary or a face connective");
    }
  }
  return leave(k,result);
}

static V compat(K *k, V outer, V inner) {
  if (!outer || !enter(k)) return inner;
  V joined = observed_head(k,N2(AND,outer,inner));
  if (joined != A(FALSITY)) return leave(k,joined);
  V result = outer->op == AND
    ? compat(k,X(outer,1),compat(k,X(outer,0),inner))
    : inner;
  return leave(k,result);
}

static V partial(K *k, V phi, const Term *term, V type) {
  V saved = k->restriction;
  V region = observed_head(k,within(k,phi));
  /* Still check unreachable syntax. It cannot license a bad term. */
  if (region != A(FALSITY)) {
    k->restriction = region;
  } else {
    V local = observed_head(k,phi);
    if (local != A(FALSITY)) k->restriction = compat(k,saved,local);
  }
  V result = check_at(k,term,type);
  k->restriction = saved;
  return result;
}

static V read_system(K *k, const Term *t, V type, unsigned count) {
  if (t->kind == TERM_VAR && named(t->name,"end")) return A(END);
  const Term *a[3];
  if (!named(split(t,a,3),"side")) return fail(k,"FACE_FORM","expected side or end");
  if (count >= MAX_SIDES) return fail(k,"FACE_LIMIT","too many tubes");
  if (!enter(k)) return A(BAD);
  V phi = read_face(k,a[0]);
  V u = partial(k,phi,a[1],constant(k,PI,A(I),type));
  V rest = read_system(k,a[2],type,count+1);
  return leave(k,N3(SIDE,phi,u,rest));
}

static Typed composition(K *k, const Term **a) {
  V ty = type_of(k,a[0]).val;
  V r = check_at(k,a[1],A(I));
  V s = check_at(k,a[2],A(I));
  V cap = check_at(k,a[3],ty);
  V walls = read_system(k,a[4],ty,0);
  if (!system_ok(k,r,cap,walls)) return typed(A(BAD),A(BAD));
  return typed(N5(HCOM,ty,r,s,cap,walls),ty);
}

static Typed coercion(K *k, const Term **a) {
  V line = motive(k,a[0],A(I)).val;
  V r = check_at(k,a[1],A(I));
  V s = check_at(k,a[2],A(I));
  V value = check_at(k,a[3],apply(k,line,r));
  return typed(N4(COE,line,r,s,value),apply(k,line,s));
}

static Typed path_type(K *k, const Term **a, int dependent) {
  Typed t = dependent ? motive(k,a[0],A(I)) : type_of(k,a[0]);
  V line = dependent ? t.val : constant(k,LAM,A(I),t.val);
  V x = check_at(k,a[1],apply(k,line,A(ZERO_I)));
  V y = check_at(k,a[2],apply(k,line,A(ONE_I)));
  return typed(N3(PATH,line,x,y),t.ty);
}

static V constant_line(K *k, V type) {
  V line = X(type,0);
  V left = apply(k,line,A(ZERO_I));
  V open = apply(k,line,fresh(k,"i"));
  if (!same(k,open,left))
    return fail(k,"PATH_FAMILY","expected a constant path family");
  V u = expose(k,left);
  if (u == A(U1) || u == A(TOP))
    return fail(k,"TYPE_LEVEL","path fiber would need Type 2");
  return left;
}

static Typed reflexivity(K *k, V want) {
  if (!want || want->op != PATH) return reject(k,"TYPE_INFER","give refl a path type");
  constant_line(k,want);
  if (!same(k,X(want,1),X(want,2)))
    return reject(k,"PATH_REFL","endpoints are not convertible");
  return typed(N3(PLAM,fresh(k,"i"),want,X(want,1)),want);
}

static Typed use_path(K *k, const char *s, const Term **a) {
  int map = named(s,"cong");
  Typed p = elab(k,a[map ? 1 : 0],NULL);
  V ty = expose(k,p.ty);
  if (ty->op != PATH) return reject(k,"TYPE_MISMATCH","expected a path");
  if (named(s,"at")) {
    V i = check_at(k,a[1],A(I));
    return typed(at(k,p.val,i,ty),apply(k,X(ty,0),i));
  }
  V dom = constant_line(k,ty);
  if (!map) return typed(inverse(k,p.val,ty),path(k,dom,X(ty,2),X(ty,1)));
  Typed fn = elab(k,a[0],NULL);
  V pi = expose(k,fn.ty);
  if (pi->op != PI || !same(k,X(pi,1),dom))
    return reject(k,"TYPE_MISMATCH","function domain differs from the path fiber");
  V cod = expose(k,X(pi,2));
  if (cod == A(U1) || cod == A(TOP))
    return reject(k,"TYPE_LEVEL","mapped path would need Type 2");
  V i = fresh(k,"i");
  V value = at(k,p.val,i,ty);
  V line = N3(LAM,i,A(I),inst(k,pi,value));
  V l = apply(k,fn.val,X(ty,1));
  V r = apply(k,fn.val,X(ty,2));
  V out = N3(PATH,line,l,r);
  return typed(N3(PLAM,i,out,apply(k,fn.val,value)),out);
}

/* Compatibility spellings elaborate to the same path operations.
   The intermediate endpoint and the family domain are checked. */
static Typed concatenate(K *k, const Term **a) {
  Typed p = elab(k,a[0],NULL), q = elab(k,a[1],NULL);
  V l = expose(k,p.ty), r = expose(k,q.ty);
  if (l->op != PATH || r->op != PATH)
    return reject(k,"TYPE_MISMATCH","trans needs two paths");
  V type = constant_line(k,l);
  if (!same(k,type,constant_line(k,r)) || !same(k,X(l,2),X(r,1)))
    return reject(k,"PATH_BOUNDARY","composed paths must meet in the same fiber");
  V i = fresh(k,"i"), j = fresh(k,"j");
  V right = N3(SIDE,N1(IS1,i),N3(LAM,j,A(I),at(k,q.val,j,r)),A(END));
  V walls = N3(SIDE,N1(IS0,i),constant(k,LAM,A(I),X(l,1)),right);
  V body = N5(HCOM,type,A(ZERO_I),A(ONE_I),at(k,p.val,i,l),walls);
  V out = path(k,type,X(l,1),X(r,2));
  return typed(N3(PLAM,i,out,body),out);
}

static Typed move(K *k, const Term **a) {
  Typed p = elab(k,a[1],NULL);
  V type = expose(k,p.ty);
  if (type->op != PATH) return reject(k,"TYPE_MISMATCH","transport needs a path");
  V family = motive(k,a[0],constant_line(k,type)).val;
  V x = check_at(k,a[2],apply(k,family,X(type,1)));
  V i = fresh(k,"i");
  V line = N3(LAM,i,A(I),apply(k,family,at(k,p.val,i,type)));
  return typed(N4(COE,line,A(ZERO_I),A(ONE_I),x),apply(k,family,X(type,2)));
}

static Typed equivalence(K *k, const char *s, const Term **a) {
  if (!named(s,"equiv") && !named(s,"Equiv") && !named(s,"ua")) {
    Typed e = elab(k,a[0],NULL);
    V ty = expose(k,e.ty);
    V map = ty->op == SIG ? expose(k,X(ty,1)) : A(BAD);
    V to = map->op == PI ? expose(k,X(map,2)) : A(BAD);
    if (map->op != PI || occurs(k,to,X(map,0)))
      return reject(k,"TYPE_MISMATCH","expected an equivalence");
    V from = X(map,1);
    if (from == A(I) || from == A(D) || !same(k,ty,equiv_type(k,from,to)))
      return reject(k,"TYPE_MISMATCH","expected a map with contractible fibers");
    V u = fresh(k,"y"), center = center_at(k,e.val,u);
    V f = N1(FST,e.val), g = N3(LAM,u,to,N1(FST,center));
    if (named(s,"retractOf"))
      return typed(retract(k,from,to,e.val),inverse_law(k,from,f,g));
    if (named(s,"sectionOf"))
      return typed(N3(LAM,u,to,N1(SND,center)),inverse_law(k,to,g,f));
    if (named(s,"contractOf")) {
      V y = check_at(k,a[1],to);
      V x = check_at(k,a[2],from);
      V p = check_at(k,a[3],path(k,to,apply(k,f,x),y));
      V center = center_at(k,e.val,y);
      V result = path(k,fiber_type(k,from,to,f,y),center,N2(PAIR,x,p));
      return typed(contract(k,e.val,y,x,p),result);
    }
    int rev = named(s,"backwardOf");
    V arrow = rev ? constant(k,PI,to,from) : map;
    return typed(rev ? g : f,arrow);
  }
  V from = check_at(k,a[0],A(U0));
  V to = check_at(k,a[1],A(U0));
  V ty = equiv_type(k,from,to);
  if (named(s,"Equiv")) return typed(ty,A(U0));
  if (named(s,"ua")) {
    V e = check_at(k,a[2],ty);
    V i = fresh(k,"i");
    V p = path(k,A(U0),from,to);
    V family = N4(GLUE,to,N1(IS0,i),from,e);
    return typed(N3(PLAM,i,p,family),p);
  }
  V f = check_at(k,a[2],constant(k,PI,from,to));
  V g = check_at(k,a[3],constant(k,PI,to,from));
  V l = check_at(k,a[4],inverse_law(k,from,f,g));
  V r = check_at(k,a[5],inverse_law(k,to,g,f));
  return typed(from_inverse(k,from,to,f,g,l,r),ty);
}

static Typed glue_rule(K *k, const char *s, const Term **a) {
  V base = check_at(k,a[0],A(U0));
  V phi = read_face(k,a[1]);
  V part = partial(k,phi,a[2],A(U0));
  V e = partial(k,phi,a[3],equiv_type(k,part,base));
  V g = N4(GLUE,base,phi,part,e);
  if (named(s,"Glue")) return typed(g,A(U0));
  if (named(s,"unglue")) return typed(N2(UNGLUE,g,check_at(k,a[4],g)),base);
  V t = partial(k,phi,a[4],part);
  V b = check_at(k,a[5],base);
  if (!compare_on(k,within(k,phi),apply(k,N1(FST,e),t),b))
    return reject(k,"GLUE_FACE","forward image and base disagree on the gluing face");
  return typed(N3(GLUED,g,t,b),g);
}

static Typed truncation(K *k, const char *s, const Term **a) {
  V type = check_at(k,a[0],A(U0));
  V trunc = N1(TRUNC,type);
  if (named(s,"Trunc")) return typed(trunc,A(U0));
  if (named(s,"inc")) return typed(N2(INC,type,check_at(k,a[1],type)),trunc);
  if (named(s,"squash")) {
    V x = check_at(k,a[1],trunc);
    V y = check_at(k,a[2],trunc);
    return typed(N3(SQUASH,type,x,y),path(k,trunc,x,y));
  }
  V b = check_at(k,a[1],A(U0));
  V x = fresh(k,"x"), y = fresh(k,"y");
  V law = N3(PI,x,b,N3(PI,y,b,path(k,b,x,y)));
  V prop = check_at(k,a[2],law);
  V f = check_at(k,a[3],constant(k,PI,type,b));
  V z = check_at(k,a[4],trunc);
  return typed(N5(TR_REC,type,b,prop,f,z),b);
}

Typed cube_form(K *k, const char *s, const Term **a, V want) {
  if (named(s,"i0") || named(s,"i1"))
    return typed(A(named(s,"i0") ? ZERO_I : ONE_I),A(I));
  if (named(s,"meet") || named(s,"join")) {
    V l = check_at(k,a[0],A(I)), r = check_at(k,a[1],A(I));
    return typed(N2(named(s,"meet") ? MEET : JOIN,l,r),A(I));
  }
  if (named(s,"d0") || named(s,"d1") || named(s,"both") || named(s,"neither")) {
    V p = A(named(s,"d1") || named(s,"both") ? ONE_I : ZERO_I);
    V n = A(named(s,"d0") || named(s,"both") ? ONE_I : ZERO_I);
    return typed(N2(DP,p,n),A(D));
  }
  if (named(s,"reverse")) {
    V d = check_at(k,a[0],A(D));
    return typed(N2(DP,dir(k,d,1),dir(k,d,0)),A(D));
  }
  if (named(s,"dMeet") || named(s,"dJoin")) {
    V l = check_at(k,a[0],A(D)), r = check_at(k,a[1],A(D));
    return typed(dir_op(k,named(s,"dMeet") ? MEET : JOIN,l,r),A(D));
  }
  if (named(s,"Path") || named(s,"PathP") || named(s,"Eq"))
    return path_type(k,a,named(s,"PathP"));
  if (named(s,"refl")) return reflexivity(k,want);
  if (named(s,"at") || named(s,"inv") || named(s,"symm") || named(s,"cong"))
    return use_path(k,s,a);
  if (named(s,"trans")) return concatenate(k,a);
  if (named(s,"transport")) return move(k,a);
  if (named(s,"hcom") || named(s,"hcomp")) return composition(k,a);
  if (named(s,"coe")) return coercion(k,a);
  if (named(s,"Equiv") || named(s,"equiv") || named(s,"ua") ||
      named(s,"forwardOf") || named(s,"backwardOf") || named(s,"contractOf") ||
      named(s,"retractOf") || named(s,"sectionOf")) return equivalence(k,s,a);
  if (named(s,"Glue") || named(s,"glue") || named(s,"unglue")) return glue_rule(k,s,a);
  if (named(s,"Trunc") || named(s,"inc") || named(s,"squash") || named(s,"truncRec"))
    return truncation(k,s,a);
  return reject(k,"CORE_NODE","no rule for this primitive");
}
