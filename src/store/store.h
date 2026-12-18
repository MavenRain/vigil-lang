#ifndef VIGIL_STORE_H
#define VIGIL_STORE_H

#include <stdio.h>
#ifdef VIGIL_SOURCE_ONLY
typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;
#else
#include <sqlite3.h>
#endif

/* Every operation returns 1 on success. On failure the first diagnostic
   and its reproducible detail key are in the caller's report. */
enum { KEY_SIZE = 68 };
typedef struct {
  char code[48], name[KEY_SIZE], message[512], id[KEY_SIZE];
  unsigned checked, reused, replayed, tests, contracts, proofs, entries;
} Report;

int store_open(sqlite3 **db, const char *file, int create, Report *r);
int store_put(sqlite3 *db, const char *source, size_t size, Report *r);
int store_file(sqlite3 *db, const char *file, Report *r);
int store_preview(sqlite3 *db, const char *file, Report *r);
int store_rename(sqlite3 *db, const char *old, const char *name, Report *r);
int store_query(sqlite3 *db, const char *form, const char *arg, FILE *out, Report *r);
int store_audit(sqlite3 *db, Report *r);
int store_match_roles(sqlite3 *db, const char *file, Report *r);
int store_stamp(sqlite3 *db, char out[KEY_SIZE], Report *r);
int store_snapshot(sqlite3 *db, const char *file, Report *r);
int store_verify(sqlite3 *db, const char *file, Report *r);

#endif
