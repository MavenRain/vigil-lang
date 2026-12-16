/* Execute the admitted graph, never the source evaluator. */
#include <string.h>
#include "total/total.h"

static const char *kind(int op) {
  return op == NAT ? "nat" : op == BOOL ? "bool" : "unit";
}

static const char *operation(int op) {
  switch (op) {
    case VAR: return "input";
    case NUM: return "literal";
    case ADD: return "add";
    case MUL: return "multiply";
    case SUB: return "subtract";
    case LE: return "le";
    case LT: return "lt";
    case EQN: return "equal";
    case BOOL_ELIM: return "select";
    default: return "invalid";
  }
}

static int run_instruction(Instruction *op, Wide *v, unsigned i) {
  Wide x, y;
  if (op->op == NUM) {
    v[i] = op->high;
    return 1;
  }
  if ((unsigned)op->a >= i || (unsigned)op->b >= i) return 0;
  x = v[op->a];
  y = v[op->b];
  switch (op->op) {
    case ADD: return plus(&v[i],x,y);
    case MUL: return times(&v[i],x,y);
    case SUB: v[i] = minus_nat(x,y); break;
    case LE: v[i] = number(compare(x,y) <= 0); break;
    case LT: v[i] = number(compare(x,y) < 0); break;
    case EQN: v[i] = number(compare(x,y) == 0); break;
    case BOOL_ELIM:
      if ((unsigned)op->c >= i) return 0;
      v[i] = x.w[0] ? y : v[op->c];
      break;
    default: return 0;
  }
  return 1;
}

int evaluate(K *k, Program *p, const char *name, int nargs, char **args) {
  unsigned len = 0;
  while (len < sizeof k->diag.def && name[len]) ++len;
  if (!len || len == sizeof k->diag.def)
    return diag_fail(&k->diag,"EVAL_ENTRY",NULL,"entry name must contain 1 to 63 bytes");
  Entry *e = NULL;
  for (unsigned i = 0; i < p->count; ++i)
    if (!strncmp(p->entry[i]->name,name,64)) e = p->entry[i];
  if (!e) return diag_fail(&k->diag,"EVAL_ENTRY",name,"no scalar entry with this name");
  if ((unsigned)nargs != e->arity)
    return diag_fail(&k->diag,"EVAL_ARGS",name,"expected %u inputs",e->arity);
  Wide values[MAX_IR];
  for (unsigned i = 0; i < e->arity; ++i) {
    uint64_t x;
    if (!word_arg(args[i],&x) || compare(number(x),e->code[i].high) > 0)
      return diag_fail(&k->diag,"EVAL_ARGS",name,"input %u is not a valid %s word",
                       i+1,kind(e->code[i].kind));
    values[i] = number(x);
  }
  for (unsigned i = e->arity; i < e->count; ++i) {
    if (!run_instruction(&e->code[i],values,i) ||
        compare(values[i],e->code[i].high) > 0)
      return diag_fail(&k->diag,"CORE_BOUND",name,"inconsistent certificate at %u",i);
  }
  char text[80];
  decimal(values[e->result],text);
  return puts(text) >= 0 || diag_fail(&k->diag,"IO",name,"cannot write result");
}

static int describe_entry(Entry *e, int verbose, unsigned hidden) {
  char bound[80];
  decimal(e->code[e->result].high,bound);
  if (printf("func %s (",e->name) < 0) return 0;
  for (unsigned i = 0; i < e->arity-hidden; ++i)
    if (printf("%s%s",i ? ", " : "",kind(e->code[i].kind)) < 0) return 0;
  if (printf(") -> %s words=%u tag=%d max=%s decode=%u ir=%u host=%u wasm=%u stack=%u locals=%u bytes=%u\n",
             kind(e->code[e->result].kind),e->words,e->tagged,bound,21*e->arity,
             e->count,e->host_steps,e->ops,e->stack,e->locals,e->bytes) < 0) return 0;
  if (!verbose) return 1;
  for (unsigned i = 0; i < e->count; ++i) {
    Instruction *op = &e->code[i];
    decimal(op->high,bound);
    if (printf("  %u %s",i,operation(op->op)) < 0) return 0;
    if (op->op != VAR && op->op != NUM && printf(" %d %d",op->a,op->b) < 0)
      return 0;
    if (op->op == BOOL_ELIM && printf(" %d",op->c) < 0) return 0;
    if (printf(" max=%s\n",bound) < 0) return 0;
  }
  return printf("  return %d\n",e->result) >= 0;
}

int describe(K *k, Program *p, int verbose) {
  if (p->guarded &&
      printf("wasm32 bytes=%u memory=0 imports=1 exports=%u\n"
             "import vigil.guard (i64, i64, i64, i64) -> i64 calls=1\n",
             p->size,p->count) < 0)
    return diag_fail(&k->diag,"IO",NULL,"cannot write imports");
  for (unsigned i = 0; i < p->count; ++i)
    if (!describe_entry(p->entry[i],verbose,p->guarded))
      return diag_fail(&k->diag,"IO",p->entry[i]->name,"cannot write certificate");
  return 1;
}
