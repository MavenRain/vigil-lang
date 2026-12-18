/* Berlin opcode costs with a warm SHA-256 precompile. Count each
   instruction at emission. The only variable procedure cost is
   linear in its first immediate, the number of words or siblings. */
#include "verifier/code.h"

typedef struct { unsigned pc, stack; uint64_t fixed, factor; } Cost;
typedef struct {
  Code11 *g;
  V11Output *out;
  unsigned height, peak, arity, label[VP_NESTING], count[VP_NESTING];
  int dot;
  uint64_t before[VP_NESTING], gas, slope;
  Cost cost[FN_COUNT];
} EVM;

static void charge(EVM *e, uint64_t unit, unsigned count) {
  if (!count) return;
  if (unit > (UINT64_MAX-e->gas)/count) v11_error(e->g,"gas bound overflow");
  else e->gas += unit*count;
}

static void raw(EVM *e, unsigned byte) {
  if (e->g->failed) return;
  if (e->out->nevm >= V11_CODE || byte > 255) v11_error(e->g,"EIP-170 code limit");
  else e->out->evm[e->out->nevm++] = (unsigned char)byte;
}

static void stack(EVM *e, unsigned take, unsigned give) {
  if (e->g->failed) return;
  if (take > e->height || give > 1024-(e->height-take)) {
    v11_error(e->g,"EVM operand stack");
    return;
  }
  e->height = e->height-take+give;
  if (e->peak < e->height) e->peak = e->height;
}

static void instruction(EVM *e, unsigned code, unsigned take, unsigned give, unsigned gas) {
  stack(e,take,give);
  charge(e,gas,1);
  raw(e,code);
}

static void push(EVM *e, uint64_t word) {
  unsigned n = 1;
  for (uint64_t w = word; w > 255; w >>= 8) ++n;
  instruction(e,0x5f+n,0,1,3);
  while (n) raw(e,(unsigned)(word>>(8*--n)) & 255);
}

static unsigned forward(EVM *e) {
  instruction(e,0x61,0,1,3);
  unsigned pos = e->out->nevm;
  raw(e,0);
  raw(e,0);
  return pos;
}

static void resolve_label(EVM *e, unsigned pos) {
  if (e->g->failed) return;
  unsigned pc = e->out->nevm;
  if (pos >= pc || pc-pos < 2 || pc >= V11_CODE) {
    v11_error(e->g,"unresolved jump label");
    return;
  }
  e->out->evm[pos] = (unsigned char)(pc>>8);
  e->out->evm[pos+1] = (unsigned char)pc;
  instruction(e,0x5b,0,0,1);
}

static void dup_word(EVM *e, unsigned depth) {
  if (!depth || depth > 16) {
    v11_error(e->g,"inaccessible stack operand");
    return;
  }
  instruction(e,0x7f+depth,depth,depth+1,3);
}

static void binary(EVM *e, unsigned code) {
  instruction(e,code,2,1,code == 0x02 || code == 0x06 ? 5 : 3);
}

static void swap(EVM *e) { instruction(e,0x90,2,2,3); }
static void pop(EVM *e) { instruction(e,0x50,1,0,2); }
static void mload(EVM *e) { instruction(e,0x51,1,1,3); }
static void mstore(EVM *e) { instruction(e,0x52,2,0,3); }
static void limit(EVM *e, unsigned mask) { push(e,mask); binary(e,0x16); }

static void little(EVM *e) {
  /* Reverse four of the big-endian bytes of the top word. */
  for (unsigned i = 0; i < 4; ++i) {
    if (i == 3) swap(e);
    else dup_word(e,i ? 2 : 1);
    push(e,i);
    binary(e,0x1a);
    if (i) {
      push(e,i*8);
      binary(e,0x1b);
      binary(e,0x17);
    }
  }
}

static void finish_word(EVM *e) {
  push(e,0);
  mstore(e);
  push(e,32);
  push(e,0);
  instruction(e,0xf3,2,0,0);
}

static void digest(EVM *e, unsigned size, int sha) {
  unsigned words = (size+31)/32;
  if (sha) {
    push(e,32);
    push(e,VP_HASH);
    push(e,size);
    push(e,VP_BUFFER);
    push(e,2);
    push(e,256);
    instruction(e,0xfa,6,1,100+60+12*words);
    instruction(e,0x3d,0,1,2);
    push(e,32);
    binary(e,0x14);
    binary(e,0x16);
    push(e,ADDRESS(VP_OK));
    mload(e);
    binary(e,0x16);
    push(e,ADDRESS(VP_OK));
    mstore(e);
  } else {
    push(e,size);
    push(e,VP_BUFFER);
    instruction(e,0x20,2,1,30+6*words);
    push(e,VP_HASH);
    mstore(e);
  }
}

