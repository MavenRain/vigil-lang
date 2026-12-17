#include "store/internal.h"

/* One name owns a stable slot. Two slots can point to one object. Edges
   remember immutable identities. Links remember the choice of name. */
#define DDL_STATE \
  "CREATE TABLE state(singleton INTEGER PRIMARY KEY CHECK(singleton=1)," \
  " revision INTEGER NOT NULL CHECK(revision>=0)) STRICT"
#define DDL_OBJECTS \
  "CREATE TABLE objects(hash TEXT PRIMARY KEY,signature TEXT NOT NULL," \
  " syntax TEXT NOT NULL,image BLOB NOT NULL,inferred INTEGER NOT NULL," \
  " obligations INTEGER NOT NULL) STRICT"
#define DDL_EDGES \
  "CREATE TABLE edges(owner TEXT REFERENCES objects(hash)," \
  " target TEXT REFERENCES objects(hash),PRIMARY KEY(owner,target)) STRICT"
#define DDL_NAMES \
  "CREATE TABLE names(slot INTEGER PRIMARY KEY CHECK(slot BETWEEN 1 AND 2048)," \
  " name TEXT NOT NULL UNIQUE,hash TEXT NOT NULL REFERENCES objects(hash)," \
  " role TEXT NOT NULL CHECK(role IN ('value','test','contract','proof'))) STRICT"
#define DDL_RECIPES \
  "CREATE TABLE recipes(slot INTEGER PRIMARY KEY REFERENCES names(slot)," \
  " source TEXT NOT NULL,graph BLOB NOT NULL,checksum TEXT NOT NULL) STRICT"
#define DDL_EXECUTIONS \
  "CREATE TABLE executions(slot INTEGER PRIMARY KEY CHECK(slot BETWEEN 1 AND 8)," \
  " claim BLOB NOT NULL CHECK(length(claim)=216)," \
  " proof BLOB NOT NULL CHECK(length(proof) BETWEEN 1 AND 2097152)) STRICT"
#define DDL_LINKS \
  "CREATE TABLE links(owner INTEGER REFERENCES names(slot)," \
  " target INTEGER REFERENCES names(slot),PRIMARY KEY(owner,target)) STRICT"
#define DDL_IDX_INCOMING "CREATE INDEX incoming ON links(target,owner)"
#define DDL_IDX_SIGNATURES "CREATE INDEX signatures ON objects(signature)"
#define DDL_TRG_FIXED_OBJECT \
  "CREATE TRIGGER fixed_object BEFORE UPDATE ON objects BEGIN " \
  "SELECT raise(ABORT,'immutable definition'); END"
#define DDL_TRG_KEEP_OBJECT \
  "CREATE TRIGGER keep_object BEFORE DELETE ON objects BEGIN " \
  "SELECT raise(ABORT,'immutable definition'); END"
#define DDL_TRG_FIXED_EDGE \
  "CREATE TRIGGER fixed_edge BEFORE UPDATE ON edges BEGIN " \
  "SELECT raise(ABORT,'immutable edge'); END"
#define DDL_TRG_KEEP_EDGE \
  "CREATE TRIGGER keep_edge BEFORE DELETE ON edges BEGIN " \
  "SELECT raise(ABORT,'immutable edge'); END"

static const char schema[] =
  "PRAGMA application_id=1447642929; PRAGMA user_version=3;"
  DDL_STATE ";"
  "INSERT INTO state VALUES(1,0);"
  DDL_OBJECTS ";"
  DDL_EDGES ";"
  DDL_NAMES ";"
  DDL_RECIPES ";"
  DDL_LINKS ";"
  DDL_IDX_INCOMING ";"
  DDL_IDX_SIGNATURES ";"
  DDL_TRG_FIXED_OBJECT ";"
  DDL_TRG_KEEP_OBJECT ";"
  DDL_TRG_FIXED_EDGE ";"
  DDL_TRG_KEEP_EDGE ";";

