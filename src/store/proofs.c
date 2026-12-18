#include <fcntl.h>
#include <unistd.h>
#include "store/execution.h"
#include "ligero/ligero.h"

/* An explicit command fixes one format. Only a stored row selects
   its verifier by the prefix of the complete proof. */
typedef struct ProofSystem {
  const char *magic;
  int (*prove)(const Trace *, const Suite *, Hash, Proof *);
  int (*verify)(const Trace *, const Suite *, Hash, const unsigned char *, size_t);
} ProofSystem;

static const ProofSystem vst = {"VST1",stark_prove,stark_verify};
static const ProofSystem vlg = {"VLG1",ligero_prove,ligero_verify};

const ProofCommand *proof_command(const char *name) {
  static const ProofCommand commands[] = {
    {"prove-source",         PROOF_PROVE,  1,&vst},
    {"verify-source",        PROOF_VERIFY, 1,&vst},
    {"prove",                PROOF_PROVE,  0,&vst},
    {"verify-proof",         PROOF_VERIFY, 0,&vst},
    {"pin-proof",            PROOF_PIN,    0,&vst},
    {"unpin-proof",          PROOF_UNPIN,  0,&vst},
    {"export-proof",         PROOF_EXPORT, 0,&vst},
    {"prove-ligero-source",  PROOF_PROVE,  1,&vlg},
    {"verify-ligero-source", PROOF_VERIFY, 1,&vlg},
    {"prove-ligero",         PROOF_PROVE,  0,&vlg},
    {"verify-ligero",        PROOF_VERIFY, 0,&vlg},
    {"pin-ligero",           PROOF_PIN,    0,&vlg},
    {"unpin-ligero",         PROOF_UNPIN,  0,&vlg},
    {"export-ligero",        PROOF_EXPORT, 0,&vlg}
  };
  for (size_t i = 0; i < sizeof commands/sizeof commands[0]; ++i)
    if (!strcmp(name,commands[i].name)) return commands+i;
  return NULL;
}

static int matches(const ProofSystem *system, const unsigned char *b, size_t n) {
  return b && n >= 4 && n <= MAX_PROOF && !memcmp(b,system->magic,4);
}

int verify_attachment(const Trace *trace, Hash claim, const unsigned char *b, size_t n) {
  if (matches(&vst,b,n)) return vst.verify(trace,&production_suite,claim,b,n);
  if (matches(&vlg,b,n)) return vlg.verify(trace,&production_suite,claim,b,n);
  return 0;
}

static int require_format(const ProofCommand *cmd, const Proof *proof, Report *r) {
  return matches(cmd->system,proof->bytes,proof->n) ||
         fault(r,"PROOF_INVALID",NULL,"unexpected execution proof format");
}

/* Create only a new destination after the generated proof has
   verified. No partial file is an accepted proof. A failed write
   removes the new file. */
static int save(const char *file, const Proof *proof, Report *r) {
  int fd = open(file,O_CREAT|O_WRONLY|O_EXCL,0600);
  if (fd < 0) return fault(r,"IO",NULL,"choose a new proof file");
  unsigned off = 0;
  while (off < proof->n) {
    ssize_t n = write(fd,proof->bytes+off,proof->n-off);
    if (n <= 0) break;
    off += (unsigned)n;
  }
  if (close(fd) || off != proof->n) {
    (void)unlink(file);
    return fault(r,"IO",NULL,"cannot finish proof file");
  }
  return 1;
}

static int read_proof(const char *file, Proof *proof, Report *r) {
  proof->bytes = malloc(MAX_PROOF+1u);
  if (!proof->bytes) return fault(r,"CHECK_MEMORY",NULL,"no room for proof");
  FILE *f = fopen(file,"rb");
  if (!f) return fault(r,"IO",NULL,"cannot open proof");
  size_t size = fread(proof->bytes,1,MAX_PROOF+1u,f);
  int bad = ferror(f);
  if (fclose(f) || bad) return fault(r,"IO",NULL,"cannot read proof");
  if (!size || size > MAX_PROOF)
    return fault(r,"PROOF_SIZE",NULL,"empty proof or more than 2 MiB");
  proof->n = (unsigned)size;
  return 1;
}