static void call(EVM *e, const Step11 *s) {
  Cost target = e->cost[s->arg];
  unsigned base = e->height, arity = e->g->proc[s->arg].arity;
  unsigned ret = forward(e);
  for (unsigned i = 0; i < arity; ++i) push(e,s->data[i]);
  push(e,target.pc);
  instruction(e,0x56,1,0,8);
  if (target.stack > 1024-base) v11_error(e->g,"EVM call stack");
  else if (base+target.stack > e->peak) e->peak = base+target.stack;
  charge(e,target.fixed,1);
  charge(e,target.factor,s->data[0]);
  stack(e,arity+1,0);
  resolve_label(e,ret);
}

static void enter_loop(EVM *e, const Step11 *s) {
  unsigned i = s->nested;
  if (i >= VP_NESTING) {
    v11_error(e->g,"loop nesting");
    return;
  }
  if (s->arg) push(e,s->arg);
  else dup_word(e,e->arity+i);
  e->label[i] = e->out->nevm;
  e->before[i] = e->gas;
  e->count[i] = s->arg;
  instruction(e,0x5b,0,0,1);
}

static void leave_loop(EVM *e, const Step11 *s) {
  if (!s->nested || s->nested > VP_NESTING) {
    v11_error(e->g,"loop mismatch");
    return;
  }
  unsigned i = s->nested-1;
  push(e,1);
  swap(e);
  binary(e,0x03);
  dup_word(e,1);
  push(e,e->label[i]);
  instruction(e,0x57,2,0,10);
  uint64_t one = e->gas-e->before[i];
  if (e->count[i]) charge(e,one,e->count[i]-1);
  else {
    if (i || e->slope) v11_error(e->g,"nested variable loop");
    e->slope = one;
    e->gas = e->before[i];
  }
  pop(e);
}

static void operation(EVM *e, const Step11 *s) {
  unsigned a = s->arg;
  switch (s->op) {
    case VP_CONST: push(e,s->number); break;
    case VP_DUP: dup_word(e,1); break;
    case VP_GET: push(e,ADDRESS(a)); mload(e); break;
    case VP_SET: push(e,ADDRESS(a)); mstore(e); break;
    case VP_PARAM: dup_word(e,e->arity-a+s->height+s->nested); break;
    case VP_EXT_GET: case VP_EXT_SET:
      /* The only callers pass checked, aligned constant addresses. */
      if (e->dot && s->op == VP_EXT_SET) {
        push(e,PRIME); swap(e); binary(e,0x06);
      }
      dup_word(e,3-a/4+s->height);
      if (a%4) { push(e,32*(a%4)); binary(e,0x01); }
      if (s->op == VP_EXT_GET) mload(e);
      else mstore(e);
      break;
    case VP_LOAD: limit(e,VP_MASK); mload(e); break;
    case VP_STORE: swap(e); limit(e,VP_MASK); mstore(e); break;
    case VP_SEEN: case VP_MARK:
      limit(e,e->g->spec->protocol.length/2-1);
      push(e,VP_VISITED);
      binary(e,0x01);
      if (s->op == VP_SEEN) { mload(e); push(e,0); binary(e,0x1a); }
      else { push(e,1); swap(e); instruction(e,0x53,2,0,3); }
      break;
    case VP_ADD: binary(e,0x01); break;
    case VP_MUL: binary(e,0x02); break;
    case VP_SUB: swap(e); binary(e,0x03); break;
    case VP_LT: swap(e); binary(e,0x10); break;
    case VP_EQ: binary(e,0x14); break;
    case VP_NOT: instruction(e,0x15,1,1,3); break;
    case VP_AND: binary(e,0x16); break;
    case VP_OR: binary(e,0x17); break;
    case VP_XOR: binary(e,0x18); break;
    case VP_SHL: binary(e,0x1b); break;
    case VP_SHR: binary(e,0x1c); break;
    case VP_FADD: case VP_FMUL:
      /* Extension products have four terms per coordinate, each
         below 31 * PRIME^2. Even on rejected inputs the unreduced
         sum fits in 69 bits. Reduce once at the coordinate store. */
      if (e->dot) {
        binary(e,s->op == VP_FADD ? 0x01 : 0x02);
        break;
      }
      push(e,PRIME);
      instruction(e,0x91,3,3,3);
      instruction(e,s->op == VP_FADD ? 0x08 : 0x09,3,1,8);
      break;
    case VP_FSUB:
      swap(e); push(e,PRIME); binary(e,0x01); binary(e,0x03);
      push(e,PRIME); swap(e); binary(e,0x06);
      break;
    case VP_REDUCE: push(e,PRIME); swap(e); binary(e,0x06); break;
    case VP_FRAME64:
      push(e,a); instruction(e,0x35,1,1,3); push(e,192); binary(e,0x1c);
      break;
    case VP_INPUT32:
      limit(e,VP_INPUT_MASK); instruction(e,0x35,1,1,3); little(e);
      break;
    case VP_MEMORY32: limit(e,VP_MASK); mload(e); little(e); break;
    case VP_PUT32:
      for (unsigned j = 0; j < 4; ++j) {
        if (j) { push(e,8); binary(e,0x1c); }
        if (j < 3) dup_word(e,1);
        push(e,a+j);
        instruction(e,0x53,2,0,3);
      }
      break;
    case VP_DIGEST:
      instruction(e,0x7f,0,1,3);
      for (unsigned i = 0; i < 32; ++i) raw(e,s->hash.b[i]);
      push(e,a); mstore(e);
      break;
    case VP_SAME:
      limit(e,VP_MASK); mload(e); swap(e); limit(e,VP_MASK); mload(e); binary(e,0x14);
      break;
    case VP_COPY:
      limit(e,VP_MASK); mload(e); swap(e); limit(e,VP_MASK); mstore(e);
      break;
    case VP_READ:
      if (a == 32) {
        limit(e,VP_INPUT_MASK); instruction(e,0x35,1,1,3);
        swap(e); limit(e,VP_MASK); mstore(e);
        break;
      }
      limit(e,VP_INPUT_MASK); swap(e); limit(e,VP_MASK);
      swap(e); push(e,a); instruction(e,0x91,3,3,3);
      instruction(e,0x37,3,0,3+3*((a+31)/32));
      break;
    case VP_SHA: case VP_KECCAK: digest(e,a,s->op == VP_SHA); break;
    case VP_CALL: call(e,s); break;
    case VP_LOOP: enter_loop(e,s); break;
    case VP_END: leave_loop(e,s); break;
    case VP_RETURN: finish_word(e); break;
    default: v11_error(e->g,"unknown EVM operation");
  }
}

