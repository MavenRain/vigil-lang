/* Standalone wasm32. All addresses are within the fixed memory.
   Host writes to scratch are cleared before a call can use them. */
#include "verifier/wasm.h"

void w_byte(Wasm11 *m, unsigned b) {
  if (m->code->failed) return;
  if (m->n >= V11_WASM || b > 255) v11_error(m->code,"Wasm module limit");
  else m->data[m->n++] = (unsigned char)b;
}

void w_unsigned(Wasm11 *m, unsigned n) {
  do {
    unsigned b = n & 127;
    n >>= 7;
    w_byte(m,n ? b|128 : b);
  } while (n);
}

/* Sign extension by unsigned shifts also handles the high bit set. */
static void signed_bits(Wasm11 *m, uint64_t n) {
  for (unsigned i = 0; i < 10; ++i) {
    unsigned b = (unsigned)n & 127;
    uint64_t more = (n>>7) | ((n>>63) ? UINT64_MAX<<57 : 0);
    if ((!more && !(b & 64)) || (more == UINT64_MAX && (b & 64))) {
      w_byte(m,b);
      return;
    }
    w_byte(m,b|128);
    n = more;
  }
  v11_error(m->code,"Wasm signed immediate");
}

void w_i32(Wasm11 *m, uint32_t n) {
  w_byte(m,0x41);
  signed_bits(m,(n>>31) ? ((UINT64_MAX<<32)|n) : n);
}

void w_i64(Wasm11 *m, uint64_t n) {
  w_byte(m,0x42);
  signed_bits(m,n);
}

void w_imm(Wasm11 *m, unsigned code, unsigned n) {
  w_byte(m,code);
  w_unsigned(m,n);
}

void w_memory(Wasm11 *m, unsigned code, unsigned offset) {
  w_byte(m,code);
  w_byte(m,0);
  w_unsigned(m,offset);
}

static unsigned reserve_size(Wasm11 *m) {
  unsigned pos = m->n;
  for (unsigned i = 0; i < 5; ++i) w_byte(m,0);
  return pos;
}

static void close_size(Wasm11 *m, unsigned pos) {
  if (m->code->failed) return;
  if (m->n < pos+5) {
    v11_error(m->code,"invalid Wasm section");
    return;
  }
  unsigned len = m->n-pos-5;
  m->n = pos;
  w_unsigned(m,len);
  memmove(m->data+m->n,m->data+pos+5,len);
  m->n += len;
}

static void name(Wasm11 *m, const char *s) {
  w_unsigned(m,(unsigned)strlen(s));
  while (*s) w_byte(m,(unsigned char)*s++);
}

static void sections(Wasm11 *m, int proof, unsigned nf) {
  static const unsigned char magic[8] = {0,97,115,109,1,0,0,0};
  for (unsigned i = 0; i < 8; ++i) w_byte(m,magic[i]);
  w_byte(m,1);
  unsigned pos = reserve_size(m);
  w_byte(m,6);
  for (unsigned arity = 0; arity <= 3; ++arity) {
    w_byte(m,0x60); w_byte(m,arity);
    for (unsigned j = 0; j < arity; ++j) w_byte(m,W_I64);
    w_byte(m,0);
  }
  w_byte(m,0x60); w_byte(m,2); w_byte(m,W_I64); w_byte(m,W_I32);
  w_byte(m,1); w_byte(m,W_I64);
  w_byte(m,0x60); w_byte(m,1); w_byte(m,W_I32); w_byte(m,0);
  close_size(m,pos);
  w_byte(m,3);
  pos = reserve_size(m);
  w_unsigned(m,nf);
  if (proof) { w_byte(m,5); w_byte(m,5); }
  for (unsigned i = 0; i < FN_COUNT; ++i)
    if (m->code->proc[i].present) w_byte(m,i == FN_MAIN ? 4 : m->code->proc[i].arity);
  close_size(m,pos);
  w_byte(m,5);
  pos = reserve_size(m);
  w_byte(m,1); w_byte(m,1);
  w_unsigned(m,VP_PAGES); w_unsigned(m,VP_PAGES);
  close_size(m,pos);
  w_byte(m,7);
  pos = reserve_size(m);
  w_byte(m,2);
  name(m,"memory"); w_byte(m,2); w_byte(m,0);
  name(m,"verify"); w_byte(m,0); w_unsigned(m,m->func[FN_MAIN]);
  close_size(m,pos);
}

