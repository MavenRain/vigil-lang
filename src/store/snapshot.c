#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include "store/internal.h"

/* A logical stamp covers history, active bindings, the exact saved
   derivations and the schema. Page placement and journal mode may differ. */
int stamp(sqlite3 *db, char out[KEY_SIZE], Report *r) {
  static const char *const tables[] = {
    "SELECT type,name,tbl_name,sql FROM sqlite_schema WHERE sql IS NOT NULL ORDER BY type,name",
    "SELECT * FROM state ORDER BY singleton",
    "SELECT * FROM objects ORDER BY hash",
    "SELECT * FROM edges ORDER BY owner,target",
    "SELECT * FROM names ORDER BY slot",
    "SELECT * FROM recipes ORDER BY slot",
    "SELECT * FROM links ORDER BY owner,target",
    "SELECT slot,claim,proof FROM executions ORDER BY slot"
  };
  int extended;
  if (!proof_schema(db,&extended,r)) return 0;
  size_t count = sizeof tables/sizeof tables[0];
  if (!extended) count--;
  Digest d;
  digest_init(&d,"vigil.s3.snapshot");
  for (size_t i=0;i<count;i++) {
    sqlite3_stmt *q = NULL;
    if (!prepare(db,&q,tables[i],r)) return 0;
    digest_text(&d,tables[i]);
    int rc;
    while ((rc=sqlite3_step(q)) == SQLITE_ROW) {
      digest_text(&d,"row");
      for (int j=0;j<sqlite3_column_count(q);j++) {
        int type = sqlite3_column_type(q,j);
        if (type != SQLITE_INTEGER && type != SQLITE_TEXT && type != SQLITE_BLOB) {
          fault(r,"STORE_FORMAT",NULL,"invalid stamp field");
          break;
        }
        unsigned char kind = (unsigned char)type;
        const void *v = type == SQLITE_BLOB ? sqlite3_column_blob(q,j) :
                                              sqlite3_column_text(q,j);
        if (!v) {
          int err = sqlite3_errcode(db) & 255;
          if (err != SQLITE_OK && err != SQLITE_ROW && err != SQLITE_DONE)
            db_fault(db,r);
          else fault(r,"STORE_FORMAT",NULL,"invalid stamp field");
          break;
        }
        int n = sqlite3_column_bytes(q,j);
        if (n<=0 || (type == SQLITE_TEXT && memchr(v,0,(size_t)n))) {
          fault(r,"STORE_FORMAT",NULL,"invalid stamp field");
          break;
        }
        digest_field(&d,&kind,1);
        digest_field(&d,v,(size_t)n);
      }
      if (*r->code) break;
    }
    if (!finish(db,q,rc == SQLITE_DONE,r)) return 0;
  }
  digest_finish(&d,out);
  return 1;
}

int store_stamp(sqlite3 *db, char out[KEY_SIZE], Report *r) {
  memset(r,0,sizeof *r);
  int own = sqlite3_get_autocommit(db);
  if (own && !execute(db,"BEGIN",r)) return 0;
  int ok = stamp(db,out,r);
  return own ? end_tx(db,ok,0,r) : ok;
}

enum { PATH_CAP = 4096 };

static int clear_paths(const char *path, int include_main, Report *r) {
  static const char *const suffix[] = {"","-wal","-shm","-journal"};
  for (int i=include_main ? 0 : 1;i<4;i++) {
    char file[PATH_CAP];
    struct stat st;
    int n = snprintf(file,sizeof file,"%s%s",path,suffix[i]);
    if (n < 0 || (size_t)n >= sizeof file)
      return fault(r,"IO",NULL,"snapshot path too long");
    if (!lstat(file,&st) || errno != ENOENT)
      return fault(r,"IO",NULL,"snapshot destination or sidecar already exists");
  }
  return 1;
}

