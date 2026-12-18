/* Local codebase commands. Link to the same checker as build/langc. */
#include "store/execution.h"
#include "verifier/verifier.h"

typedef enum {
  MODE_BAD, MODE_READ, MODE_CREATE, MODE_WRITE, MODE_PREVIEW,
  MODE_SOURCE, MODE_PROOF_READ, MODE_PROOF_WRITE
} OpenMode;

static OpenMode command_mode(int argc, char **argv, const ProofCommand *proof) {
  static const struct {
    const char *op;
    int args;
    OpenMode mode;
  } commands[] = {
    {"init",     3, MODE_CREATE},
    {"audit",    3, MODE_READ},
    {"stamp",    3, MODE_READ},
    {"put",      4, MODE_WRITE},
    {"snapshot", 4, MODE_READ},
    {"verify",   4, MODE_READ},
    {"match-roles", 4, MODE_READ},
    {"rename",   5, MODE_WRITE},
    {"query",    5, MODE_READ},
    {"detail",   5, MODE_PREVIEW}
  };
  for (size_t i=0;i<sizeof commands/sizeof commands[0];i++)
    if (argc == commands[i].args && !strcmp(argv[1],commands[i].op))
      return commands[i].mode;
  const char *op = argv[1];
  if (!strcmp(op,"verifier") || !strcmp(op,"calldata")) return MODE_PROOF_READ;
  if (!strcmp(op,"bench-source")) return MODE_SOURCE;
  if (!proof) return MODE_BAD;
  if (proof->source) return MODE_SOURCE;
  return proof->action == PROOF_PIN || proof->action == PROOF_UNPIN ?
         MODE_PROOF_WRITE : MODE_PROOF_READ;
}

static int read_only(sqlite3 **db, const char *path, Report *r) {
  *db = NULL;
  if (!valid_path(path,r)) return 0;
  if (sqlite3_open_v2(path,db,SQLITE_OPEN_READONLY,NULL) != SQLITE_OK)
    return fault(r,"IO",NULL,"cannot open database read-only");
  sqlite3_limit(*db,SQLITE_LIMIT_LENGTH,4*MAX_IMAGE);
  return execute(*db,"PRAGMA trusted_schema=OFF",r) && valid_store(*db,r);
}

