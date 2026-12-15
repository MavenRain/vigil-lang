#include <string.h>

#include "total/total.h"

static int unsafe(K *k, const char *code, const char *why) {
  fail(k,code,why);
  return -1;
}

static int append(K *k, Entry *e, Instruction ins) {
  if (e->count >= MAX_IR)
    return unsafe(k,"SAFETY_MEMORY","entry needs more than 512 IR values");
  int id = (int)e->count++;
  e->code[id] = ins;
  return id;
}

static int lower(K *k, Entry *e, V v);

static int select_value(K *k, Entry *e, V v) {
  int test = lower(k,e,X(v,3));
  int yes = lower(k,e,X(v,2));
  int no = lower(k,e,X(v,1));
  if (test < 0 || yes < 0 || no < 0) return -1;
  Instruction ins = { .source=v, .op=BOOL_ELIM, .a=test, .b=yes, .c=no };
  return append(k,e,ins);
}

static int arithmetic(K *k, Entry *e, V v) {
  V rhs = v->op == SUC ? numeral(k,number(1)) : X(v,1);
  int a = lower(k,e,X(v,0));
  int b = lower(k,e,rhs);
  if (a < 0 || b < 0) return -1;
  int op = v->op == SUC ? ADD : v->op;
  Instruction ins = { .source=v, .op=op, .a=a, .b=b };
  return append(k,e,ins);
}

static int lower_head(K *k, Entry *e, V v) {
  for (unsigned i = 0; i < e->count; ++i)
    if (e->code[i].source == v) return (int)i;
  if (k->diag.set) return -1;
  switch (v->op) {
    case ONE: case YES: case NO: case NUM: {
      Instruction ins = { .source=v, .op=NUM };
      return append(k,e,ins);
    }
    case SUC: case ADD: case MUL: case SUB: case EQN: case LE: case LT:
      return arithmetic(k,e,v);
    case BOOL_ELIM: return select_value(k,e,v);
    case FST: case SND:
      if (wh(k,X(v,0))->op == NAT_REC)
        return unsafe(k,"SAFETY_STEPS","projected fold has no small static bound");
      return unsafe(k,"SAFETY_REP","residual projection has no total lowering");
    case NAT_REC: return unsafe(k,"SAFETY_STEPS","iteration count has no small static bound");
    default: return unsafe(k,"SAFETY_REP","residual computation has no total lowering");
  }
}

static int lower(K *k, Entry *e, V v) {
  if (!enter(k)) return -1;
  int result = lower_head(k,e,wh(k,v));
  k->depth--;
  return k->diag.set ? -1 : result;
}

static int scalar(int op) { return op == BOOL || op == UNIT || op == NAT; }

static int entry(K *k, Program *program, Binding *b) {
  k->name = b->name;
  k->line = b->line;
  k->col = b->col;
  V ty = wh(k,b->item.ty);
  V args[MAX_ARGS];
  int kinds[MAX_ARGS];
  unsigned n = 0;
  while (ty->op == PI && spend(k)) {
    int kind = wh(k,X(ty,1))->op;
    if (!scalar(kind)) return !k->diag.set;
    V x = kind == UNIT ? A(ONE) : fresh(k,"input");
    if (n < MAX_ARGS) {
      args[n] = x;
      kinds[n] = kind;
    }
    ++n;
    ty = wh(k,inst(k,ty,x));
  }
  if (k->diag.set) return 0;
  if (!scalar(ty->op)) return 1;
  if (n > MAX_ARGS)
    return diag_fail(&k->diag,"SAFETY_ARITY",k->name,"more than %d inputs",MAX_ARGS);
  if (program->count >= MAX_ENTRIES)
    return diag_fail(&k->diag,"SAFETY_MEMORY",k->name,"more than %d entries",MAX_ENTRIES);
  Entry *e = arena_alloc(&k->arena,sizeof *e);
  if (!e) return diag_fail(&k->diag,"CHECK_MEMORY",k->name,"entry arena exhausted");
  e->name = b->name;
  e->line = b->line;
  e->col = b->col;
  e->arity = n;
  V body = b->item.val;
  for (unsigned i = 0; i < n; ++i) {
    Instruction input = { .source=args[i], .op=VAR };
    if (append(k,e,input) < 0) return 0;
    body = apply(k,wh(k,body),args[i]);
  }
  e->result = lower(k,e,body);
  if (e->result < 0) return 0;
  if (!certify(k,e,body,ty->op,args,kinds)) return 0;
  program->entry[program->count++] = e;
  return 1;
}

int admit(K *k, Program *program) {
  memset(program,0,sizeof *program);
  for (size_t i = 0; i < k->count; ++i)
    if (!entry(k,program,k->defs[i])) return 0;
  return encode(k,program);
}
