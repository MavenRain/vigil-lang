/* Straight-line Wasm. A single encoder measures the actual instruction
   stream while checking each local access and each stack transition. */
#include <string.h>
#include "total/total.h"

enum {
  W_I64 = 0x7e, W_I32 = 0x7f, W_CALL = 0x10, W_GET = 0x20, W_SET = 0x21, W_CONST = 0x42,
  W_EQZ = 0x50, W_EQ = 0x51, W_LT = 0x54, W_LE = 0x58, W_EXT = 0xad,
  W_ADD = 0x7c, W_SUB = 0x7d, W_MUL = 0x7e, W_AND = 0x83, W_OR = 0x84,
  W_SHL = 0x86, W_SHR = 0x88, W_SELECT = 0x1b, W_END = 0x0b
};

typedef struct {
  K *k;
  Program *p;
  Entry *e;
  unsigned carry, temp, valid, top, calls, params, limit;
  int stack[MAX_STACK];
} Writer;

static int error(Writer *w, const char *code, const char *msg) {
  fail(w->k,code,msg);
  return 0;
}

static int byte(Writer *w, unsigned x) {
  if (w->p->size >= w->limit) return error(w,"SAFETY_MEMORY","module exceeds byte bound");
  if (w->p->module) w->p->module[w->p->size] = (unsigned char)x;
  ++w->p->size;
  return 1;
}

static int uleb(Writer *w, unsigned x) {
  while (x >= 128) {
    if (!byte(w,128u | (x & 127u))) return 0;
    x >>= 7;
  }
  return byte(w,x);
}

/* Patch the length of a section or function using a legal padded u32. */
static int start(Writer *w, unsigned *offset) {
  *offset = w->p->size;
  for (int i = 0; i < 5; ++i) if (!byte(w,0)) return 0;
  return 1;
}

static int finish(Writer *w, unsigned offset) {
  if (offset > w->p->size || w->p->size-offset < 5)
    return error(w,"SAFETY_MEMORY","missing section prefix");
  unsigned n = w->p->size-offset-5;
  if (!w->p->module) return 1;
  for (int i = 0; i < 5; ++i) {
    w->p->module[offset+i] = (unsigned char)((n & 127u) | (i == 4 ? 0u : 128u));
    n >>= 7;
  }
  return 1;
}

static int emit(Writer *w, int op) {
  int take = 0, out = W_I64, first = W_I64;
  if (++w->e->ops > MAX_OPS)
    return error(w,"SAFETY_STEPS","more than 131072 Wasm instructions");
  switch (op) {
    case W_GET: case W_CONST: break;
    case W_CALL:
      if (!w->p->guarded || w->calls || w->top != GUARD_ARGS)
        return error(w,"SAFETY_CALL","invalid guard call");
      ++w->calls;
      take = GUARD_ARGS;
      break;
    case W_SET: take = 1; out = 0; break;
    case W_EQZ: take = 1; out = W_I32; break;
    case W_EQ: case W_LT: case W_LE: take = 2; out = W_I32; break;
    case W_EXT: take = 1; first = W_I32; break;
    case W_SELECT: take = 3; first = W_I32; break;
    case W_ADD: case W_MUL: case W_SUB: case W_SHL: case W_SHR:
    case W_OR: case W_AND: take = 2; break;
    case W_END: out = 0; break;
    default: return error(w,"SAFETY_OPCODE","instruction outside the total fragment");
  }
  for (int i = 0; i < take; ++i) {
    if (w->top == 0 || w->stack[--w->top] != (i == 0 ? first : W_I64))
      return error(w,"SAFETY_STACK","invalid operand stack");
  }
  if (out) {
    if (w->top >= MAX_STACK) return error(w,"SAFETY_STACK","operand stack too large");
    w->stack[w->top++] = out;
    if (w->top > w->e->stack) w->e->stack = w->top;
  }
  return byte(w,(unsigned)op);
}

static int literal(Writer *w, uint32_t n) {
  if (!emit(w,W_CONST)) return 0;
  /* Signed LEB of a nonnegative i64 with at most 32 significant bits. */
  while (n >= 64) {
    if (!byte(w,128u | (n & 127u))) return 0;
    n >>= 7;
  }
  return byte(w,n);
}