static int request(sqlite3 *db, int argc, char **argv, Report *r) {
  const char *op = argv[1];
  if (argc == 3 && !strcmp(op,"init")) return 1;
  if (argc == 3 && !strcmp(op,"audit")) return store_audit(db,r);
  if (argc == 3 && !strcmp(op,"stamp")) {
    char key[KEY_SIZE];
    return store_stamp(db,key,r) && (puts(key)>=0 || fault(r,"IO",NULL,"output failed"));
  }
  if (argc == 4 && !strcmp(op,"put")) return store_file(db,argv[3],r);
  if (argc == 4 && !strcmp(op,"snapshot")) return store_snapshot(db,argv[3],r);
  if (argc == 4 && !strcmp(op,"verify")) return store_verify(db,argv[3],r);
  if (argc == 4 && !strcmp(op,"match-roles")) return store_match_roles(db,argv[3],r);
  if (argc == 5 && !strcmp(op,"rename")) return store_rename(db,argv[3],argv[4],r);
  if (argc == 5 && !strcmp(op,"query")) return store_query(db,argv[3],argv[4],stdout,r);
  if (argc == 5 && !strcmp(op,"detail")) {
    Report detail;
    int ran = store_preview(db,argv[3],&detail);
    if (ran || strcmp(detail.id,argv[4])) {
      if (!ran && (!strncmp(detail.code,"IO",2) || !strcmp(detail.code,"BUSY") ||
                   !strcmp(detail.code,"SQLITE"))) {
        *r = detail;
        return 0;
      }
      return fault(r,"DETAIL",NULL,"this input and revision do not reproduce the failure");
    }
    if (printf("%s %s %s\n%s\n"
               "before failure checked=%u reused=%u replayed=%u tests=%u contracts=%u proofs=%u\n",
               detail.id,detail.code,detail.name,detail.message,detail.checked,
               detail.reused,detail.replayed,detail.tests,detail.contracts,detail.proofs)<0)
      return fault(r,"IO",NULL,"output failed");
    return 1;
  }
  return fault(r,"USAGE",NULL,"invalid store command or argument count");
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr,"store init|put|rename|query|detail|snapshot|verify|audit|stamp|match-roles DB [ARGS]\n");
    fprintf(stderr,"store prove-source|verify-source FILE PROOF CLAIM\n"
                   "store bench-source FILE CLAIM\n"
                   "store prove|verify-proof DB PROOF CLAIM\n"
                   "store pin-proof DB SLOT PROOF CLAIM\n"
                   "store unpin-proof|export-proof DB SLOT PROOF\n"
                   "store prove-ligero-source|verify-ligero-source FILE PROOF CLAIM\n"
                   "store prove-ligero|verify-ligero DB PROOF CLAIM\n"
                   "store pin-ligero DB SLOT PROOF CLAIM\n"
                   "store unpin-ligero|export-ligero DB SLOT PROOF\n"
                   "store verifier DB OUTPUT CLAIM\n"
                   "store calldata DB OUTPUT PROOF CLAIM\n");
    return 2;
  }
  Report r = {0};
  sqlite3 *db = NULL;
  const char *op = argv[1];
  const ProofCommand *proof = proof_command(op);
  OpenMode mode = command_mode(argc,argv,proof);
  int ok = 0;
  switch (mode) {
    case MODE_BAD:
      ok = fault(&r,"USAGE",NULL,"invalid store command or argument count");
      break;
    case MODE_SOURCE:
      ok = 1;
      break;
    case MODE_PROOF_READ:
    case MODE_READ:
      ok = read_only(&db,argv[2],&r);
      break;
    case MODE_CREATE:
      ok = store_open(&db,argv[2],1,&r);
      break;
    case MODE_WRITE:
    case MODE_PROOF_WRITE:
    case MODE_PREVIEW:
      /* A journal mode change would outlive a rejected edit.
         Keep the WAL on a live store and DELETE on a portable copy. */
      ok = open_store(&db,argv[2],0,0,&r);
      break;
  }
  int execution_op = mode == MODE_SOURCE || mode == MODE_PROOF_READ || mode == MODE_PROOF_WRITE;
  if (ok && !strcmp(op,"bench-source")) ok = benchmark(argv[2],argc-3,argv+3,&r);
  else if (ok && (!strcmp(op,"verifier") || !strcmp(op,"calldata")))
    ok = v11_request(db,argv[2],!strcmp(op,"calldata"),argc-3,argv+3,&r);
  else if (ok && proof) ok = proof_request(db,proof,argv[2],argc-3,argv+3,&r);
  else if (ok) ok = request(db,argc,argv,&r);
  if (db && sqlite3_close(db) != SQLITE_OK) ok = db_fault(db,&r);
  if (ok && !execution_op && strcmp(op,"query") && strcmp(op,"stamp") && strcmp(op,"detail")) {
    if (printf("ok checked=%u reused=%u replayed=%u tests=%u contracts=%u proofs=%u entries=%u\n",
        r.checked,r.reused,r.replayed,r.tests,r.contracts,r.proofs,r.entries)<0)
      ok = fault(&r,"IO",NULL,"output failed");
  }
  if (fflush(stdout)) ok = fault(&r,"IO",NULL,"output failed");
  if (ok) return 0;
  fprintf(stderr,"store %s %s %s\n%s\n",r.code,r.name,r.id,r.message);
  return !strcmp(r.code,"USAGE") || !strncmp(r.code,"IO",2) ? 2 : 1;
}
