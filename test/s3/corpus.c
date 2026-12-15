/* The store must retain the S2 admission boundary after resolution,
   compilation, reopening, reuse and independent checking of a backup. */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "store/store.h"

/* These are private test databases. Ask SQLite to checkpoint and end
   WAL mode before closing the last handle. Some systems retain the
   empty WAL and its shared memory file on a normal close. */
static int discard(sqlite3 *db, const char *live, int strict) {
  static const char *const suffix[] = {"-wal","-shm","-journal"};
  int ok = 1;
  if (db) {
    if (sqlite3_exec(db,"PRAGMA wal_checkpoint(TRUNCATE); PRAGMA journal_mode=DELETE",
                     NULL,NULL,NULL) != SQLITE_OK)
      ok = 0;
    if (sqlite3_close(db) != SQLITE_OK) ok = 0;
  } else if (strict) {
    ok = 0;
  }
  char side[96];
  struct stat st;
  for (size_t i=0;i<sizeof suffix/sizeof suffix[0];i++) {
    int n = snprintf(side,sizeof side,"%s%s",live,suffix[i]);
    if (n<=0 || (size_t)n>=sizeof side) {
      ok = 0;
      continue;
    }
    if (lstat(side,&st)) {
      if (errno != ENOENT) ok = 0;
    } else {
      if (strict && !i && st.st_size) ok = 0;
      if (unlink(side) && errno != ENOENT) ok = 0;
    }
  }
  if (unlink(live) && (strict || errno != ENOENT)) ok = 0;
  return ok;
}

static int positive(const char *file, const char *live, const char *copy) {
  Report r = {0};
  sqlite3 *db = NULL;
  int ok = store_open(&db,live,1,&r) && store_file(db,file,&r);
  unsigned initial = r.checked;
  if (db && sqlite3_close(db) != SQLITE_OK) ok = 0;
  db = NULL;
  if (ok) ok = store_open(&db,live,0,&r);
  if (ok) {
    FILE *out = tmpfile();
    if (!out) ok = 0;
    else {
      ok = store_query(db,"signature","Nat",out,&r);
      if (fclose(out)) ok = 0;
    }
  }
  if (ok) ok = store_snapshot(db,copy,&r) && r.checked == initial;
  if (!ok) fprintf(stderr,"FAIL %s %s %s %s\n",file,r.code,r.name,r.message);
  else if (printf("ok %s definitions=%u entries=%u\n",file,initial,r.entries)<0) ok = 0;
  int cleaned = discard(db,live,ok);
  if (unlink(copy) && (ok || errno != ENOENT)) cleaned = 0;
  return ok && cleaned;
}

static int negative(const char *live) {
  Report r = {0};
  char file[96], code[64], path[160];
  sqlite3 *db = NULL;
  if (!store_open(&db,live,1,&r)) {
    (void)discard(NULL,live,0);
    return 0;
  }
  FILE *f = fopen("test/s2/refuse/expect.txt","rb");
  int n = 0, ok = f != NULL;
  while (f && fscanf(f,"%95s %63s",file,code)==2) {
    int len = snprintf(path,sizeof path,"test/s2/refuse/%s",file);
    if (len<=0 || (size_t)len>=sizeof path) {
      ok = 0;
      break;
    }
    if (store_file(db,path,&r) || strcmp(code,r.code)) {
      fprintf(stderr,"FAIL %s expected %s got %s %s %s\n",file,code,r.code,r.name,r.message);
      ok = 0;
    }
    n++;
  }
  if (f) {
    if (!feof(f) || ferror(f)) ok = 0;
    if (fclose(f)) ok = 0;
  }
  if (ok) ok = n == 100 && store_audit(db,&r) && !r.checked;
  int cleaned = discard(db,live,ok);
  return ok && cleaned && printf("ok %d S2 refusal diagnostics, empty store\n",n)>=0;
}

int main(int argc, char **argv) {
  char root[] = "build/corpus.XXXXXX", live[64], copy[64];
  if (argc < 42 || !mkdtemp(root)) return 1;
  if (snprintf(live,sizeof live,"%s/live",root)<=0 ||
      snprintf(copy,sizeof copy,"%s/copy",root)<=0) return 1;
  int ok = negative(live);
  for (int i=1;i<argc;i++) if (!positive(argv[i],live,copy)) ok = 0;
  if (rmdir(root)) {
    perror(root);
    ok = 0;
  }
  if (fflush(stdout)) ok = 0;
  return ok ? 0 : 1;
}