int fault(Report *r, const char *code, const char *name, const char *message) {
  if (!r->code[0]) {
    Digest d;
    snprintf(r->code,sizeof r->code,"%s",code);
    snprintf(r->name,sizeof r->name,"%s",name ? name : "");
    snprintf(r->message,sizeof r->message,"%s",message);
    digest_init(&d,"vigil.s3.failure");
    digest_text(&d,r->code);
    digest_text(&d,r->name);
    digest_text(&d,r->message);
    digest_finish(&d,r->id);
  }
  return 0;
}

int db_fault(sqlite3 *db, Report *r) {
  int rc = sqlite3_errcode(db) & 255;
  return fault(r,rc == SQLITE_BUSY || rc == SQLITE_LOCKED ? "BUSY" : "SQLITE",
               NULL,sqlite3_errmsg(db));
}

int execute(sqlite3 *db, const char *sql, Report *r) {
  return sqlite3_exec(db,sql,NULL,NULL,NULL) == SQLITE_OK || db_fault(db,r);
}

int prepare(sqlite3 *db, sqlite3_stmt **q, const char *sql, Report *r) {
  return sqlite3_prepare_v2(db,sql,-1,q,NULL) == SQLITE_OK || db_fault(db,r);
}

int finish(sqlite3 *db, sqlite3_stmt *q, int ok, Report *r) {
  if (!ok && !*r->code) db_fault(db,r);
  if (sqlite3_finalize(q) != SQLITE_OK) return db_fault(db,r);
  return ok;
}

int done(sqlite3 *db, sqlite3_stmt *q, int bound, Report *r) {
  return finish(db,q,bound == SQLITE_OK && sqlite3_step(q) == SQLITE_DONE,r);
}

int end_tx(sqlite3 *db, int ok, int publish, Report *r) {
  if (ok && publish && execute(db,"COMMIT",r)) return 1;
  if (!sqlite3_get_autocommit(db) && !execute(db,"ROLLBACK",r)) return 0;
  return ok && !publish;
}

static int one_of(sqlite3 *db, const char *sql, const char *a, const char *b, Report *r) {
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,sql,r)) return 0;
  int rc = sqlite3_step(q);
  int ok = 0;
  if (rc == SQLITE_ROW) {
    const unsigned char *s = sqlite3_column_text(q,0);
    if (!s) {
      int err = sqlite3_errcode(db) & 255;
      if (err != SQLITE_OK && err != SQLITE_ROW && err != SQLITE_DONE)
        db_fault(db,r);
    } else {
      int n = sqlite3_column_bytes(q,0);
      if (n >= 0) {
        size_t len = (size_t)n;
        ok = (len == strlen(a) && !memcmp(s,a,len)) ||
             (b && len == strlen(b) && !memcmp(s,b,len));
      }
      if (ok) {
        rc = sqlite3_step(q);
        ok = rc == SQLITE_DONE;
      }
    }
  }
  if (!ok && rc != SQLITE_ROW && rc != SQLITE_DONE) db_fault(db,r);
  if (!ok) fault(r,"STORE_FORMAT",NULL,"unexpected database format or journal mode");
  return finish(db,q,ok,r);
}

static int one(sqlite3 *db, const char *sql, const char *expect, Report *r) {
  return one_of(db,sql,expect,NULL,r);
}

static int col_match(sqlite3 *db, sqlite3_stmt *q, int col, const char *want, Report *r) {
  if (!want) return sqlite3_column_type(q,col) == SQLITE_NULL;
  if (sqlite3_column_type(q,col) != SQLITE_TEXT) return 0;
  const unsigned char *s = sqlite3_column_text(q,col);
  if (!s) {
    int err = sqlite3_errcode(db) & 255;
    if (err != SQLITE_OK && err != SQLITE_ROW && err != SQLITE_DONE) db_fault(db,r);
    return 0;
  }
  int n = sqlite3_column_bytes(q,col);
  return n >= 0 && (size_t)n == strlen(want) && !memcmp(s,want,(size_t)n);
}

int proof_schema(sqlite3 *db, int *enabled, Report *r) {
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"PRAGMA user_version",r)) return 0;
  int rc = sqlite3_step(q);
  sqlite3_int64 v = rc == SQLITE_ROW ? sqlite3_column_int64(q,0) : 0;
  int ok = rc == SQLITE_ROW && sqlite3_step(q) == SQLITE_DONE;
  if (ok && v != STORE_VERSION && v != 4)
    ok = fault(r,"STORE_FORMAT",NULL,"unexpected database version");
  *enabled = v == 4;
  return finish(db,q,ok,r);
}