static int local(Writer *w, int op, unsigned i) {
  if (i >= w->e->locals || (op == W_SET && i < w->params))
    return error(w,"SAFETY_MEMORY","invalid local access");
  return emit(w,op) && uleb(w,i);
}

static int get(Writer *w, unsigned i) { return local(w,W_GET,i); }
static int set(Writer *w, unsigned i) { return local(w,W_SET,i); }

static unsigned digit(Writer *w, unsigned v, unsigned j) {
  return w->e->arity + v*LIMBS + j;
}

static int low(Writer *w) {
  return literal(w,UINT32_MAX) && emit(w,W_AND);
}

/* Bool or Unit arguments add a validity word. Decode even malformed
   arguments to bounded digits and zero the rejected payload. */
static int decode(Writer *w, unsigned i, int type) {
  unsigned x = digit(w,i,0);
  if (type != NAT) {
    unsigned limit = type == BOOL ? 1u : 0u;
    return get(w,w->valid) && get(w,i) && literal(w,limit) && emit(w,W_LE) &&
           emit(w,W_EXT) && emit(w,W_AND) && set(w,w->valid) &&
           get(w,i) && literal(w,limit) && emit(w,W_AND) && set(w,x);
  }
  return get(w,i) && low(w) && set(w,x) &&
         get(w,i) && literal(w,32) && emit(w,W_SHR) && set(w,x+1);
}

static int sum(Writer *w, unsigned out, unsigned a, unsigned b, int sub) {
  int op = sub ? W_SUB : W_ADD;
  if (!literal(w,0) || !set(w,w->carry)) return 0;
  for (unsigned j = 0; j < LIMBS; ++j) {
    if (!get(w,a+j) || !get(w,b+j) || !emit(w,op) || !get(w,w->carry) ||
        !emit(w,op) || !set(w,w->temp) ||
        !get(w,w->temp) || !low(w) || !set(w,out+j) ||
        !get(w,w->temp) || !literal(w,sub ? 63 : 32) ||
        !emit(w,W_SHR) || !set(w,w->carry)) return 0;
  }
  if (sub) {
    /* A final borrow means truncated subtraction gives zero. */
    for (unsigned j = 0; j < LIMBS; ++j) {
      if (!get(w,out+j) || !literal(w,0) || !get(w,w->carry) ||
          !emit(w,W_EQZ) || !emit(w,W_SELECT) || !set(w,out+j)) return 0;
    }
  }
  return 1;
}

static int product(Writer *w, unsigned out, unsigned a, unsigned b) {
  /* Each output owns fresh, zero-initialized locals. The product bound
     proves that no digit or carry survives beyond the last column. */
  for (unsigned i = 0; i < LIMBS; ++i) {
    if (!literal(w,0) || !set(w,w->carry)) return 0;
    for (unsigned j = 0; j < LIMBS-i; ++j) {
      if (!get(w,a+i) || !get(w,b+j) || !emit(w,W_MUL) ||
          !get(w,out+i+j) || !emit(w,W_ADD) || !get(w,w->carry) ||
          !emit(w,W_ADD) || !set(w,w->temp) ||
          !get(w,w->temp) || !low(w) || !set(w,out+i+j) ||
          !get(w,w->temp) || !literal(w,32) || !emit(w,W_SHR) ||
          !set(w,w->carry)) return 0;
    }
  }
  return 1;
}

static int order(Writer *w, unsigned out, unsigned a, unsigned b, int op) {
  if (!literal(w,op != LT) || !set(w,out)) return 0;
  for (unsigned j = 0; j < LIMBS; ++j) {
    if (!get(w,out)) return 0;
    if (op == EQN) {
      if (!get(w,a+j) || !get(w,b+j) || !emit(w,W_EQ) ||
          !emit(w,W_EXT) || !emit(w,W_AND)) return 0;
    } else {
      if (!get(w,a+j) || !get(w,b+j) || !emit(w,W_LT) || !emit(w,W_EXT) ||
          !get(w,a+j) || !get(w,b+j) || !emit(w,W_EQ) || !emit(w,W_SELECT))
        return 0;
    }
    if (!set(w,out)) return 0;
  }
  return 1;
}

