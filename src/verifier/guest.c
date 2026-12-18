/* Reify the closed polymorphic program once. Only applications of
   the supplied operations can enter the field circuit. No proof
   bytes, program evaluations or verdicts are available here. */
#include "verifier/verifier.h"
#define domain_source verifier_source
#define domain_source_len verifier_source_len
#include "../../build/s11/guest.h"
#undef domain_source
#undef domain_source_len

typedef struct {
  V operation[3], input[V11_ARGUMENTS];
  V11Formula *result;
} Algebra;

static int arguments(K *k, V value, V head, V *out, unsigned n) {
  while (n) {
    value = wh(k,value);
    if (value->op != APP) return 0;
    out[--n] = X(value,1);
    value = X(value,0);
  }
  return wh(k,value) == head && !k->diag.set;
}

static int expression(K *k, const Algebra *a, V t, unsigned depth, unsigned *index) {
  V11Formula *f = a->result;
  if (depth > 32 || k->diag.set) return 0;
  t = wh(k,t);
  for (unsigned i = 0; i < f->arguments; ++i) {
    if (t == a->input[i]) {
      *index = i;
      return 1;
    }
  }
  for (unsigned i = 0; i < 3; ++i) {
    V x[2];
    if (arguments(k,t,a->operation[i],x,2)) {
      V11Term term = {i,0,0};
      if (!expression(k,a,x[0],depth+1,&term.left) ||
          !expression(k,a,x[1],depth+1,&term.right) || f->count >= V11_TERMS) return 0;
      *index = f->arguments+f->count;
      f->term[f->count++] = term;
      return 1;
    }
  }
  return 0;
}

static int formula(K *k, V f, V11Formula *out, unsigned count, int pair) {
  Algebra a;
  a.result = out;
  out->arguments = count;
  if (count > V11_ARGUMENTS) return 0;
  f = apply(k,wh(k,f),fresh(k,"field"));
  for (unsigned i = 0; i < 3; ++i) {
    a.operation[i] = fresh(k,"operation");
    f = apply(k,wh(k,f),a.operation[i]);
  }
  for (unsigned i = 0; i < count; ++i) {
    a.input[i] = fresh(k,"input");
    f = apply(k,wh(k,f),a.input[i]);
  }
  if (!pair) return expression(k,&a,f,0,&out->first);
  return expression(k,&a,N1(FST,f),0,&out->first) &&
         expression(k,&a,N1(SND,f),0,&out->second);
}

static int bound(K *k, V v, unsigned limit, unsigned *out) {
  v = wh(k,v);
  if (v->op != NUM || compare(v->num,number(limit))) return 0;
  *out = v->num.w[0];
  return 1;
}

static int schedule(K *k, V p, V11Guest *g) {
  V arg[11], args[4];
  for (unsigned i = 0; i < 11; ++i) {
    arg[i] = fresh(k,"phase");
    p = apply(k,wh(k,p),arg[i]);
  }
  if (!arguments(k,p,arg[2],args,4) ||
      !bound(k,args[0],16,&g->draws) || !bound(k,args[1],128,&g->blocks) ||
      !bound(k,args[2],QUERIES,&g->queries)) return 0;
  V rest = args[3];
  for (unsigned i = 0; i < V11_ACTIONS; ++i) {
    V pair[2], part = rest, body;
    if (i+1 < V11_ACTIONS) {
      if (!arguments(k,rest,arg[3],pair,2)) return 0;
      part = pair[0];
      rest = pair[1];
    }
    /* Each resource is consumed in the order of the VST1 cursor. */
    if (i < V11_EQUATIONS) {
      if (wh(k,part) != arg[4+i]) return 0;
    } else {
      if (!arguments(k,part,arg[4+i],&body,1)) return 0;
      if (i == V11_EQUATIONS) {
        if (!formula(k,body,&g->point,V11_ARGUMENTS,1)) return 0;
      } else if (!formula(k,body,&g->fold,5,0)) return 0;
    }
    g->action[i] = i;
  }
  return !k->diag.set;
}

int v11_guest(V11Guest *g) {
  K k;
  Program program;
  kernel_init(&k);
  memset(g,0,sizeof *g);
  int ok = check_source(&k,"verifier.lang",(const char *)verifier_source,
                        verifier_source_len) && admit(&k,&program);
  V main_term = NULL;
  for (size_t i = 0; ok && i < k.count; ++i)
    if (!strcmp(k.defs[i]->name,"verifier11")) main_term = k.defs[i]->item.val;
  ok = ok && main_term && schedule(&k,main_term,g);
  arena_release(&k.arena);
  return ok;
}