int enable_proofs(sqlite3 *db, Report *r) {
  int active;
  if (sqlite3_get_autocommit(db))
    return fault(r,"STORE_FORMAT",NULL,"execution table requires a writer transaction");
  return proof_schema(db,&active,r) &&
         (active || (execute(db,DDL_EXECUTIONS,r) &&
                     execute(db,"PRAGMA user_version=4",r) && valid_store(db,r)));
}

static int valid_schema(sqlite3 *db, int extended, Report *r) {
  static const struct {
    const char *type, *name, *tbl, *sql;
  } want[] = {
    {"index","incoming","links",DDL_IDX_INCOMING},
    {"index","signatures","objects",DDL_IDX_SIGNATURES},
    {"index","sqlite_autoindex_edges_1","edges",NULL},
    {"index","sqlite_autoindex_links_1","links",NULL},
    {"index","sqlite_autoindex_names_1","names",NULL},
    {"index","sqlite_autoindex_objects_1","objects",NULL},
    {"table","edges","edges",DDL_EDGES},
    {"table","executions","executions",DDL_EXECUTIONS},
    {"table","links","links",DDL_LINKS},
    {"table","names","names",DDL_NAMES},
    {"table","objects","objects",DDL_OBJECTS},
    {"table","recipes","recipes",DDL_RECIPES},
    {"table","state","state",DDL_STATE},
    {"trigger","fixed_edge","edges",DDL_TRG_FIXED_EDGE},
    {"trigger","fixed_object","objects",DDL_TRG_FIXED_OBJECT},
    {"trigger","keep_edge","edges",DDL_TRG_KEEP_EDGE},
    {"trigger","keep_object","objects",DDL_TRG_KEEP_OBJECT}
  };
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"SELECT type,name,tbl_name,sql FROM main.sqlite_schema ORDER BY type,name",r))
    return 0;
  size_t count = sizeof want / sizeof want[0], i = 0;
  int rc, ok = 1;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    if (!extended && i < count && !strcmp(want[i].name,"executions")) i++;
    if (i >= count ||
        !col_match(db,q,0,want[i].type,r) ||
        !col_match(db,q,1,want[i].name,r) ||
        !col_match(db,q,2,want[i].tbl,r) ||
        !col_match(db,q,3,want[i].sql,r)) {
      ok = 0;
      break;
    }
    i++;
  }
  if (rc != SQLITE_ROW && rc != SQLITE_DONE) {
    ok = 0;
    db_fault(db,r);
  }
  if (ok && i != count) ok = 0;
  if (!ok) fault(r,"STORE_FORMAT",NULL,"unexpected database format or journal mode");
  return finish(db,q,ok,r);
}

int valid_path(const char *path, Report *r) {
  if (!path || !*path || !strcmp(path,":memory:") || !strncmp(path,"file:",5))
    return fault(r,"IO",NULL,"choose a database file");
  return 1;
}

int valid_store(sqlite3 *db, Report *r) {
  int extended;
  return one(db,"PRAGMA application_id","1447642929",r) &&
         proof_schema(db,&extended,r) &&
         valid_schema(db,extended,r) &&
         one(db,"SELECT count(*) FROM state","1",r) &&
         one(db,"SELECT count(*) FROM state WHERE singleton=1 "
                "AND typeof(revision)='integer' AND revision>=0","1",r);
}

int integrity(sqlite3 *db, Report *r) {
  return valid_store(db,r) && one(db,"PRAGMA integrity_check","ok",r) &&
         one(db,"SELECT count(*) FROM pragma_foreign_key_check","0",r);
}

static int journal_ok(sqlite3 *db, int wal, Report *r) {
  return wal ? one(db,"PRAGMA journal_mode=WAL","wal",r) :
               one_of(db,"PRAGMA journal_mode","wal","delete",r);
}

