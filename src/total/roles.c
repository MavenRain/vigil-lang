/* A profile of already admitted entries. The last input is internal.
   Check the two endpoints of each proof with the kernel's conversion. */
#include <string.h>
#include "total/total.h"

typedef struct {
  const char *name, *detail, *law;
  unsigned arity;
} Role;

static const Role roles[ROLE_COUNT] = {
  {"node", "nodeDetail9", "contract_node", 16},
  {"validator", "validatorDetail9", "contract_validator", 16},
  {"light", "lightDetail9", "contract_light", 16},
  {"forecast", "forecastDetail9", "contract_forecast", 10},
  {"audit", "auditDetail9", "contract_audit", 15}
};

int role_binding(const char *name) {
  for (unsigned i = 0; i < ROLE_COUNT; ++i) {
    const Role *r = &roles[i];
    if (!strcmp(name,r->name) || !strcmp(name,r->law) || !strcmp(name,r->detail))
      return 1;
  }
  return 0;
}

static Binding *binding(K *k, const char *name) {
  for (size_t i = 0; i < k->count; ++i)
    if (!strcmp(k->defs[i]->name,name)) return k->defs[i];
  return NULL;
}

static Entry *lookup_entry(Program *p, const char *name) {
  for (unsigned i = 0; i < p->count; ++i)
    if (!strcmp(p->entry[i]->name,name)) return p->entry[i];
  return NULL;
}

static int signature(Entry *e, const Role *r) {
  if (e->arity != r->arity || e->tagged || e->words != 1 ||
      e->code[e->result].kind != NAT) return 0;
  for (unsigned i = 0; i < e->arity; ++i)
    if (e->code[i].kind != NAT) return 0;
  return 1;
}

/* Interpret the certified graph under the sole assumption that its
   last input is nonzero. Track only zero and nonzero. At an unknown
   test both arms must agree. A missing derivation is a refusal. */
enum { UNSURE, IS_ZERO, NONZERO };

static int veto_closes(Entry *e) {
  unsigned char fact[MAX_IR] = {0};
  fact[e->arity-1] = NONZERO;
  for (unsigned i = e->arity; i < e->count; ++i) {
    Instruction *p = &e->code[i];
    if (p->op == NUM) {
      fact[i] = compare(p->high,number(0)) ? NONZERO : IS_ZERO;
    } else if (p->op == EQN) {
      unsigned a = fact[p->a], b = fact[p->b];
      if (a != UNSURE && b != UNSURE && a != b) fact[i] = IS_ZERO;
    } else if (p->op == BOOL_ELIM) {
      unsigned char test = fact[p->a], yes = fact[p->b], no = fact[p->c];
      if (test == IS_ZERO || yes == no) fact[i] = no;
      else if (test == NONZERO) fact[i] = yes;
    }
  }
  return fact[e->result] == IS_ZERO;
}

/* The law must have constant family and the entry as left endpoint.
   Check the projection on shared fresh inputs, including every veto.
   A proof of equality on a list of sample calls is insufficient. */
static int erasure(K *k, const Role *r) {
  Binding *entry = binding(k,r->name);
  Binding *detail = binding(k,r->detail);
  Binding *law = binding(k,r->law);
  if (!entry || !detail || !law) return 0;
  V t = wh(k,law->item.ty);
  if (t->op != PATH ||
      !equal(k,t,path(k,entry->item.ty,entry->item.val,X(t,2)))) return 0;
  V right = X(t,2), full = detail->item.val;
  V type = wh(k,detail->item.ty);
  for (unsigned i = 0; i < r->arity; ++i) {
    if (type->op != PI || wh(k,X(type,1))->op != NAT) return 0;
    V x = fresh(k,"word");
    right = apply(k,wh(k,right),x);
    full = apply(k,wh(k,full),x);
    type = wh(k,inst(k,type,x));
    if (k->diag.set) return 0;
  }
  return type->op == SIG && wh(k,X(type,1))->op == NAT &&
         equal(k,right,N1(FST,full));
}

/* Export the admitted light graph only with its checkpoint interface
   and a second projection covering the entire input domain. */
int checkpoint_interface(K *k) {
  const Role r = {"checkpoint11","lightDetail9","contract_checkpoint11",16};
  Binding *cp = binding(k,r.name), *light = binding(k,"light");
  if (!cp || !light || !erasure(k,&r) || !equal(k,cp->item.ty,light->item.ty)) return 0;
  V a = cp->item.val, b = light->item.val;
  for (unsigned i = 0; i < r.arity; ++i) {
    V x = fresh(k,"frame");
    a = apply(k,wh(k,a),x);
    b = apply(k,wh(k,b),x);
    if (k->diag.set) return 0;
  }
  return equal(k,a,b) && !k->diag.set;
}

int select_roles(K *k, Program *p) {
  Entry *exports[ROLE_COUNT];
  for (unsigned i = 0; i < ROLE_COUNT; ++i) {
    const Role *r = &roles[i];
    Entry *e = lookup_entry(p,r->name);
    if (!e) return diag_fail(&k->diag,"ROLE_ENTRY",r->name,"missing scalar entry");
    k->name = e->name;
    k->line = e->line;
    k->col = e->col;
    if (!signature(e,r))
      return diag_fail(&k->diag,"ROLE_ABI",e->name,
                       "expected %u Nat inputs and one Nat word",r->arity);
    if (!erasure(k,r))
      return diag_fail(&k->diag,"ROLE_ERASURE",e->name,
                       "expected %s to project %s",r->law,r->detail);
    if (!veto_closes(e))
      return diag_fail(&k->diag,"ROLE_VETO",e->name,
                       "cannot prove zero on every nonzero guard result");
    exports[i] = e;
  }
  p->count = ROLE_COUNT;
  p->guarded = 1;
  for (unsigned i = 0; i < p->count; ++i) p->entry[i] = exports[i];
  return encode(k,p);
}