static void addr(Wasm11 *m, unsigned mask) {
  w_byte(m,0xa7);
  w_i32(m,mask);
  w_byte(m,0x71);
}

static void guard(Wasm11 *m) {
  const V11Spec *s = m->code->spec;
  wget11(m,1); w_i32(m,s->size); w_byte(m,0x47);
  wget11(m,0); w_i64(m,11155111); w_byte(m,0x52);
  wget11(m,0); w_i64(m,2017); w_byte(m,0x52);
  w_byte(m,0x71); w_byte(m,0x72);
  w_byte(m,0x04); w_byte(m,0x40);
  w_i64(m,0); w_byte(m,0x0f); w_byte(m,0x0b);
  w_i32(m,0); w_i32(m,0);
  w_i32(m,VP_VISITED+s->protocol.length/2+128); w_fill(m);
  if (!s->light) {
    const uint64_t *rc = keccak_rounds();
    for (unsigned i = 0; i < 24; ++i) {
      w_i32(m,W_TABLE+8*i); w_i64(m,rc[i]); w_memory(m,0x37,0);
    }
  }
}

static void same_hash(Wasm11 *m) {
  wset11(m,m->temp);
  wset11(m,m->temp+1);
  for (unsigned i = 0; i < 4; ++i) {
    wget11(m,m->temp); addr(m,VP_MASK); w_memory(m,0x29,8*i);
    wget11(m,m->temp+1); addr(m,VP_MASK); w_memory(m,0x29,8*i);
    w_byte(m,0x51);
    if (i) w_byte(m,0x71);
  }
  w_byte(m,0xad);
}

static void load_big(Wasm11 *m, unsigned address) {
  for (unsigned i = 0; i < 8; ++i) {
    if (i) { w_i64(m,8); w_byte(m,0x86); }
    w_i32(m,address+i); w_memory(m,0x31,0);
    if (i) w_byte(m,0x84);
  }
}