static int instruction(Writer *w, unsigned i) {
  Instruction *node = &w->e->code[i];
  unsigned out = digit(w,i,0);
  if (node->op == VAR) {
    if (i >= w->e->arity) return error(w,"SAFETY_ARITY","input outside parameter list");
    return decode(w,i,node->kind);
  }
  if (node->op == NUM) {
    for (unsigned j = 0; j < LIMBS; ++j)
      if (node->high.w[j] && (!literal(w,node->high.w[j]) || !set(w,out+j))) return 0;
    return 1;
  }
  if ((unsigned)node->a >= i || (unsigned)node->b >= i ||
      (node->op == BOOL_ELIM && (unsigned)node->c >= i))
    return error(w,"SAFETY_MEMORY","use before definition");
  unsigned a = digit(w,(unsigned)node->a,0), b = digit(w,(unsigned)node->b,0);
  switch (node->op) {
    case ADD: case SUB: return sum(w,out,a,b,node->op == SUB);
    case MUL: return product(w,out,a,b);
    case EQN: case LT: case LE: return order(w,out,a,b,node->op);
    case BOOL_ELIM:
      for (unsigned j = 0; j < LIMBS; ++j) {
        if (!get(w,digit(w,(unsigned)node->c,j)) || !get(w,b+j) ||
            !get(w,a) || !emit(w,W_EQZ) || !emit(w,W_SELECT) || !set(w,out+j)) return 0;
      }
      return 1;
    default: return error(w,"SAFETY_OPCODE","invalid IR instruction");
  }
}

static int output(Writer *w) {
  Entry *e = w->e;
  if ((unsigned)e->result >= e->count || !e->words || e->words > LIMBS/2)
    return error(w,"SAFETY_MEMORY","invalid result layout");
  if (e->tagged && !get(w,w->valid)) return 0;
  for (unsigned i = 0; i < e->words; ++i) {
    unsigned x = digit(w,(unsigned)e->result,i*2);
    if (e->tagged && !literal(w,0)) return 0;
    if (!get(w,x) || !get(w,x+1) || !literal(w,32) || !emit(w,W_SHL) ||
        !emit(w,W_OR)) return 0;
    if (e->tagged && (!get(w,w->valid) || !emit(w,W_EQZ) || !emit(w,W_SELECT))) return 0;
  }
  if (w->top != e->words+(unsigned)e->tagged)
    return error(w,"SAFETY_STACK","result arity mismatch");
  for (unsigned i = 0; i < w->top; ++i)
    if (w->stack[i] != W_I64) return error(w,"SAFETY_STACK","expected i64 result");
  return emit(w,W_END);
}

/* The only call is a direct call to import zero. The returned word
   fills exactly the local assigned to the last source parameter. */
static int guard(Writer *w, unsigned role) {
  if (role == 0 || role > ROLE_COUNT || !w->params ||
      (role == VALIDATOR_ROLE && w->params <= 11))
    return error(w,"SAFETY_CALL","guard arguments exceed entry");
  if (!literal(w,role) || !get(w,0)) return 0;
  if (role == VALIDATOR_ROLE) {
    if (!get(w,10) || !get(w,11)) return 0;
  } else if (!literal(w,0) || !literal(w,0)) return 0;
  return emit(w,W_CALL) && uleb(w,0) && set(w,w->params);
}

