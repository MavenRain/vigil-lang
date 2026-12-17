#ifndef VIGIL_STARK_H
#define VIGIL_STARK_H

#include <stdint.h>
#include <stddef.h>
#include "kernel/sha256.h"
#include "total/total.h"

/* Relation and wire format v1. The suite is a build choice. */
enum {
  H_SHA256 = 1, H_SHA3, H_KECCAK,
  MIN_ROWS = 2048, MAX_ROWS = 65536, MAX_PROOF = 2097152,
  MAX_DECISIONS = 1024
};
typedef struct { unsigned definition, trace, verifier; } Suite;
extern const Suite production_suite;
typedef struct { unsigned char b[32]; } Hash;
typedef struct {
  unsigned alg, fill;
  union { Sha256 sha; uint64_t state[25]; } u;
} Hasher;
void hash_start(Hasher *h, unsigned alg);
void hash_bytes(Hasher *h, const void *data, size_t n);
void hash_word(Hasher *h, uint32_t x);
void hash_field(Hasher *h, const void *data, size_t n);
Hash hash_end(Hasher *h);
const char *hash_name(unsigned alg);

typedef uint32_t F;
typedef struct {
  F q[5];             /* AB, A, B, C, constant */
  unsigned wire[3];   /* Equal wire numbers are copy constraints. */
  F v[3];             /* Only the prover reads these. */
} Row;
typedef struct { unsigned used, wires, n; Row *row; } Trace;
typedef struct { unsigned char *bytes; unsigned n; } Proof;

int trace_begin(Trace *t);
int trace_program(Trace *t, const Entry *e, const uint64_t *args,
                  unsigned hidden, uint64_t result);
int trace_pair(Trace *t, const Entry *node, const Entry *light,
               const uint64_t *args, unsigned hidden, uint64_t first, uint64_t second);
int trace_replay(Trace *t, const Entry *e, const unsigned char *records,
                 unsigned count);
int trace_satisfied(const Trace *t);
int stark_prove(const Trace *t, const Suite *s, Hash claim, Proof *out);
int stark_verify(const Trace *t, const Suite *s, Hash claim,
                 const unsigned char *proof, size_t size);

#endif
