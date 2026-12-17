#include <fcntl.h>
#include <unistd.h>
#include "store/execution.h"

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

static int stored_machine(Plan *p, Machine *m) {
  p->verify = 1;
  return integrity(p->db,p->r) && check_history(p->db,p->r) && load_plan(p) &&
         checked_program(p,&m->roles,1,&m->step) && check_proofs(p,m);
}

static int certify_execution(Plan *p, const Machine *m, const Claim *c, Proof *proof,
                             int generate, int slot) {
  Execution x = {0};
  int ok = execution(p,m,c,&x);
  if (ok) {
    const Suite *s = &production_suite;
    Hash expected = statement(s,definitions(p,m,s->definition),&x);
    if (generate) {
      if (!trace_satisfied(&x.trace))
        ok = fault(p->r,"PROOF_RESULT",NULL,"execution disagrees with the claim");
      else if (!stark_prove(&x.trace,s,expected,proof))
        ok = fault(p->r,"PROOF_GENERATE",NULL,"cannot construct execution proof");
    }
    if (ok && !stark_verify(&x.trace,s,expected,proof->bytes,proof->n))
      ok = fault(p->r,"PROOF_INVALID",NULL,"execution proof does not verify");
    if (ok && slot) ok = pin_execution(p->db,slot,&x,proof,p->r);
  }
  free(x.trace.row);
  return ok;
}

static int perform(sqlite3 *db, const char *input, const Claim *claim,
                   Proof *proof, int generate, int slot, int fetch, int remove_pin, Report *r) {
  if (db && !execute(db,remove_pin || (slot && !fetch) ? "BEGIN IMMEDIATE" : "BEGIN",r))
    return 0;
  Plan p = {0};
  Machine m = {0};
  p.r = r;
  p.db = db;
  kernel_init(&p.k);
  int ok = db ? stored_machine(&p,&m) : source_machine(&p,&m,input);
  if (ok) {
    if (fetch) ok = fetch_execution(db,slot,proof,r);
    else if (remove_pin) ok = unpin_execution(db,slot,proof,r);
    else ok = certify_execution(&p,&m,claim,proof,generate,slot);
  }
  arena_release(&p.k.arena);
  return db ? end_tx(db,ok,slot && !fetch,r) : ok;
}

int proof_request(sqlite3 *db, const char *op, const char *input,
                  int argc, char **args, Report *r) {
  int generate = !strcmp(op,"prove") || !strcmp(op,"prove-source");
  int fetch = !strcmp(op,"export-proof"), remove_pin = !strcmp(op,"unpin-proof");
  int pin = !strcmp(op,"pin-proof");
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
  int ok = generate || fetch || read_proof(args[0],&proof,r);
  if (ok) ok = perform(db,input,&c,&proof,generate,slot,fetch,remove_pin,r);
  if (ok && (generate || fetch)) ok = save(args[0],&proof,r);
  free(proof.bytes);
  if (!ok) return 0;
  const char *msg = pin ? "pinned" : remove_pin ? "unpinned" :
                    fetch ? "exported" : generate ? "proved" : "verified";
  return puts(msg) >= 0 || fault(r,"IO",NULL,"cannot print proof result");
}