int open_store(sqlite3 **out, const char *file, int create, int wal, Report *r) {
  memset(r,0,sizeof *r);
  *out = NULL;
  if (!valid_path(file,r)) return 0;
  sqlite3 *db = NULL;
  int flags = SQLITE_OPEN_READWRITE | (create ? SQLITE_OPEN_CREATE : 0);
  int ok = sqlite3_open_v2(file,&db,flags,NULL) == SQLITE_OK;
  if (!ok) fault(r,"IO",NULL,db ? sqlite3_errmsg(db) : "cannot open database");
  if (ok && sqlite3_db_readonly(db,"main") != 0)
    ok = fault(r,"IO",NULL,"database is read-only");
  if (ok) {
    sqlite3_limit(db,SQLITE_LIMIT_LENGTH,4*MAX_IMAGE);
    ok = execute(db,"PRAGMA foreign_keys=ON; PRAGMA trusted_schema=OFF;"
                    " PRAGMA synchronous=FULL; PRAGMA wal_autocheckpoint=1000;"
                    " PRAGMA cache_size=-8192",r);
  }
  if (ok && create) {
    ok = one(db,"SELECT count(*) FROM main.sqlite_schema","0",r) &&
         one(db,"PRAGMA journal_mode=WAL","wal",r) &&
         execute(db,"BEGIN IMMEDIATE",r);
    if (ok) ok = end_tx(db,execute(db,schema,r),1,r);
  }
  if (ok) ok = valid_store(db,r) && journal_ok(db,wal,r);
  if (!ok) {
    if (db && sqlite3_close(db) != SQLITE_OK) return db_fault(db,r);
    return 0;
  }
  *out = db;
  return 1;
}

int store_open(sqlite3 **out, const char *file, int create, Report *r) {
  return open_store(out,file,create,1,r);
}