static int check_copy(const char *file, const char *expected, Report *r) {
  if (!clear_paths(file,0,r)) return 0;
  struct stat st;
  if (lstat(file,&st) || !S_ISREG(st.st_mode))
    return fault(r,"IO",NULL,"snapshot must be one regular file");
  FILE *f = fopen(file,"rb");
  if (!f) return fault(r,"IO",NULL,"cannot open snapshot");
  unsigned char head[20];
  int ok = fread(head,1,sizeof head,f) == sizeof head && !ferror(f) &&
           head[18] == 1 && head[19] == 1;
  if (fclose(f) || !ok)
    return fault(r,"STORE_FORMAT",NULL,"expected a closed rollback journal database");
  sqlite3 *copy = NULL;
  int rc = sqlite3_open_v2(file,&copy,SQLITE_OPEN_READONLY | SQLITE_OPEN_NOFOLLOW,NULL);
  if (rc != SQLITE_OK) {
    if (copy && sqlite3_close(copy) != SQLITE_OK) return db_fault(copy,r);
    return fault(r,"IO",NULL,"cannot reopen snapshot read-only");
  }
  sqlite3_limit(copy,SQLITE_LIMIT_LENGTH,4*MAX_IMAGE);
  char actual[KEY_SIZE];
  ok = execute(copy,"PRAGMA trusted_schema=OFF; BEGIN",r);
  if (ok) {
    ok = audit(copy,r) && stamp(copy,actual,r);
    if (ok && strcmp(expected,actual))
      ok = fault(r,"STALE",NULL,"snapshot differs from the pinned transaction");
    ok = end_tx(copy,ok,0,r);
  }
  if (sqlite3_close(copy) != SQLITE_OK) return db_fault(copy,r);
  return ok && clear_paths(file,0,r);
}

int store_verify(sqlite3 *db, const char *file, Report *r) {
  memset(r,0,sizeof *r);
  if (!valid_path(file,r)) return 0;
  if (!execute(db,"BEGIN",r)) return 0;
  char expected[KEY_SIZE];
  int ok = stamp(db,expected,r) && check_copy(file,expected,r);
  return end_tx(db,ok,0,r);
}

static int remove_temp(const char *path, Report *r) {
  static const char *const suffix[] = {"","-wal","-shm","-journal"};
  int ok = 1;
  for (int i=0;i<4;i++) {
    char buf[PATH_CAP];
    int n = snprintf(buf,sizeof buf,"%s%s",path,suffix[i]);
    if (n < 0 || (size_t)n >= sizeof buf) {
      ok = fault(r,"IO",NULL,"cannot release temporary snapshot");
      continue;
    }
    if (unlink(buf) && (i == 0 || errno != ENOENT))
      ok = fault(r,"IO",NULL,"cannot release temporary snapshot");
  }
  return ok;
}

static int backup(sqlite3 *src, const char *path, Report *r) {
  sqlite3 *dst = NULL;
  int ok = sqlite3_open_v2(path,&dst,SQLITE_OPEN_READWRITE | SQLITE_OPEN_NOFOLLOW,NULL)
           == SQLITE_OK;
  if (!ok) fault(r,"IO",NULL,"cannot open snapshot output");
  /* No other connection needs this private output. Exclusive locking
     avoids an on-disk shared memory file during the WAL header change. */
  if (ok) ok = execute(dst,"PRAGMA locking_mode=EXCLUSIVE",r);
  if (ok) {
    sqlite3_backup *b = sqlite3_backup_init(dst,"main",src,"main");
    if (b) {
      int rc = sqlite3_backup_step(b,-1);
      int result = sqlite3_backup_finish(b);
      ok = rc == SQLITE_DONE && result == SQLITE_OK;
    } else ok = 0;
    if (!ok) fault(r,"BACKUP",NULL,"backup did not finish");
  }
  if (ok) ok = execute(dst,"PRAGMA journal_mode=DELETE",r);
  if (dst && sqlite3_close(dst) != SQLITE_OK) return db_fault(dst,r);
  return ok;
}

int store_snapshot(sqlite3 *db, const char *file, Report *r) {
  memset(r,0,sizeof *r);
  if (!valid_path(file,r)) return 0;
  if (strlen(file) > (size_t)PATH_CAP - sizeof(".vigil-XXXXXX-journal"))
    return fault(r,"IO",NULL,"snapshot path too long");
  if (!clear_paths(file,1,r)) return 0;
  char tmp[PATH_CAP], expected[KEY_SIZE];
  int n = snprintf(tmp,sizeof tmp,"%s.vigil-XXXXXX",file);
  if (n<=0 || (size_t)n>=sizeof tmp) return fault(r,"IO",NULL,"snapshot path too long");
  int fd = mkstemp(tmp);
  if (fd < 0) return fault(r,"IO",NULL,"cannot reserve snapshot output");
  int ok = !close(fd) || fault(r,"IO",NULL,"cannot close temporary file");
  if (ok) ok = execute(db,"BEGIN",r);
  if (ok) {
    /* The first read here pins a WAL end mark for the entire backup. */
    ok = stamp(db,expected,r) && backup(db,tmp,r) && check_copy(tmp,expected,r);
    ok = end_tx(db,ok,0,r);
  }
  if (ok) ok = clear_paths(file,1,r);
  if (ok && link(tmp,file)) ok = fault(r,"IO",NULL,"cannot install snapshot without overwrite");
  if (!remove_temp(tmp,r)) return 0;
  return ok;
}
