#ifndef VIGIL_VERIFIER_CODE_H
#define VIGIL_VERIFIER_CODE_H

#include "verifier/verifier.h"

/* A word is unsigned. Addresses for fixed registers are generated
   here. Scratch, the seen table and the input occupy disjoint regions. */
enum {
  VP_BUFFER = 32, VP_HASH = 192, VP_BASE = 256, VP_VISITED = 65536,
  VP_MASK = VP_VISITED-1, VP_INPUT_MASK = 1048575, VP_PAGES = 27,
  VP_REGISTERS = 1700, VP_INSTRUCTIONS = 20000, VP_NESTING = 5,
  VP_OK = 0, VP_FIRST = 1
};
#define ADDRESS(r) (VP_BASE+32u*(r))

enum {
  FN_XADD, FN_XSUB, FN_XMUL, FN_SCALE, FN_POWER, FN_DRAW,
  FN_POINT, FN_FOLD, FN_LAYER, FN_QUERY, FN_MAIN, FN_COUNT
};

/* Stack expressions are local to a statement. Calls only go to an
   earlier procedure with immediate arguments. A repeat count of zero
   denotes the caller's constant path depth. Loops have empty bodies
   at their stack boundaries and no exits from within the body. */
enum {
  VP_CONST, VP_GET, VP_SET, VP_DUP, VP_PARAM, VP_LOAD, VP_STORE, VP_SEEN, VP_MARK,
  VP_EXT_GET, VP_EXT_SET,
  VP_ADD, VP_SUB, VP_MUL, VP_EQ, VP_LT, VP_NOT, VP_AND, VP_OR, VP_XOR,
  VP_SHL, VP_SHR, VP_FADD, VP_FSUB, VP_FMUL, VP_REDUCE,
  VP_FRAME64, VP_INPUT32, VP_MEMORY32, VP_PUT32,
  VP_DIGEST, VP_SAME, VP_COPY, VP_READ, VP_SHA, VP_KECCAK,
  VP_CALL, VP_LOOP, VP_END, VP_RETURN
};

typedef struct {
  unsigned op, arg, data[3], height, nested;
  uint64_t number;
  Hash hash;
} Step11;

typedef struct {
  unsigned start, end, arity, depth, present;
} Block11;

typedef struct {
  const V11Spec *spec;
  const V11Guest *guest;
  V11Output *output;
  Report *report;
  unsigned count, block, height, level;
  int failed;
  Block11 proc[FN_COUNT];
  Step11 step[VP_INSTRUCTIONS];
} Code11;

void v11_error(Code11 *g, const char *why);
void v11_begin(Code11 *g, unsigned f, unsigned arity);
void v11_end(Code11 *g);
void v11_op(Code11 *g, unsigned op, unsigned arg);
void v11_number(Code11 *g, uint64_t n);
void v11_hash(Code11 *g, unsigned address, Hash h);
void v11_call(Code11 *g, unsigned f, unsigned a, unsigned b, unsigned c);
void v11_checkpoint(Code11 *g);
void v11_execution(Code11 *g);
int v11_evm(Code11 *g);
int v11_wasm(Code11 *g);

/* Stack builders used by both admitted graphs. */
static inline void op(Code11 *g, unsigned o) { v11_op(g,o,0); }
static inline void get(Code11 *g, unsigned r) { v11_op(g,VP_GET,r); }
static inline void set(Code11 *g, unsigned r) { v11_op(g,VP_SET,r); }
static inline void literal11(Code11 *g, uint64_t n) { v11_number(g,n); }
static inline void assign(Code11 *g, unsigned r, uint64_t n) { literal11(g,n); set(g,r); }
static inline void move(Code11 *g, unsigned d, unsigned a) { get(g,a); set(g,d); }
static inline void check(Code11 *g) { get(g,VP_OK); op(g,VP_AND); set(g,VP_OK); }
static inline void repeat(Code11 *g, unsigned n) { v11_op(g,VP_LOOP,n); }
static inline void done_loop(Code11 *g) { op(g,VP_END); }
static inline void call0(Code11 *g, unsigned f) { v11_call(g,f,0,0,0); }
static inline void plus_const(Code11 *g, unsigned n) {
  if (n) { literal11(g,n); op(g,VP_ADD); }
}
static inline void inc(Code11 *g, unsigned r, unsigned n) {
  get(g,r); plus_const(g,n); set(g,r);
}

#endif
