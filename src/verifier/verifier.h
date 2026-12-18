#ifndef VIGIL_VERIFIER_H
#define VIGIL_VERIFIER_H

#include "store/execution.h"
#include "stark/protocol.h"

enum {
  V11_READ_T, V11_READ_Z, V11_READ_NEXT, V11_READ_Q, V11_READ_PUBLIC,
  V11_EQUATIONS, V11_FRI, V11_ACTIONS
};
enum {
  V11_ARGUMENTS = 33, V11_TERMS = 128, V11_CODE = 24576, V11_WASM = 262144,
  V11_FRAME = 4+32+8*16, V11_INPUT = 10*65536, V11_LIMIT = 793664
};
enum { V11_PLUS, V11_MINUS, V11_TIMES };
typedef struct { unsigned op, left, right; } V11Term;
typedef struct {
  unsigned arguments, count, first, second;
  V11Term term[V11_TERMS];
} V11Formula;
typedef struct {
  unsigned draws, blocks, queries, action[V11_ACTIONS];
  V11Formula point, fold;
} V11Guest;

typedef struct {
  Hash program, columns;
  Protocol protocol;
  const Entry *light;
  unsigned phase, size;
} V11Spec;

typedef struct {
  unsigned char evm[V11_CODE], wasm[V11_WASM];
  unsigned nevm, nwasm, stack, memory, pages;
  uint64_t gas, reject, fixed, query;
} V11Output;

int v11_guest(V11Guest *g);
int v11_build(const V11Spec *s, const V11Guest *guest, V11Output *out, Report *r);
int v11_artifacts(const V11Spec *s, const V11Output *o, const char *stem, Report *r);
int v11_package(const V11Spec *s, const Tree *tree, const char *proof, const char *out, Report *r);
int v11_request(sqlite3 *db, const char *source, int pack, int argc, char **args, Report *r);

#endif
