#ifndef VIGIL_STORE_INTERNAL_H
#define VIGIL_STORE_INTERNAL_H

#include <stdlib.h>
#include <string.h>
#include "store/store.h"
#include "total/total.h"
#include "kernel/sha256.h"

enum {
  STORE_SOURCE = 1048576, MAX_IMAGE = 16777216, MAX_NODES = 500000,
  STORE_VERSION = 3, STORE_APPLICATION = 1447642929
};

/* Test identities remain separate from authenticated protocol data. */
typedef Sha256 Digest;
void digest_init(Digest *d, const char *domain);
void digest_field(Digest *d, const void *data, size_t n);
void digest_text(Digest *d, const char *s);
void digest_finish(Digest *d, char out[KEY_SIZE]);

int fault(Report *r, const char *code, const char *name, const char *message);
int db_fault(sqlite3 *db, Report *r);
int execute(sqlite3 *db, const char *sql, Report *r);
int prepare(sqlite3 *db, sqlite3_stmt **q, const char *sql, Report *r);
int finish(sqlite3 *db, sqlite3_stmt *q, int ok, Report *r);
int done(sqlite3 *db, sqlite3_stmt *q, int bound, Report *r);
int end_tx(sqlite3 *db, int ok, int publish, Report *r);
int advance(sqlite3 *db, Report *r);
int valid_name(const char *s);
int valid_path(const char *path, Report *r);
int valid_store(sqlite3 *db, Report *r);
int proof_schema(sqlite3 *db, int *enabled, Report *r);
int enable_proofs(sqlite3 *db, Report *r);
int proof_audit(sqlite3 *db, Report *r);
int proof_rename(sqlite3 *db, const char *old, const char *name, Report *r);
int open_store(sqlite3 **out, const char *file, int create, int wal, Report *r);
int integrity(sqlite3 *db, Report *r);
int stamp(sqlite3 *db, char out[KEY_SIZE], Report *r);
int audit(sqlite3 *db, Report *r);

typedef struct {
  unsigned char *data;
  unsigned n, cap;
} Bytes;

typedef struct {
  int slot, state, edited, changed, recheck, was, source_changed, height;
  char name[64], symbol[16], role[12], old[KEY_SIZE], hash[KEY_SIZE];
  char binding[KEY_SIZE];
  unsigned char deps[MAX_DEFS+1];
  const char *source, *signature, *syntax, *old_signature;
  Decl decl;
  V ref, type;
  Note *journal;
  Bytes recipe, image;
  unsigned inferred, obligations;
} Item;
typedef struct {
  K k;
  sqlite3 *db;
  Report *r;
  Item *items;
  const char *labels[MAX_DEPTH];
  int count, original, verify;
} Plan;

void *space(Plan *p, size_t n);
int append_bytes(Plan *p, Bytes *buf, const void *data, size_t n);
int problem(Plan *p, Item *s, const char *code, const char *message);
int diagnostic(Plan *p, Item *s);
Item *by_name(Plan *p, const char *name);
Item *by_symbol(Plan *p, const char *symbol);
int load_plan(Plan *p);
int parse_changes(Plan *p, const char *source, size_t n);
int resolve_item(Plan *p, Item *s);
int render_item(Plan *p, Item *s, int old);
const char *display_type(Plan *p, Item *s);
V signature(Plan *p, const char *text);
int encode_terms(Plan *p, Item *s, Typed t);
int restore_terms(Plan *p, Item *s, Typed *t, int replay);
int identify(Plan *p, Item *s, int old);
int check_history(sqlite3 *db, Report *r);
int check_plan(Plan *p);
int checked_program(Plan *p, Program *out, int roles, Entry **step);
int replay_observation(Plan *p, Item *s, uint32_t kind, V face, V a, V b, int *result);
int save_item(Plan *p, Item *s);
int compare_item(Plan *p, Item *s, int old);
int check_edges(Plan *p);
int save_edges(Plan *p);
int query_terms(sqlite3 *db, const char *form, const char *arg, FILE *out, Report *r);

#endif
