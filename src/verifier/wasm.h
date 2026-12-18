#ifndef VIGIL_VERIFIER_WASM_H
#define VIGIL_VERIFIER_WASM_H

#include "verifier/code.h"

enum { W_I32 = 0x7f, W_I64 = 0x7e, W_TABLE = 60000 };

typedef struct {
  Code11 *code;
  unsigned n, func[FN_COUNT], temp;
  unsigned char *data;
} Wasm11;

void w_byte(Wasm11 *m, unsigned b);
void w_unsigned(Wasm11 *m, unsigned n);
void w_i32(Wasm11 *m, uint32_t n);
void w_i64(Wasm11 *m, uint64_t n);
void w_imm(Wasm11 *m, unsigned op, unsigned arg);
void w_memory(Wasm11 *m, unsigned op, unsigned off);
void w_keccak(Wasm11 *m);
void w_sha(Wasm11 *m);

static inline void wget11(Wasm11 *m, unsigned n) { w_imm(m,0x20,n); }
static inline void wset11(Wasm11 *m, unsigned n) { w_imm(m,0x21,n); }
static inline void w_fill(Wasm11 *m) {
  w_byte(m,0xfc); w_byte(m,11); w_byte(m,0);
}
#endif