static void translate(EVM *e, const Block11 *p) {
  e->arity = p->arity;
  for (unsigned i = p->start; i < p->end && !e->g->failed; ++i) {
    Step11 *s = &e->g->step[i];
    if (s->op == VP_CONST && i+1 < p->end && e->g->step[i+1].op == VP_PUT32 &&
        (e->g->step[i+1].arg == VP_BUFFER || e->g->step[i+1].arg >= VP_BUFFER+40)) {
      uint32_t n = (uint32_t)s->number;
      push(e,(n>>24)|((n>>8)&0xff00u)|((n<<8)&0xff0000u)|(n<<24));
      push(e,e->g->step[++i].arg-28);
      mstore(e);
    } else operation(e,s);
  }
}

static void procedure(EVM *e, unsigned i) {
  Block11 *p = &e->g->proc[i];
  Cost *c = &e->cost[i];
  c->pc = e->out->nevm;
  e->gas = e->slope = 0;
  e->height = e->peak = 1+p->arity;
  instruction(e,0x5b,0,0,1);
  e->dot = i == FN_XMUL;
  translate(e,p);
  e->dot = 0;
  for (unsigned j = 0; j < p->arity; ++j) pop(e);
  instruction(e,0x56,1,0,8);
  if (e->height) v11_error(e->g,"unbalanced EVM return");
  c->stack = e->peak;
  c->fixed = e->gas;
  c->factor = e->slope;
}

int v11_evm(Code11 *g) {
  EVM e = {0};
  e.g = g;
  e.out = g->output;
  instruction(&e,0x36,0,1,2); /* CALLDATASIZE */
  push(&e,g->spec->size);
  binary(&e,0x14);
  instruction(&e,0x46,0,1,2); /* CHAINID */
  push(&e,11155111);
  binary(&e,0x14);
  instruction(&e,0x46,0,1,2);
  push(&e,2017);
  binary(&e,0x14);
  binary(&e,0x17);
  binary(&e,0x16);
  unsigned start = forward(&e);
  instruction(&e,0x57,2,0,10);
  uint64_t guard = e.gas;
  push(&e,0);
  finish_word(&e);
  e.out->reject = e.gas+3;
  unsigned peak = e.peak;
  for (unsigned i = 0; i < FN_MAIN && !g->failed; ++i)
    if (g->proc[i].present) procedure(&e,i);
  e.height = 0;
  e.peak = peak;
  e.gas = guard;
  e.slope = 0;
  resolve_label(&e,start);
  /* Pre-expand once, including a full word at the last byte of
     the seen table. No input-dependent memory charge remains. */
  unsigned bytes = g->spec->light ? ADDRESS(2*MAX_IR+1) :
                   VP_VISITED+g->spec->protocol.length/2+128;
  uint64_t words = (bytes+31)/32;
  push(&e,bytes-32);
  mload(&e);
  pop(&e);
  charge(&e,3*words+words*words/512,1);
  translate(&e,&g->proc[FN_MAIN]);
  if (e.height || e.slope || e.gas > UINT32_MAX || e.cost[FN_QUERY].factor ||
      e.cost[FN_QUERY].fixed > e.gas/QUERIES) {
    v11_error(g,"invalid EVM resource bound");
    return 0;
  }
  /* The fixed part includes memory, the transcript and the loop
     overhead. A query includes every callee and the return jump. */
  e.out->query = e.cost[FN_QUERY].fixed;
  e.out->fixed = e.gas-QUERIES*e.out->query;
  e.out->memory = bytes;
  e.out->stack = e.peak;
  e.out->gas = e.gas;
  return !g->failed;
}
