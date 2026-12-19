#ifndef VIGIL_TOTAL_H
#define VIGIL_TOTAL_H
#include "kernel/kernel.h"

/* Resource limits apply per entry except the module and entry counts.
   The IR is a topologically ordered list. It has no jumps or calls. */
enum {
  MAX_IR = 512, MAX_LOCALS = 4096, MAX_STACK = 16, MAX_OPS = 131072,
  MAX_MODULE = 16777216, MAX_BODY = 1048576,
  ROLE_COUNT = 5, VALIDATOR_ROLE = 2, GUARD_ARGS = 4
};

typedef struct {
  V source;
  int op, kind, a, b, c;
  Wide high;
} Instruction;

typedef struct {
  const char *name;
  int line, col;
  unsigned host_steps;
  unsigned count, arity, locals, stack, ops, words, bytes;
  int result, tagged;
  Instruction code[MAX_IR];
} Entry;

typedef struct {
  unsigned count, size, guarded;
  Entry *entry[MAX_ENTRIES];
  unsigned char *module;
} Program;

int admit(K *k, Program *program);
int select_roles(K *k, Program *program);
int checkpoint_interface(K *k);
int role_binding(const char *name);
int certify(K *k, Entry *e, V body, int result, V *args, const int *kinds);
int encode(K *k, Program *program);
int evaluate(K *k, Program *program, const char *name, int nargs, char **args);
int describe(K *k, Program *program, int verbose);
int save_wasm(K *k, Program *program, const char *path);
enum { SOURCE_MAX = 1048576 };
int read_source(K *k, const char *path, const char **src, size_t *length);
int compile_file(K *k, const char *path, Program *program);

#endif