static int initial(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

int valid_name(const char *s) {
  static const char *const keywords[] = {"def","rec","fun","family","axiom","Type","Sigma"};
  if (!s || !initial(*s) || strlen(s) >= 64 || kernel_reserved(s)) return 0;
  for (size_t i=0;i<sizeof keywords/sizeof keywords[0];i++)
    if (!strcmp(s,keywords[i])) return 0;
  for (size_t i=1;s[i];i++)
    if (!initial(s[i]) && (s[i]<'0' || s[i]>'9') && s[i]!=39) return 0;
  return 1;
}

int advance(sqlite3 *db, Report *r) {
  if (!execute(db,"UPDATE state SET revision=revision+1",r)) return 0;
  return sqlite3_changes(db) == 1 || fault(r,"STORE_CONTENT",NULL,"missing revision update");
}

int store_rename(sqlite3 *db, const char *old, const char *name, Report *r) {
  memset(r,0,sizeof *r);
  if (!valid_name(old))
    return fault(r,"REFUSE_NAME",old,"invalid name or reserved word");
  if (!valid_name(name))
    return fault(r,"REFUSE_NAME",name,"invalid name or reserved word");
  if (!strcmp(old,name))
    return fault(r,"REFUSE_NAME",name,"destination name equals source name");
  if (!execute(db,"BEGIN IMMEDIATE",r)) return 0;
  sqlite3_stmt *q = NULL;
  int ok = prepare(db,&q,"UPDATE OR IGNORE names SET name=?1 WHERE name=?2",r);
  if (ok) {
    int rc = sqlite3_bind_text(q,1,name,-1,SQLITE_STATIC);
    if (rc == SQLITE_OK) rc = sqlite3_bind_text(q,2,old,-1,SQLITE_STATIC);
    ok = done(db,q,rc,r);
  }
  if (ok && sqlite3_changes(db) != 1)
    ok = fault(r,"REFUSE_NAME",old,"missing source name or occupied destination");
  if (ok) ok = proof_rename(db,old,name,r) && advance(db,r);
  return end_tx(db,ok,1,r);
}

static int query(sqlite3 *db, const char *form, const char *arg, FILE *out, Report *r) {
  if (!form || !out) return fault(r,"USAGE",NULL,"unknown query");
  if (!strcmp(form,"signature") || !strcmp(form,"type"))
    return query_terms(db,form,arg,out,r);
  const char *sql = NULL;
  if (!strcmp(form,"id")) sql = "SELECT hash FROM names WHERE slot=?1";
  if (!strcmp(form,"role")) sql = "SELECT role FROM names WHERE slot=?1";
  if (!strcmp(form,"callers"))
    sql = "SELECT n.name FROM links l JOIN names n ON n.slot=l.owner "
          "WHERE l.target=?1 ORDER BY n.name";
  if (!strcmp(form,"dependents"))
    sql = "WITH RECURSIVE reach(s) AS (SELECT owner FROM links WHERE target=?1 "
          "UNION SELECT owner FROM links JOIN reach ON target=s) "
          "SELECT name FROM reach JOIN names ON slot=s ORDER BY name";
  if (!sql) return fault(r,"USAGE",NULL,"unknown query");
  if (!arg) return fault(r,"NAME_UNKNOWN",NULL,"no such definition");
  sqlite3_stmt *q = NULL;
  if (!prepare(db,&q,"SELECT slot FROM names WHERE name=?1",r)) return 0;
  int rc = sqlite3_bind_text(q,1,arg,-1,SQLITE_STATIC);
  if (rc == SQLITE_OK) rc = sqlite3_step(q);
  int slot = 0, ok = 0;
  if (rc == SQLITE_ROW) {
    if (sqlite3_column_type(q,0) == SQLITE_INTEGER) {
      sqlite3_int64 raw = sqlite3_column_int64(q,0);
      if (raw >= 1 && raw <= MAX_DEFS) {
        slot = (int)raw;
        rc = sqlite3_step(q);
        ok = rc == SQLITE_DONE;
        if (rc == SQLITE_ROW) fault(r,"STORE_FORMAT",arg,"malformed query slot");
      } else {
        fault(r,"STORE_FORMAT",arg,"malformed query slot");
      }
    } else {
      fault(r,"STORE_FORMAT",arg,"malformed query slot");
    }
  } else if (rc == SQLITE_DONE) {
    fault(r,"NAME_UNKNOWN",arg,"no such definition");
  }
  if (!finish(db,q,ok,r) || !prepare(db,&q,sql,r)) return 0;
  int one_row = !strcmp(form,"id") || !strcmp(form,"role");
  int rows = 0;
  char single[KEY_SIZE];
  single[0] = '\0';
  rc = sqlite3_bind_int(q,1,slot);
  if (rc == SQLITE_OK) {
    while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
      if (one_row && rows) {
        fault(r,"STORE_FORMAT",arg,"duplicate query result");
        break;
      }
      rows = 1;
      if (sqlite3_column_type(q,0) != SQLITE_TEXT) {
        fault(r,"STORE_FORMAT",arg,"malformed query result");
        break;
      }
      const unsigned char *s = sqlite3_column_text(q,0);
      if (!s) {
        int err = sqlite3_errcode(db) & 255;
        if (err != SQLITE_OK && err != SQLITE_ROW && err != SQLITE_DONE)
          db_fault(db,r);
        else fault(r,"STORE_FORMAT",arg,"malformed query result");
        break;
      }
      int n = sqlite3_column_bytes(q,0);
      if (n <= 0 || memchr(s,0,(size_t)n)) {
        fault(r,"STORE_FORMAT",arg,"malformed query result");
        break;
      }
      if (one_row) {
        if ((size_t)n >= sizeof single) {
          fault(r,"STORE_FORMAT",arg,"malformed query result");
          break;
        }
        memcpy(single,s,(size_t)n);
        single[n] = '\0';
      } else if (fprintf(out,"%s\n",(const char *)s) < 0) {
        fault(r,"IO",arg,"cannot print query result");
        break;
      }
    }
  }
  ok = rc == SQLITE_DONE;
  if (ok && one_row && !rows)
    ok = fault(r,"STORE_FORMAT",arg,"missing query result");
  if (ok && one_row && fprintf(out,"%s\n",single) < 0)
    ok = fault(r,"IO",arg,"cannot print query result");
  return finish(db,q,ok,r);
}

int store_query(sqlite3 *db, const char *form, const char *arg, FILE *out, Report *r) {
  memset(r,0,sizeof *r);
  if (!execute(db,"BEGIN",r)) return 0;
  int ok = query(db,form,arg,out,r);
  if (ok && fflush(out)) ok = fault(r,"IO",arg,"cannot flush query");
  return end_tx(db,ok,0,r);
}