static void step(Wasm11 *m, const Step11 *s) {
  unsigned a = s->arg, temp = m->temp;
  switch (s->op) {
    case VP_CONST: w_i64(m,s->number); break;
    case VP_DUP:
      w_imm(m,0x22,temp); wget11(m,temp);
      break;
    case VP_GET: w_i32(m,ADDRESS(a)); w_memory(m,0x29,0); break;
    case VP_SET:
      wset11(m,temp); w_i32(m,ADDRESS(a)); wget11(m,temp); w_memory(m,0x37,0);
      break;
    case VP_PARAM: wget11(m,a); break;
    case VP_EXT_GET:
      wget11(m,a/4); addr(m,VP_MASK); w_memory(m,0x29,32*(a%4));
      break;
    case VP_EXT_SET:
      wset11(m,temp); wget11(m,0); addr(m,VP_MASK);
      wget11(m,temp); w_memory(m,0x37,32*a);
      break;
    case VP_LOAD: addr(m,VP_MASK); w_memory(m,0x29,0); break;
    case VP_STORE:
      wset11(m,temp); addr(m,VP_MASK); wget11(m,temp); w_memory(m,0x37,0);
      break;
    case VP_SEEN: case VP_MARK:
      addr(m,m->code->spec->protocol.length/2-1);
      if (s->op == VP_SEEN) w_memory(m,0x31,VP_VISITED);
      else { w_i32(m,1); w_memory(m,0x3a,VP_VISITED); }
      break;
    case VP_ADD: w_byte(m,0x7c); break;
    case VP_SUB: w_byte(m,0x7d); break;
    case VP_MUL: w_byte(m,0x7e); break;
    case VP_EQ: w_byte(m,0x51); w_byte(m,0xad); break;
    case VP_LT: w_byte(m,0x54); w_byte(m,0xad); break;
    case VP_NOT: w_byte(m,0x50); w_byte(m,0xad); break;
    case VP_AND: w_byte(m,0x83); break;
    case VP_OR: w_byte(m,0x84); break;
    case VP_XOR: w_byte(m,0x85); break;
    case VP_SHL: w_byte(m,0x86); break;
    case VP_SHR: w_byte(m,0x88); break;
    case VP_FSUB: case VP_FADD: case VP_FMUL: case VP_REDUCE:
      if (s->op == VP_FSUB) { w_byte(m,0x7d); w_i64(m,PRIME); w_byte(m,0x7c); }
      if (s->op == VP_FADD) w_byte(m,0x7c);
      if (s->op == VP_FMUL) w_byte(m,0x7e);
      w_i64(m,PRIME); w_byte(m,0x82);
      break;
    case VP_FRAME64: load_big(m,V11_INPUT+a); break;
    case VP_INPUT32: addr(m,VP_INPUT_MASK); w_memory(m,0x35,V11_INPUT); break;
    case VP_MEMORY32: addr(m,VP_MASK); w_memory(m,0x35,0); break;
    case VP_PUT32:
      wset11(m,temp); w_i32(m,a); wget11(m,temp); w_memory(m,0x3e,0);
      break;
    case VP_DIGEST:
      for (unsigned i = 0; i < 32; i += 4) {
        w_i32(m,a+i); w_i32(m,unpack32(s->hash.b+i)); w_memory(m,0x36,0);
      }
      break;
    case VP_SAME: same_hash(m); break;
    case VP_COPY: case VP_READ:
      wset11(m,temp); addr(m,VP_MASK); wget11(m,temp);
      if (s->op == VP_READ) {
        addr(m,VP_INPUT_MASK); w_i32(m,V11_INPUT); w_byte(m,0x6a); w_i32(m,a);
      } else { addr(m,VP_MASK); w_i32(m,32); }
      w_byte(m,0xfc); w_byte(m,10); w_byte(m,0); w_byte(m,0);
      break;
    case VP_SHA: case VP_KECCAK:
      w_i32(m,a); w_imm(m,0x10,s->op == VP_SHA ? 0 : 1);
      break;
    case VP_CALL:
      for (unsigned i = 0; i < m->code->proc[a].arity; ++i) w_i64(m,s->data[i]);
      w_imm(m,0x10,m->func[a]);
      break;
    case VP_LOOP:
      if (a) w_i64(m,a);
      else wget11(m,0);
      wset11(m,temp+2+s->nested);
      w_byte(m,0x03); w_byte(m,0x40);
      break;
    case VP_END:
      wget11(m,temp+1+s->nested); w_i64(m,1); w_byte(m,0x7d);
      w_imm(m,0x22,temp+1+s->nested); w_byte(m,0xa7); w_imm(m,0x0d,0);
      w_byte(m,0x0b);
      break;
    case VP_RETURN: break; /* Final expression in the exported function. */
    default: v11_error(m->code,"invalid Wasm operation");
  }
}

int v11_wasm(Code11 *g) {
  Wasm11 m = {0};
  m.code = g;
  m.data = g->output->wasm;
  int proof = g->spec->light == NULL;
  unsigned nf = proof ? 2 : 0;
  for (unsigned i = 0; i < FN_COUNT; ++i)
    if (g->proc[i].present) m.func[i] = nf++;
  sections(&m,proof,nf);
  w_byte(&m,10);
  unsigned code = reserve_size(&m);
  w_unsigned(&m,nf);
  if (proof) {
    unsigned pos = reserve_size(&m);
    w_sha(&m); w_byte(&m,0x0b); close_size(&m,pos);
    pos = reserve_size(&m);
    w_keccak(&m); w_byte(&m,0x0b); close_size(&m,pos);
  }
  for (unsigned i = 0; i < FN_COUNT; ++i) {
    const Block11 *p = &g->proc[i];
    if (!p->present) continue;
    m.temp = i == FN_MAIN ? 2 : p->arity;
    unsigned pos = reserve_size(&m);
    w_byte(&m,1); w_byte(&m,VP_NESTING+2); w_byte(&m,W_I64);
    if (i == FN_MAIN) guard(&m);
    for (unsigned j = p->start; j < p->end; ++j) step(&m,&g->step[j]);
    w_byte(&m,0x0b);
    close_size(&m,pos);
  }
  close_size(&m,code);
  g->output->nwasm = m.n;
  g->output->pages = VP_PAGES;
  return !g->failed;
}
