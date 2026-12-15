/* Recheck the derivation of fiber contraction in an empty environment.
   Only the closed term with exactly the expected type can be used. */
#include <string.h>
#include "kernel/kernel.h"

extern const unsigned char domain_source[];
extern const size_t domain_source_len;

V fiber_type(K *k, V a, V b, V f, V y) {
  V z = fresh(k,"z");
  return N3(SIG,z,a,path(k,b,apply(k,f,z),y));
}

V inverse_law(K *k, V type, V f, V g) {
  V x = fresh(k,"x");
  V y = apply(k,g,apply(k,f,x));
  return N3(PI,x,type,path(k,type,y,x));
}

static V statement(K *k) {
  V a = fresh(k,"A"), b = fresh(k,"B"), f = fresh(k,"f"), g = fresh(k,"g");
  V r = fresh(k,"r"), s = fresh(k,"s");
  V x = fresh(k,"x"), y = fresh(k,"y"), p = fresh(k,"p");
  V center = N2(PAIR,apply(k,g,y),apply(k,s,y));
  V conclusion = path(k,fiber_type(k,a,b,f,y),center,N2(PAIR,x,p));
  V result = N3(PI,p,path(k,b,apply(k,f,x),y),conclusion);
  result = N3(PI,y,b,N3(PI,x,a,result));
  result = N3(PI,s,inverse_law(k,b,g,f),result);
  result = N3(PI,r,inverse_law(k,a,f,g),result);
  result = N3(PI,g,constant(k,PI,b,a),result);
  result = N3(PI,f,constant(k,PI,a,b),result);
  return N3(PI,a,A(U0),N3(PI,b,A(U0),result));
}

static V proof(K *k) {
  if (k->diag.set) return A(BAD);
  if (k->contraction) return k->contraction;
  if (k->checking_proof) return fail(k,"CORE_PROOF","circular fiber derivation");
  K *sealed = arena_alloc(&k->arena,sizeof *sealed);
  if (!sealed) return fail(k,"CHECK_MEMORY","no room to check the fiber proof");
  *sealed = *k;
  sealed->journal = NULL;
  sealed->env = NULL;
  sealed->count = 0;
  sealed->depth = 0;
  sealed->restriction = NULL;
  sealed->checking_proof = 1;
  int ok = check_source(sealed,"fiber.lang",(const char *)domain_source,domain_source_len);
  k->arena = sealed->arena;
  k->work = sealed->work;
  k->serial = sealed->serial;
  k->pass = sealed->pass;
  if (!ok) {
    if (sealed->diag.set) {
      if (!strncmp(sealed->diag.code,"CHECK_",6)) {
        k->diag = sealed->diag;
        return A(BAD);
      }
      if (!strcmp(sealed->diag.code,"OOM"))
        return fail(k,"CHECK_MEMORY","no room to check the fiber proof");
    }
    return fail(k,"CORE_PROOF","invalid fiber derivation");
  }
  if (!sealed->count) return fail(k,"CORE_PROOF","invalid fiber derivation");
  Binding *last = sealed->defs[sealed->count-1];
  if (strcmp(last->name,"contractFiber") || !equal(k,last->item.ty,statement(k)))
    return fail(k,"CORE_PROOF","wrong fiber contraction signature");
  k->contraction = last->item.val;
  return k->contraction;
}

/* Equiv is a Sigma, with no additional primitive type former.
   Its evidence is a center and a contraction in each fiber. */
V equiv_type(K *k, V a, V b) {
  V f = fresh(k,"f"), y = fresh(k,"y");
  V c = fresh(k,"c"), w = fresh(k,"w");
  V fiber = fiber_type(k,a,b,f,y);
  V links = N3(PI,w,fiber,path(k,fiber,c,w));
  V cert = N3(PI,y,b,N3(SIG,c,fiber,links));
  return N3(SIG,f,constant(k,PI,a,b),cert);
}

V from_inverse(K *k, V a, V b, V f, V g, V r, V s) {
  V y = fresh(k,"y"), w = fresh(k,"w");
  V term = proof(k);
  V args[] = {a,b,f,g,r,s,y,N1(FST,w),N1(SND,w)};
  for (unsigned i = 0; i < sizeof args / sizeof args[0]; ++i)
    term = N2(APP,term,args[i]);
  V center = N2(PAIR,apply(k,g,y),apply(k,s,y));
  V links = N3(LAM,w,fiber_type(k,a,b,f,y),term);
  return N2(PAIR,f,N3(LAM,y,b,N2(PAIR,center,links)));
}

V center_at(K *k, V e, V y) {
  return N1(FST,apply(k,N1(SND,e),y));
}

V contract(K *k, V e, V y, V x, V p) {
  V links = N1(SND,apply(k,N1(SND,e),y));
  return apply(k,links,N2(PAIR,x,p));
}

/* Project the path to (x, refl) from the fiber over f x. */
V retract(K *k, V a, V b, V e) {
  V x = fresh(k,"x"), i = fresh(k,"i");
  V f = N1(FST,e), y = apply(k,f,x);
  V p = N3(PLAM,fresh(k,"j"),path(k,b,y,y),y);
  V center = center_at(k,e,y);
  V fiber_path = path(k,fiber_type(k,a,b,f,y),center,N2(PAIR,x,p));
  V point = at(k,contract(k,e,y,x,p),i,fiber_path);
  V target = path(k,a,N1(FST,center),x);
  return N3(LAM,x,a,N3(PLAM,i,target,N1(FST,point)));
}