int stored_machine(Plan *p, Machine *m) {
  p->verify = 1;
  return integrity(p->db,p->r) && check_history(p->db,p->r) && load_plan(p) &&
         checked_program(p,&m->roles,1,&m->step) && check_proofs(p,m);
}

static int certify_execution(Plan *p, const Machine *m, const Claim *c, Proof *proof,
                             const ProofCommand *cmd, int slot) {
  Execution x = {0};
  int ok = execution(p,m,c,&x);
  if (ok) {
    const Suite *s = &production_suite;
    Hash expected = statement(s,definitions(p,m,s->definition),&x);
    if (cmd->action == PROOF_PROVE) {
      if (!trace_satisfied(&x.trace))
        ok = fault(p->r,"PROOF_RESULT",NULL,"execution disagrees with the claim");
      else if (!cmd->system->prove(&x.trace,s,expected,proof))
        ok = fault(p->r,"PROOF_GENERATE",NULL,"cannot construct execution proof");
    }
    if (ok && !cmd->system->verify(&x.trace,s,expected,proof->bytes,proof->n))
      ok = fault(p->r,"PROOF_INVALID",NULL,"execution proof does not verify");
    if (ok && slot) ok = pin_execution(p->db,slot,&x,proof,p->r);
  }
  free(x.trace.row);
  return ok;
}

static int perform(sqlite3 *db, const char *input, const Claim *claim,
                   Proof *proof, const ProofCommand *cmd, int slot, Report *r) {
  int change = cmd->action == PROOF_PIN || cmd->action == PROOF_UNPIN;
  if (db && !execute(db,change ? "BEGIN IMMEDIATE" : "BEGIN",r)) return 0;
  Plan p = {0};
  Machine m = {0};
  p.r = r;
  p.db = db;
  kernel_init(&p.k);
  int ok = db ? stored_machine(&p,&m) : source_machine(&p,&m,input);
  if (ok) {
    if (cmd->action == PROOF_EXPORT)
      ok = fetch_execution(db,slot,proof,r) && require_format(cmd,proof,r);
    else if (cmd->action == PROOF_UNPIN) ok = unpin_execution(db,slot,proof,r);
    else ok = certify_execution(&p,&m,claim,proof,cmd,slot);
  }
  arena_release(&p.k.arena);
  return db ? end_tx(db,ok,change,r) : ok;
}

int proof_request(sqlite3 *db, const ProofCommand *cmd, const char *input,
                  int argc, char **args, Report *r) {
  int generate = cmd->action == PROOF_PROVE;
  int fetch = cmd->action == PROOF_EXPORT, remove_pin = cmd->action == PROOF_UNPIN;
  int pin = cmd->action == PROOF_PIN;
  int slot = 0;
  if (pin || remove_pin || fetch) {
    if (!db || argc < 2 || args[0][0] < '1' || args[0][0] > '8' || args[0][1])
      return fault(r,"PROOF_SLOT",NULL,"expected a slot between 1 and 8 and a proof file");
    slot = args[0][0]-'0';
    --argc;
    ++args;
  }
  if (!argc || ((fetch || remove_pin) && argc != 1))
    return fault(r,"PROOF_INPUT",NULL,"invalid proof arguments");
  Claim c = {0};
  if (!fetch && !remove_pin && !parse_claim(&c,generate,argc-1,args+1,r)) return 0;
  Proof proof = {0};
  int ok = generate || fetch || (read_proof(args[0],&proof,r) && require_format(cmd,&proof,r));
  if (ok) ok = perform(db,input,&c,&proof,cmd,slot,r);
  if (ok && (generate || fetch)) ok = save(args[0],&proof,r);
  free(proof.bytes);
  if (!ok) return 0;
  const char *msg = pin ? "pinned" : remove_pin ? "unpinned" :
                    fetch ? "exported" : generate ? "proved" : "verified";
  return puts(msg) >= 0 || fault(r,"IO",NULL,"cannot print proof result");
}