static int function(Writer *w, Entry *e, unsigned role) {
  unsigned offset;
  w->k->name = e->name;
  w->k->line = e->line;
  w->k->col = e->col;
  w->e = e;
  w->top = 0;
  w->calls = 0;
  w->params = e->arity-w->p->guarded;
  e->ops = e->stack = 0;
  w->carry = e->arity + e->count*LIMBS;
  w->temp = w->carry+1;
  w->valid = w->temp+1;
  e->locals = w->valid+1;
  if (e->locals > MAX_LOCALS) return error(w,"SAFETY_MEMORY","more than 4096 Wasm locals");
  if (!start(w,&offset) || !uleb(w,1) || !uleb(w,e->locals-w->params) ||
      !byte(w,W_I64)) return 0;
  if (w->p->guarded && !guard(w,role)) return 0;
  if (w->top || w->calls != w->p->guarded)
    return error(w,"SAFETY_CALL","invalid guard result");
  if (e->tagged && (!literal(w,1) || !set(w,w->valid))) return 0;
  for (unsigned i = 0; i < e->count; ++i) {
    if (!instruction(w,i)) return 0;
    if (w->top) return error(w,"SAFETY_STACK","instruction leaked an operand");
  }
  if (!output(w) || !finish(w,offset)) return 0;
  e->bytes = w->p->size-offset-5;
  if (e->bytes > MAX_BODY) return error(w,"SAFETY_MEMORY","function exceeds 1 MiB");
  return 1;
}

static int words(Writer *w, unsigned n) {
  if (!uleb(w,n)) return 0;
  for (unsigned i = 0; i < n; ++i) if (!byte(w,W_I64)) return 0;
  return 1;
}

static int name_bytes(Writer *w, const char *name) {
  unsigned n = (unsigned)strlen(name);
  if (!uleb(w,n)) return 0;
  for (unsigned i = 0; i < n; ++i) if (!byte(w,(unsigned char)name[i])) return 0;
  return 1;
}

static int imports(Writer *w) {
  unsigned offset;
  if (!w->p->guarded) return 1;
  return byte(w,2) && start(w,&offset) && uleb(w,1) &&
         name_bytes(w,"vigil") && name_bytes(w,"guard") &&
         byte(w,0) && uleb(w,w->p->count) && finish(w,offset);
}

static int section(Writer *w, unsigned tag) {
  unsigned offset;
  unsigned extra = tag == 1 ? w->p->guarded : 0;
  if (!byte(w,tag) || !start(w,&offset) || !uleb(w,w->p->count+extra)) return 0;
  for (unsigned i = 0; i < w->p->count; ++i) {
    Entry *e = w->p->entry[i];
    if (tag == 1) {
      if (e->arity < w->p->guarded)
        return error(w,"SAFETY_CALL","missing veto input");
      if (!byte(w,0x60) || !words(w,e->arity-w->p->guarded) ||
          !words(w,e->words+(unsigned)e->tagged)) return 0;
    } else if (tag == 3) {
      if (!uleb(w,i)) return 0;
    } else if (tag == 7) {
      if (!name_bytes(w,e->name) || !byte(w,0) || !uleb(w,i+w->p->guarded)) return 0;
    } else if (!function(w,e,i+1)) return 0;
  }
  if (extra && (!byte(w,0x60) || !words(w,GUARD_ARGS) || !words(w,1))) return 0;
  return finish(w,offset);
}

static int write_module(K *k, Program *p, unsigned limit) {
  const unsigned char magic[] = {0,97,115,109,1,0,0,0};
  Writer w = { .k=k, .p=p, .limit=limit };
  p->size = 0;
  for (size_t i = 0; i < sizeof magic; ++i) if (!byte(&w,magic[i])) return 0;
  return section(&w,1) && imports(&w) && section(&w,3) &&
         section(&w,7) && section(&w,10);
}

/* Run the same checks with a counting sink. Reserve exactly the
   measured bytes in the checker arena, also on an audit retry. */
int encode(K *k, Program *p) {
  p->module = NULL;
  if (!write_module(k,p,MAX_MODULE)) return 0;
  unsigned n = p->size;
  p->module = arena_alloc(&k->arena,n);
  if (!p->module) return diag_fail(&k->diag,"CHECK_MEMORY",k->name,"module arena exhausted");
  if (!write_module(k,p,n)) return 0;
  return p->size == n || diag_fail(&k->diag,"SAFETY_MEMORY",k->name,"module size changed");
}

int save_wasm(K *k, Program *p, const char *path) {
  FILE *file = fopen(path,"wb");
  if (!file) return diag_fail(&k->diag,"IO",NULL,"cannot open %s",path);
  int ok = fwrite(p->module,1,p->size,file) == p->size;
  if (fclose(file) || !ok) return diag_fail(&k->diag,"IO",NULL,"cannot write %s",path);
  return 1;
}
