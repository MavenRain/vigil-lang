/* All lowered operations have fixed stack effects. Back edges are
   counted repeats. A subroutine cannot reach itself or a caller. */
#include "verifier/code.h"

void v11_error(Code11 *g, const char *why) {
  g->failed = 1;
  fault(g->report,"VERIFIER_LIMIT",NULL,why);
}

void v11_begin(Code11 *g, unsigned f, unsigned arity) {
  if (g->failed) return;
  if (f >= FN_COUNT || g->proc[f].present || arity > 3 || g->level || g->height) {
    v11_error(g,"invalid procedure");
    return;
  }
  g->block = f;
  g->proc[f].start = g->count;
  g->proc[f].arity = arity;
}

void v11_end(Code11 *g) {
  if (g->failed) return;
  if (g->level || g->height) v11_error(g,"unbalanced procedure");
  g->proc[g->block].end = g->count;
  g->proc[g->block].present = 1;
}

static Step11 *append(Code11 *g, unsigned o, unsigned arg, unsigned pop, unsigned push) {
  if (g->failed) return NULL;
  if (g->count >= VP_INSTRUCTIONS || g->height < pop || g->height-pop+push > 24) {
    v11_error(g,"verifier stack or instruction bound");
    return NULL;
  }
  Step11 *v = &g->step[g->count++];
  v->op = o;
  v->arg = arg;
  v->height = g->height;
  v->nested = g->level;
  g->height = g->height-pop+push;
  return v;
}

void v11_number(Code11 *g, uint64_t n) {
  Step11 *s = append(g,VP_CONST,0,0,1);
  if (s) s->number = n;
}

void v11_hash(Code11 *g, unsigned address, Hash h) {
  if (address > VP_MASK-31) v11_error(g,"digest outside scratch");
  Step11 *s = append(g,VP_DIGEST,address,0,0);
  if (s) s->hash = h;
}

void v11_call(Code11 *g, unsigned f, unsigned a, unsigned b, unsigned c) {
  if (g->failed) return;
  if (f >= g->block || !g->proc[f].present || g->height ||
      (g->proc[f].depth && (!a || a > MAX_LAYERS+1))) {
    v11_error(g,"invalid static call or tree depth");
    return;
  }
  /* Each extension argument is a constant address of four words.
     No word access can wrap or address the seen table or the input. */
  if (f <= FN_SCALE &&
      ((a|b|c)%32 || a < VP_BASE || b < VP_BASE || c < VP_BASE ||
       a > VP_VISITED-128 || b > VP_VISITED-128 || c > VP_VISITED-128)) {
    v11_error(g,"invalid extension argument address");
    return;
  }
  Step11 *s = append(g,VP_CALL,f,0,0);
  if (s) {
    s->data[0] = a;
    s->data[1] = b;
    s->data[2] = c;
  }
}

void v11_op(Code11 *g, unsigned o, unsigned arg) {
  if (g->failed) return;
  unsigned pop = 0, push = 0;
  switch (o) {
    case VP_DUP: pop = 1; push = 2; break;
    case VP_EXT_GET: case VP_EXT_SET:
      if (g->block > FN_SCALE || g->proc[g->block].arity != 3 ||
          arg >= 12 || (arg < 4) != (o == VP_EXT_SET) || g->level)
        v11_error(g,"invalid extension coordinate");
      pop = o == VP_EXT_SET;
      push = o == VP_EXT_GET;
      break;
    case VP_GET: case VP_SET:
      if (arg >= VP_REGISTERS) v11_error(g,"invalid register");
      pop = o == VP_SET;
      push = o == VP_GET;
      break;
    case VP_PARAM:
      if (arg >= g->proc[g->block].arity || g->height+g->level > 12)
        v11_error(g,"inaccessible procedure argument");
      push = 1;
      break;
    case VP_LOAD: case VP_SEEN: case VP_MEMORY32: case VP_INPUT32:
    case VP_NOT: case VP_REDUCE:
      pop = push = 1;
      break;
    case VP_MARK: pop = 1; break;
    case VP_STORE: case VP_COPY: pop = 2; break;
    case VP_ADD: case VP_SUB: case VP_MUL: case VP_EQ: case VP_LT:
    case VP_AND: case VP_OR: case VP_XOR: case VP_SHL: case VP_SHR:
    case VP_FADD: case VP_FSUB: case VP_FMUL: case VP_SAME:
      pop = 2;
      push = 1;
      break;
    case VP_PUT32:
      if (arg < VP_BUFFER || arg > VP_BUFFER+44) v11_error(g,"hash word offset");
      pop = 1;
      break;
    case VP_FRAME64:
      if (arg > V11_FRAME-8 || !g->spec->light) v11_error(g,"frame word offset");
      push = 1;
      break;
    case VP_READ:
      if (!arg || arg > 96) v11_error(g,"invalid byte count");
      pop = 2;
      break;
    case VP_SHA: case VP_KECCAK:
      if ((o == VP_SHA && arg != 72 && arg != 80 && arg != 112) ||
          (o == VP_KECCAK && arg != 48 && arg != 64 && arg != 80))
        v11_error(g,"unsupported hash width");
      break;
    case VP_LOOP:
      if (g->height || arg > 128 || g->level >= VP_NESTING ||
          (!arg && !g->proc[g->block].arity)) v11_error(g,"invalid loop bound");
      if (!arg) g->proc[g->block].depth = 1;
      break;
    case VP_END:
      if (g->height || !g->level) v11_error(g,"invalid loop exit");
      break;
    case VP_RETURN:
      if (g->height != 1 || g->level || g->block != FN_MAIN) v11_error(g,"bad result");
      pop = 1;
      break;
    default: v11_error(g,"unsupported operation"); return;
  }
  Step11 *s = append(g,o,arg,pop,push);
  if (!s) return;
  if (o == VP_LOOP) ++g->level;
  if (o == VP_END) --g->level;
}

int v11_build(const V11Spec *s, const V11Guest *guest, V11Output *out, Report *r) {
  Code11 *g = calloc(1,sizeof *g);
  if (!g) return fault(r,"CHECK_MEMORY",NULL,"cannot allocate verifier instructions");
  g->spec = s;
  g->guest = guest;
  g->output = out;
  g->report = r;
  if (s->light) v11_checkpoint(g);
  else v11_execution(g);
  if (!g->count || !g->proc[FN_MAIN].present || g->step[g->count-1].op != VP_RETURN)
    v11_error(g,"incomplete verifier");
  int ok = !g->failed && v11_evm(g) && v11_wasm(g);
  free(g);
  return ok || fault(r,"VERIFIER_LIMIT",NULL,"cannot lower within target bounds");
}
