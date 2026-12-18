#ifndef VIGIL_STORE_EXECUTION_H
#define VIGIL_STORE_EXECUTION_H

#include "store/internal.h"
#include "stark/stark.h"

enum {
  CLAIM_NODE = 1, CLAIM_VALIDATOR, CLAIM_LIGHT, CLAIM_FORECAST, CLAIM_AUDIT,
  CLAIM_HIDDEN_NODE, CLAIM_HIDDEN_LIGHT, CLAIM_SYNC, CLAIM_REPLAY,
  DELIVERY_MASK = 15 << 10, CLAIM_BYTES = 216
};

typedef struct {
  unsigned kind, arity;
  char subject[64];
  uint64_t result, second, args[MAX_ARGS];
} Claim;
typedef struct {
  Program roles;
  Entry *step;
} Machine;
typedef struct {
  Trace trace;
  unsigned decisions;
  unsigned char records[MAX_DECISIONS];
  unsigned char public_data[CLAIM_BYTES];
} Execution;

int source_machine(Plan *p, Machine *m, const char *path);
int stored_machine(Plan *p, Machine *m);
int execution(Plan *p, const Machine *m, const Claim *c, Execution *x);
Hash definitions(const Plan *p, const Machine *m, unsigned alg);
Hash statement(const Suite *s, Hash program, const Execution *x);
unsigned hidden_arguments(unsigned kind);
int public_claim(Claim *out, const unsigned char *bytes);
int parse_claim(Claim *out, int prove, int argc, char **args, Report *r);
int benchmark(const char *file, int argc, char **args, Report *r);
int has_proofs(sqlite3 *db, int *present, Report *r);
int execution_binding(const char *name);
int check_proofs(Plan *p, const Machine *m);
int pin_execution(sqlite3 *db, int slot, const Execution *x, const Proof *proof, Report *r);
int unpin_execution(sqlite3 *db, int slot, const Proof *proof, Report *r);
int fetch_execution(sqlite3 *db, int slot, Proof *proof, Report *r);
typedef enum {
  PROOF_PROVE, PROOF_VERIFY, PROOF_PIN, PROOF_UNPIN, PROOF_EXPORT
} ProofAction;
typedef struct {
  const char *name;
  ProofAction action;
  int source;
  const struct ProofSystem *system;
} ProofCommand;

const ProofCommand *proof_command(const char *name);
int verify_attachment(const Trace *trace, Hash claim, const unsigned char *bytes, size_t n);
int proof_request(sqlite3 *db, const ProofCommand *cmd, const char *input,
                  int argc, char **args, Report *r);

#endif
