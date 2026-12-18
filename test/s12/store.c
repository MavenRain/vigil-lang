/* Start with a portable store containing the S10 forecast in slot 1.
   Add a second proof of that exact claim to an in-memory copy. This
   exercises audit independently of the command that normally pins it. */
#include "store/execution.h"

static int copy_store(sqlite3 *db, const char *path) {
  sqlite3 *src = NULL;
  int ok = sqlite3_open_v2(path,&src,SQLITE_OPEN_READONLY|SQLITE_OPEN_NOFOLLOW,NULL)
           == SQLITE_OK;
  sqlite3_backup *b = ok ? sqlite3_backup_init(db,"main",src,"main") : NULL;
  if (b) {
    ok = sqlite3_backup_step(b,-1) == SQLITE_DONE;
    if (sqlite3_backup_finish(b) != SQLITE_OK) ok = 0;
  } else ok = 0;
  if (src && sqlite3_close(src) != SQLITE_OK) ok = 0;
  return ok;
}

static int add_forecast(sqlite3 *db, const char *path, Report *r) {
  unsigned char *bytes = malloc(MAX_PROOF+1u);
  if (!bytes) return 0;
  FILE *f = fopen(path,"rb");
  size_t n = f ? fread(bytes,1,MAX_PROOF+1u,f) : 0;
  int ok = f && !ferror(f) && n == 92728 && !memcmp(bytes,"VLG1",4);
  if (f && fclose(f)) ok = 0;
  sqlite3_stmt *q = NULL;
  if (ok) ok = prepare(db,&q,
    "INSERT INTO executions SELECT 2,claim,?1 FROM executions "
    "WHERE slot=1 AND substr(proof,1,4)=x'56535431'",r);
  if (ok) {
    int rc = sqlite3_bind_blob(q,1,bytes,(int)n,SQLITE_STATIC);
    ok = done(db,q,rc,r) && sqlite3_changes(db) == 1;
  }
  free(bytes);
  return ok;
}

/* A bad row must fail a fresh proof check even after an earlier row
   verified. Require a changed stamp and restore it after each case. */
static int refuse_change(sqlite3 *db, const char *sql) {
  Report r = {0};
  char before[KEY_SIZE], after[KEY_SIZE];
  if (!store_stamp(db,before,&r) || !execute(db,"BEGIN", &r)) return 0;
  int ok = execute(db,sql,&r) && sqlite3_changes(db) == 1 &&
           stamp(db,after,&r) && strcmp(before,after) &&
           !audit(db,&r) && !strcmp(r.code,"PROOF_INVALID");
  if (!ok) fprintf(stderr,"unexpected audit %s for %s\n",r.code,sql);
  Report rollback = {0};
  return execute(db,"ROLLBACK",&rollback) && ok &&
         store_stamp(db,after,&rollback) && !strcmp(before,after);
}

static int forecasts(sqlite3 *db, const char *path, Report *r) {
  static const char *const changes[] = {
    "UPDATE executions SET proof=x'564C47' WHERE slot=2",
    "UPDATE executions SET proof=CAST(x'564C4732'||substr(proof,5) AS BLOB) WHERE slot=2",
    "UPDATE executions SET proof=CAST(x'56535431'||substr(proof,5) AS BLOB) WHERE slot=2",
    "UPDATE executions SET proof=substr(proof,1,length(proof)-1) WHERE slot=2",
    "UPDATE executions SET proof=CAST(proof||x'00' AS BLOB) WHERE slot=2",
    "UPDATE executions SET proof=CAST(substr(proof,1,32)||zeroblob(32)||substr(proof,65) AS BLOB) WHERE slot=2",
    "UPDATE executions SET claim=CAST(substr(claim,1,72)||x'F4'||substr(claim,74) AS BLOB) WHERE slot=2",
    "UPDATE executions SET proof=CAST(x'564C4731'||substr(proof,5) AS BLOB) WHERE slot=1"
  };
  if (!add_forecast(db,path,r) || !store_audit(db,r)) return 0;
  for (size_t i = 0; i < sizeof changes/sizeof changes[0]; ++i)
    if (!refuse_change(db,changes[i])) return 0;
  return store_audit(db,r);
}

static int mixed(sqlite3 *db, Report *r) {
  /* Replay and forecast have the same size here. Swapping the proof
     alone must fail. Also change a public input in the last slot. */
  return r->replayed == 87 &&
    refuse_change(db,"UPDATE executions SET proof=(SELECT proof FROM executions WHERE slot=2) WHERE slot=3") &&
    refuse_change(db,"UPDATE executions SET claim=CAST(substr(claim,1,80)||x'37'||substr(claim,82) AS BLOB) WHERE slot=8") &&
    store_audit(db,r) && r->replayed == 87;
}

int main(int argc, char **argv) {
  if (argc != 2 && argc != 3) return 2;
  Report r = {0};
  sqlite3 *db = NULL;
  int ok = sqlite3_open(":memory:",&db) == SQLITE_OK &&
           copy_store(db,argv[1]) && execute(db,"PRAGMA trusted_schema=OFF",&r) &&
           store_audit(db,&r);
  if (ok) ok = argc == 3 ? forecasts(db,argv[2],&r) : mixed(db,&r);
  if (db && sqlite3_close(db) != SQLITE_OK) ok = 0;
  if (!ok) {
    fprintf(stderr,"S12 attachment audit failed %s %s\n",r.code,r.message);
    return 1;
  }
  return puts("S12 attachments verified and mutations refused") < 0 ? 2 : 0;
}
