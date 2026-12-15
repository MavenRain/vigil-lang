/* Check the residual graph against the checked entry with fresh inputs.
   Reconstruct scalar types, upper bounds and a cost bound in topological
   order. No instruction supplies its own range certificate. */
#include "total/total.h"

static int reject_graph(K *k, const char *msg) {
  fail(k,"SAFETY_REP",msg);
  return 0;
}

static int literal(K *k, Instruction *p) {
  V v = p->source;
  switch (v->op) {
    case NUM: p->kind = NAT; p->high = v->num; break;
    case ONE: p->kind = UNIT; p->high = number(0); break;
    case YES: case NO: p->kind = BOOL; p->high = number(v->op == YES); break;
    default: return reject_graph(k,"nonliteral in a literal slot");
  }
  return 1;
}

static int selection(K *k, Instruction *p, Instruction *test, Instruction *yes, Instruction *no) {
  V v = p->source;
  if (v->op != BOOL_ELIM || test->source != wh(k,X(v,3)) ||
      yes->source != wh(k,X(v,2)) || no->source != wh(k,X(v,1)))
    return reject_graph(k,"case does not account for its test and both arms");
  if (test->kind != BOOL || yes->kind != no->kind)
    return reject_graph(k,"case has no uniform target representation");
  p->kind = yes->kind;
  p->high = compare(yes->high,no->high) >= 0 ? yes->high : no->high;
  return 1;
}

static int arithmetic(K *k, Instruction *p, Instruction *a, Instruction *b) {
  V v = p->source;
  if (a->kind != NAT || b->kind != NAT || wh(k,X(v,0)) != a->source)
    return reject_graph(k,"invalid arithmetic inputs");
  if (v->op == SUC) {
    if (p->op != ADD || b->op != NUM || compare(b->high,number(1)))
      return reject_graph(k,"successor must add exactly one");
  } else if (p->op != v->op || wh(k,X(v,1)) != b->source) {
    return reject_graph(k,"arithmetic instruction differs from the checked term");
  }
  p->kind = NAT;
  int fits = 1;
  switch (p->op) {
    case ADD: fits = plus(&p->high,a->high,b->high); break;
    case MUL: fits = times(&p->high,a->high,b->high); break;
    case SUB: p->high = a->high; break;
    case EQN: case LE: case LT: p->kind = BOOL; p->high = number(1); break;
    default: return reject_graph(k,"unknown arithmetic operation");
  }
  if (fits) return 1;
  fail(k,"SAFETY_WIDTH","cannot bound an intermediate by 2^256-1");
  return 0;
}

static int derive(K *k, Entry *e, unsigned i) {
  Instruction *p = &e->code[i];
  if (p->op == NUM) return literal(k,p);
  if ((unsigned)p->a >= i || (unsigned)p->b >= i)
    return reject_graph(k,"operand has no previous derivation");
  Instruction *a = &e->code[p->a], *b = &e->code[p->b];
  if (p->op != BOOL_ELIM) return arithmetic(k,p,a,b);
  if ((unsigned)p->c >= i) return reject_graph(k,"else arm has no previous derivation");
  return selection(k,p,a,b,&e->code[p->c]);
}

int certify(K *k, Entry *e, V body, int result, V *args, const int *kinds) {
  if (e->arity > MAX_ARGS || e->arity > e->count || e->count > MAX_IR ||
      (unsigned)e->result >= e->count)
    return reject_graph(k,"invalid graph or result index");
  /* Count loop visits, including the selector and decimal conversions.
     See the source-level cost model in docs/SAFETY.md. */
  unsigned cost = 65u * (MAX_ENTRIES + 1u) + 80u * (2u*LIMBS + 3u);
  for (unsigned i = 0; i < e->count; ++i) {
    Instruction *p = &e->code[i];
    if (i < e->arity) {
      int type = kinds[i];
      if (p->op != VAR || p->source != args[i] ||
          (type != BOOL && type != UNIT && type != NAT))
        return reject_graph(k,"invalid input position or type");
      p->kind = type;
      p->high = number(type == NAT ? UINT64_MAX : (uint64_t)(type == BOOL));
      if (type != NAT) e->tagged = 1;
      cost += 22u + LIMBS;
    } else {
      if (!derive(k,e,i) || k->diag.set) return 0;
      cost += 1u + LIMBS;
      if (p->op == MUL) cost += LIMBS * (1u + LIMBS);
      else if (p->op != NUM && p->op != BOOL_ELIM) cost += LIMBS;
    }
  }
  Instruction *out = &e->code[e->result];
  if (out->source != wh(k,body) || out->kind != result)
    return reject_graph(k,"result differs from the checked entry");
  e->words = (width(out->high)+1)/2;
  e->host_steps = cost;
  return !k->diag.set;
}
