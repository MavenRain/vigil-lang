/* The checkpoint returns the same receipt code as light. Retain all
   64 bits of every frame word. The safety test n+faults can also
   require a carry, even though the final receipt fits in one word. */
#include "verifier/code.h"

enum { LO = VP_FIRST, HI = LO+MAX_IR };

static int wide(const Entry *e, unsigned i) {
  return width(e->code[i].high) > 2;
}

static void high(Code11 *g, const Entry *e, unsigned i) {
  if (wide(e,i)) get(g,HI+i);
  else literal11(g,0);
}

static void less(Code11 *g, const Entry *e, unsigned a, unsigned b) {
  get(g,LO+a); get(g,LO+b); op(g,VP_LT);
  if (wide(e,a) || wide(e,b)) {
    high(g,e,a); high(g,e,b); op(g,VP_EQ); op(g,VP_AND);
    high(g,e,a); high(g,e,b); op(g,VP_LT); op(g,VP_OR);
  }
}

static void scalar(Code11 *g, const Entry *e, unsigned i) {
  const Instruction *p = &e->code[i];
  if (p->op == NUM && !wide(e,i)) {
    assign(g,LO+i,((uint64_t)p->high.w[1]<<32)|p->high.w[0]);
    return;
  }
  unsigned a = (unsigned)p->a, b = (unsigned)p->b, c = (unsigned)p->c;
  if (a >= i || b >= i) {
    v11_error(g,"invalid checkpoint operand");
    return;
  }
  if (p->op == EQN) {
    get(g,LO+a); get(g,LO+b); op(g,VP_EQ);
    if (wide(e,a) || wide(e,b)) {
      high(g,e,a); high(g,e,b); op(g,VP_EQ); op(g,VP_AND);
    }
  } else if (p->op == LE || p->op == LT) {
    if (p->op == LT) less(g,e,a,b);
    else { less(g,e,b,a); op(g,VP_NOT); }
  } else if (wide(e,a) || wide(e,b) || (wide(e,i) && p->op != ADD)) {
    v11_error(g,"unsupported wide checkpoint operation");
    return;
  } else if (p->op == ADD) {
    get(g,LO+a); get(g,LO+b); op(g,VP_ADD);
    if (wide(e,i)) {
      literal11(g,UINT64_MAX); op(g,VP_AND); set(g,LO+i);
      get(g,LO+i); get(g,LO+a); op(g,VP_LT); set(g,HI+i);
      return;
    }
  } else if (p->op == MUL) {
    get(g,LO+a); get(g,LO+b); op(g,VP_MUL);
  } else if (p->op == SUB) {
    get(g,LO+a); get(g,LO+b); op(g,VP_SUB);
    less(g,e,a,b); op(g,VP_NOT); op(g,VP_MUL);
  } else if (p->op == BOOL_ELIM && c < i && !wide(e,c)) {
    get(g,LO+a); get(g,LO+b); op(g,VP_MUL);
    get(g,LO+a); op(g,VP_NOT); get(g,LO+c); op(g,VP_MUL); op(g,VP_ADD);
  } else {
    v11_error(g,"unsupported checkpoint operation");
    return;
  }
  set(g,LO+i);
}

void v11_checkpoint(Code11 *g) {
  const Entry *e = g->spec->light;
  if (e->arity != 16 || e->count > MAX_IR || e->count < e->arity ||
      (unsigned)e->result >= e->count || e->words != 1) {
    v11_error(g,"invalid light interface");
    return;
  }
  v11_begin(g,FN_MAIN,0);
  literal11(g,0); op(g,VP_INPUT32); literal11(g,0x31504356); op(g,VP_EQ); set(g,VP_OK);
  v11_hash(g,VP_HASH,g->spec->program);
  literal11(g,VP_BUFFER); literal11(g,4); v11_op(g,VP_READ,32);
  literal11(g,VP_BUFFER); literal11(g,VP_HASH); op(g,VP_SAME); check(g);
  for (unsigned i = 0; i < e->arity; ++i) {
    v11_op(g,VP_FRAME64,36+8*i);
    set(g,LO+i);
  }
  get(g,LO); literal11(g,g->spec->phase); op(g,VP_EQ); check(g);
  for (unsigned i = e->arity; i < e->count; ++i) scalar(g,e,i);
  get(g,LO+(unsigned)e->result); get(g,VP_OK); op(g,VP_MUL); op(g,VP_RETURN);
  v11_end(g);
}
