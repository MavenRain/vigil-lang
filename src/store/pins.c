/* All stored proofs are checked against one freshly admitted
   database view. A binding or role edit must pass this check too. */
#include "store/execution.h"

int has_proofs(sqlite3 *db, int *present, Report *r) {
  int active;
  *present = 0;
  if (!proof_schema(db,&active,r)) return 0;
  if (!active) return 1;
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"SELECT 1 FROM executions LIMIT 1",r)) return 0;
  int rc = sqlite3_step(q);
  *present = rc == SQLITE_ROW;
  return finish(db,q,rc == SQLITE_ROW || rc == SQLITE_DONE,r);
}

/* Renaming a display label never visits callers. Protect the fixed
   profile and the subjects named by up to eight pinned claims. */
int proof_rename(sqlite3 *db, const char *old, const char *name, Report *r) {
  int present;
  if (!has_proofs(db,&present,r)) return 0;
  if (!present) return 1;
  if (execution_binding(old) || execution_binding(name))
    return fault(r,"PROOF_BINDING",old,"pinned execution needs the fixed interface");
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"SELECT claim FROM executions LIMIT 9",r)) return 0;
  int rc, rows = 0;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    Claim c;
    const unsigned char *bytes = sqlite3_column_blob(q,0);
    if (++rows > 8 || !bytes || sqlite3_column_bytes(q,0) != CLAIM_BYTES ||
        !public_claim(&c,bytes)) {
      fault(r,"STORE_FORMAT",NULL,"invalid execution binding");
      break;
    }
    if (c.kind == CLAIM_REPLAY && !strcmp(old,c.subject)) {
      fault(r,"PROOF_BINDING",old,"pinned replay needs the named subject");
      break;
    }
  }
  return finish(db,q,rc == SQLITE_DONE,r);
}

int proof_audit(sqlite3 *db, Report *r) {
  int present;
  if (!has_proofs(db,&present,r)) return 0;
  if (!present) return 1;
  Report check = {0};
  if (audit(db,&check)) return 1;
  return fault(r,check.code,check.name,check.message);
}

static int check_row(Plan *p, const Machine *m, Hash d, sqlite3_stmt *q) {
  const unsigned char *bytes = sqlite3_column_blob(q,1);
  const unsigned char *blob = sqlite3_column_blob(q,2);
  int size = sqlite3_column_bytes(q,2);
  Claim c;
  if (!bytes || !blob || sqlite3_column_bytes(q,1) != CLAIM_BYTES ||
      size <= 0 || size > MAX_PROOF || !public_claim(&c,bytes))
    return fault(p->r,"PROOF_INPUT",NULL,"malformed saved claim or proof size");
  Execution x = {0};
  int ok = execution(p,m,&c,&x) &&
           stark_verify(&x.trace,&production_suite,statement(&production_suite,d,&x),
                        blob,(size_t)size);
  free(x.trace.row);
  return ok || fault(p->r,"PROOF_INVALID",NULL,"saved proof does not verify");
}

int check_proofs(Plan *p, const Machine *m) {
  int present;
  if (!has_proofs(p->db,&present,p->r)) return 0;
  if (!present) return 1;
  Hash d = definitions(p,m,production_suite.definition);
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"SELECT slot,claim,proof FROM executions ORDER BY slot",p->r))
    return 0;
  int rc;
  sqlite3_int64 prior = 0;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    sqlite3_int64 slot = sqlite3_column_int64(q,0);
    if (slot <= prior || slot > 8 || sqlite3_column_type(q,0) != SQLITE_INTEGER ||
        sqlite3_column_type(q,1) != SQLITE_BLOB || sqlite3_column_type(q,2) != SQLITE_BLOB) {
      fault(p->r,"STORE_FORMAT",NULL,"invalid execution slot");
      break;
    }
    if (!check_row(p,m,d,q)) break;
    prior = slot;
  }
  return finish(p->db,q,rc == SQLITE_DONE,p->r);
}

int pin_execution(sqlite3 *db, int slot, const Execution *x, const Proof *proof, Report *r) {
  sqlite3_stmt *q = NULL;
  if (!enable_proofs(db,r) ||
      !prepare(db,&q,"INSERT INTO executions VALUES(?1,?2,?3) ON CONFLICT(slot) DO NOTHING",r))
    return 0;
  int rc = sqlite3_bind_int(q,1,slot);
  if (rc == SQLITE_OK) rc = sqlite3_bind_blob(q,2,x->public_data,CLAIM_BYTES,SQLITE_STATIC);
  if (rc == SQLITE_OK) rc = sqlite3_bind_blob(q,3,proof->bytes,(int)proof->n,SQLITE_STATIC);
  if (!done(db,q,rc,r)) return 0;
  if (sqlite3_changes(db) != 1)
    return fault(r,"PROOF_SLOT",NULL,"execution slot already occupied");
  return advance(db,r);
}

int unpin_execution(sqlite3 *db, int slot, const Proof *proof, Report *r) {
  int active;
  if (!proof_schema(db,&active,r)) return 0;
  if (!active) return fault(r,"PROOF_SLOT",NULL,"no saved executions");
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"DELETE FROM executions WHERE slot=?1 AND proof=?2",r)) return 0;
  int rc = sqlite3_bind_int(q,1,slot);
  if (rc == SQLITE_OK) rc = sqlite3_bind_blob(q,2,proof->bytes,(int)proof->n,SQLITE_STATIC);
  if (!done(db,q,rc,r)) return 0;
  if (sqlite3_changes(db) != 1)
    return fault(r,"PROOF_SLOT",NULL,"expected the exact proof in the selected slot");
  return advance(db,r);
}

int fetch_execution(sqlite3 *db, int slot, Proof *proof, Report *r) {
  int active;
  if (!proof_schema(db,&active,r)) return 0;
  if (!active) return fault(r,"PROOF_SLOT",NULL,"no saved executions");
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"SELECT proof FROM executions WHERE slot=?1",r)) return 0;
  if (sqlite3_bind_int(q,1,slot) != SQLITE_OK) return finish(db,q,0,r);
  int rc = sqlite3_step(q);
  if (rc == SQLITE_DONE) fault(r,"PROOF_SLOT",NULL,"empty execution slot");
  if (rc != SQLITE_ROW) return finish(db,q,0,r);
  const unsigned char *b = sqlite3_column_blob(q,0);
  int n = sqlite3_column_bytes(q,0);
  if (!b || n < 1 || n > MAX_PROOF) {
    fault(r,"STORE_FORMAT",NULL,"malformed execution proof");
    return finish(db,q,0,r);
  }
  proof->bytes = malloc((size_t)n);
  if (!proof->bytes) {
    fault(r,"CHECK_MEMORY",NULL,"no room for saved proof");
    return finish(db,q,0,r);
  }
  memcpy(proof->bytes,b,(size_t)n);
  proof->n = (unsigned)n;
  return finish(db,q,sqlite3_step(q) == SQLITE_DONE,r);
}
