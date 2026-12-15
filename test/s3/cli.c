/* Exercise the build/store CLI binary end to end via fork and execv. */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { BIG_SOURCE = 1048577 };

typedef struct {
  int status;
  char out[8192];
  char err[8192];
} CliRes;

static const char *bin_path;
static char out_file[256], err_file[256];
static int cli_checks;

static int expect(int result, int line, const char *what, const CliRes *res) {
  ++cli_checks;
  if (!result) {
    fprintf(stderr,"cli.c line %d, %s failed",line,what);
    if (res) fprintf(stderr," (exit=%d out=[%s] err=[%s])",res->status,res->out,res->err);
    fprintf(stderr,"\n");
  }
  return result;
}

#define CHECK(e) do { if (!expect((e),__LINE__,#e,NULL)) return 0; } while (0)
#define CHECK_RES(e,res) do { if (!expect((e),__LINE__,#e,(res))) return 0; } while (0)

static int read_file_buf(const char *fpath, char *buf, size_t cap) {
  FILE *f = fopen(fpath,"rb");
  if (!f) return 0;
  size_t n = fread(buf,1,cap-1,f);
  int ferr = ferror(f);
  if (fclose(f) || ferr) return 0;
  buf[n] = '\0';
  return 1;
}

static int write_file_buf(const char *fpath, const char *data, size_t len) {
  FILE *f = fopen(fpath,"wb");
  if (!f) return 0;
  size_t n = fwrite(data,1,len,f);
  return fclose(f) == 0 && n == len;
}

static int run_cli(CliRes *res, const char *a1, const char *a2,
                   const char *a3, const char *a4, const char *a5) {
  const char *raw[6] = {bin_path, a1, a2, a3, a4, a5};
  char argbuf[6][300];
  char *av[7];
  size_t count = 0;
  memset(res,0,sizeof *res);
  res->status = -1;
  for (size_t i=0;i<6 && raw[i];i++) {
    int n = snprintf(argbuf[i],sizeof argbuf[i],"%s",raw[i]);
    if (n < 0 || (size_t)n >= sizeof argbuf[i]) return 0;
    av[count++] = argbuf[i];
  }
  av[count] = NULL;
  if (fflush(stdout) || fflush(stderr)) return 0;
  pid_t child = fork();
  if (child < 0) return 0;
  if (child == 0) {
    int fd_out = open(out_file,O_WRONLY | O_CREAT | O_TRUNC,0600);
    if (fd_out < 0 || dup2(fd_out,STDOUT_FILENO) < 0 ||
        (fd_out != STDOUT_FILENO && close(fd_out) < 0)) _exit(126);
    int fd_err = open(err_file,O_WRONLY | O_CREAT | O_TRUNC,0600);
    if (fd_err < 0 || dup2(fd_err,STDERR_FILENO) < 0 ||
        (fd_err != STDERR_FILENO && close(fd_err) < 0)) _exit(126);
    execv(bin_path,av);
    _exit(127);
  }
  int wstat = 0;
  pid_t got;
  do {
    got = waitpid(child,&wstat,0);
  } while (got < 0 && errno == EINTR);
  if (got != child || !WIFEXITED(wstat)) return 0;
  res->status = WEXITSTATUS(wstat);
  return read_file_buf(out_file,res->out,sizeof res->out) &&
         read_file_buf(err_file,res->err,sizeof res->err);
}

static int absent(const char *fpath) {
  struct stat st;
  return lstat(fpath,&st) != 0 && errno == ENOENT;
}

static int is_delete_snapshot(const char *dbfile) {
  static const char *const side[] = {"-wal","-shm","-journal"};
  FILE *f = fopen(dbfile,"rb");
  if (!f) return 0;
  unsigned char head[20];
  int ok = fread(head,1,sizeof head,f) == sizeof head && !ferror(f) &&
           head[18] == 1 && head[19] == 1;
  if (fclose(f) || !ok) return 0;
  for (size_t i=0;i<sizeof side/sizeof side[0];i++) {
    char buf[300];
    int n = snprintf(buf,sizeof buf,"%s%s",dbfile,side[i]);
    if (n <= 0 || (size_t)n >= sizeof buf || !absent(buf)) return 0;
  }
  return 1;
}

static int unlink_if(const char *fpath) {
  return !unlink(fpath) || errno == ENOENT;
}

static int remove_db(const char *dbfile) {
  static const char *const suffix[] = {"","-wal","-shm","-journal"};
  int ok = 1;
  for (size_t i=0;i<sizeof suffix/sizeof suffix[0];i++) {
    char buf[300];
    int n = snprintf(buf,sizeof buf,"%s%s",dbfile,suffix[i]);
    if (n <= 0 || (size_t)n >= sizeof buf || !unlink_if(buf)) ok = 0;
  }
  return ok;
}

static int cleanup(const char *root) {
  static const char *const dbs[] = {"live.db","snap.db","missing.db"};
  static const char *const files[] = {
    "fail.lang","valid.lang","suc.lang","big.lang","stdout.txt","stderr.txt"
  };
  int ok = 1;
  for (size_t i=0;i<sizeof dbs/sizeof dbs[0];i++) {
    char buf[256];
    int n = snprintf(buf,sizeof buf,"%s/%s",root,dbs[i]);
    if (n <= 0 || (size_t)n >= sizeof buf || !remove_db(buf)) ok = 0;
  }
  for (size_t i=0;i<sizeof files/sizeof files[0];i++) {
    char buf[256];
    int n = snprintf(buf,sizeof buf,"%s/%s",root,files[i]);
    if (n <= 0 || (size_t)n >= sizeof buf || !unlink_if(buf)) ok = 0;
  }
  if (rmdir(root)) {
    perror(root);
    ok = 0;
  }
  return ok;
}

static int starts_with(const char *s, const char *prefix) {
  return !strncmp(s,prefix,strlen(prefix));
}

static int run_tests(const char *root) {
  char live_db[256], snap_db[256], miss_db[256];
  char fail_lang[256], valid_lang[256], suc_lang[256], big_lang[256];
  CHECK(snprintf(out_file,sizeof out_file,"%s/stdout.txt",root) > 0);
  CHECK(snprintf(err_file,sizeof err_file,"%s/stderr.txt",root) > 0);
  CHECK(snprintf(live_db,sizeof live_db,"%s/live.db",root) > 0);
  CHECK(snprintf(snap_db,sizeof snap_db,"%s/snap.db",root) > 0);
  CHECK(snprintf(miss_db,sizeof miss_db,"%s/missing.db",root) > 0);
  CHECK(snprintf(fail_lang,sizeof fail_lang,"%s/fail.lang",root) > 0);
  CHECK(snprintf(valid_lang,sizeof valid_lang,"%s/valid.lang",root) > 0);
  CHECK(snprintf(suc_lang,sizeof suc_lang,"%s/suc.lang",root) > 0);
  CHECK(snprintf(big_lang,sizeof big_lang,"%s/big.lang",root) > 0);

  CliRes res;
  /* Too few arguments. */
  CHECK(run_cli(&res,NULL,NULL,NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && strstr(res.err,"store init|put|") != NULL,&res);
  CHECK(run_cli(&res,"init",NULL,NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && strstr(res.err,"store init|put|") != NULL,&res);

  /* Bogus verb and invalid arity must exit 2 USAGE without creating DB. */
  CHECK(run_cli(&res,"bogus",miss_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store USAGE "),&res);
  CHECK(absent(miss_db));
  CHECK(run_cli(&res,"init",miss_db,"extra",NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store USAGE "),&res);
  CHECK(absent(miss_db));

  /* init, stamp, put, audit. */
  CHECK(run_cli(&res,"init",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  char stamp0[128], stamp1[128];
  CHECK(run_cli(&res,"stamp",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"t3-") && strlen(res.out) == 68,&res);
  strcpy(stamp0,res.out);
  CHECK(run_cli(&res,"put",live_db,"test/s3/base.lang",NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok checked=11 ") &&
            strstr(res.out,"tests=1 contracts=1 proofs=2") != NULL,&res);
  CHECK(run_cli(&res,"stamp",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"t3-") && strlen(res.out) == 68,&res);
  strcpy(stamp1,res.out);
  CHECK(strcmp(stamp0,stamp1) != 0);
  CHECK(run_cli(&res,"audit",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok checked=11 "),&res);

  /* All 6 query forms: type, callers, dependents, signature, id, role. */
  CHECK(run_cli(&res,"query",live_db,"type","calc__charge",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"Nat -> Nat\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"callers","core__rate",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"calc__charge\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"dependents","calc__charge",NULL));
  CHECK_RES(res.status == 0 &&
            !strcmp(res.out,"api__bill\nqa__contract_cap\nqa__open\n"
                            "qa__proof_prices\nqa__test_example\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"signature","Nat -> Nat",NULL));
  CHECK_RES(res.status == 0 &&
            !strcmp(res.out,"api__bill\ncalc__charge\nlocal__shadow\nother__charge\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"id","calc__charge",NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"t3-") && strlen(res.out) == 68,&res);
  CHECK(run_cli(&res,"query",live_db,"role","qa__contract_cap",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"contract\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"role","qa__test_example",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"test\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"role","qa__proof_prices",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"proof\n"),&res);
  CHECK(run_cli(&res,"query",live_db,"role","calc__charge",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"value\n"),&res);

  /* Failed put and detail (matching + mismatched ID) on live.db. */
  const char *fail_src = "def core__rate : Nat := 2\n";
  const char *valid_src = "def extra__ok : Nat := 9\n";
  CHECK(write_file_buf(fail_lang,fail_src,strlen(fail_src)));
  CHECK(write_file_buf(valid_lang,valid_src,strlen(valid_src)));
  CHECK(run_cli(&res,"put",live_db,fail_lang,NULL,NULL));
  char dcode[48], dname[68], fail_id[68];
  CHECK_RES(res.status == 1 &&
            sscanf(res.err,"store %47s %67s %67s",dcode,dname,fail_id) == 3 &&
            !strcmp(dcode,"TEST_FALSE") && !strcmp(dname,"qa__test_example") &&
            starts_with(fail_id,"t3-") && strlen(fail_id) == 67,&res);
  CHECK(run_cli(&res,"stamp",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,stamp1),&res);
  CHECK(run_cli(&res,"detail",live_db,fail_lang,fail_id,NULL));
  CHECK_RES(res.status == 0 && strstr(res.out,fail_id) != NULL &&
            strstr(res.out,"TEST_FALSE") != NULL &&
            strstr(res.out,"qa__test_example") != NULL &&
            strstr(res.out,"before failure checked=") != NULL,&res);
  CHECK(run_cli(&res,"detail",live_db,fail_lang,
                "t3-0000000000000000000000000000000000000000000000000000000000000000",NULL));
  CHECK_RES(res.status == 1 && starts_with(res.err,"store DETAIL "),&res);
  CHECK(run_cli(&res,"detail",live_db,valid_lang,fail_id,NULL));
  CHECK_RES(res.status == 1 && starts_with(res.err,"store DETAIL "),&res);
  CHECK(run_cli(&res,"stamp",live_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,stamp1),&res);

  /* snapshot, verify, audit on DELETE-mode snapshot. */
  CHECK(run_cli(&res,"snapshot",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  CHECK(is_delete_snapshot(snap_db));
  CHECK(run_cli(&res,"verify",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  CHECK(run_cli(&res,"audit",snap_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  CHECK(is_delete_snapshot(snap_db));

  /* Invalid arity on snap.db must exit 2 USAGE without mutating DELETE mode. */
  CHECK(run_cli(&res,"put",snap_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store USAGE "),&res);
  CHECK(run_cli(&res,"rename",snap_db,"core__rate",NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store USAGE "),&res);
  CHECK(run_cli(&res,"detail",snap_db,fail_lang,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store USAGE "),&res);
  CHECK(is_delete_snapshot(snap_db));
  CHECK(run_cli(&res,"verify",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);

  /* detail on snap.db (matching failure and valid edit with wrong ID)
     must preserve DELETE mode (header 1,1, no sidecars) and verify. */
  CHECK(run_cli(&res,"detail",snap_db,fail_lang,fail_id,NULL));
  CHECK_RES(res.status == 0 && strstr(res.out,fail_id) != NULL &&
            strstr(res.out,"TEST_FALSE") != NULL,&res);
  CHECK(is_delete_snapshot(snap_db));
  CHECK(run_cli(&res,"verify",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  CHECK(run_cli(&res,"detail",snap_db,valid_lang,"wrong_id",NULL));
  CHECK_RES(res.status == 1 && starts_with(res.err,"store DETAIL "),&res);
  CHECK(is_delete_snapshot(snap_db));
  CHECK(run_cli(&res,"verify",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);

  /* detail on read-only snapshot or missing input must report IO (exit 2),
     not mask the error as DETAIL. */
  CHECK(chmod(snap_db,0444) == 0);
  int ro_ran = run_cli(&res,"detail",snap_db,fail_lang,fail_id,NULL);
  int ro_restored = chmod(snap_db,0644) == 0;
  CHECK(ro_ran && ro_restored);
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(is_delete_snapshot(snap_db));
  CHECK(run_cli(&res,"detail",live_db,miss_db,fail_id,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);

  /* rename and subsequent put update; verify now reports STALE for old snap. */
  CHECK(run_cli(&res,"rename",live_db,"core__rate","prices__unit",NULL));
  CHECK_RES(res.status == 0 && starts_with(res.out,"ok "),&res);
  CHECK(run_cli(&res,"query",live_db,"callers","prices__unit",NULL));
  CHECK_RES(res.status == 0 && !strcmp(res.out,"calc__charge\n"),&res);
  CHECK(run_cli(&res,"verify",live_db,snap_db,NULL,NULL));
  CHECK_RES(res.status == 1 && starts_with(res.err,"store STALE "),&res);
  const char *suc_src = "def prices__unit : Nat := suc 0\n";
  CHECK(write_file_buf(suc_lang,suc_src,strlen(suc_src)));
  CHECK(run_cli(&res,"put",live_db,suc_lang,NULL,NULL));
  CHECK_RES(res.status == 0 && strstr(res.out,"reused=2") != NULL,&res);

  /* File > 1 MiB must exit 2 with IO_SIZE. */
  char *huge = malloc(BIG_SOURCE);
  CHECK(huge != NULL);
  memset(huge,' ',BIG_SOURCE);
  int wrote_big = write_file_buf(big_lang,huge,BIG_SOURCE);
  free(huge);
  CHECK(wrote_big);
  CHECK(run_cli(&res,"put",live_db,big_lang,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO_SIZE "),&res);
  CHECK(run_cli(&res,"detail",live_db,big_lang,fail_id,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO_SIZE "),&res);

  /* Reject :memory:, empty, and file: paths with exit 2 and IO. */
  char uri_db[280], uri_plain[256];
  CHECK(snprintf(uri_plain,sizeof uri_plain,"%s/uri-bad.db",root) > 0);
  CHECK(snprintf(uri_db,sizeof uri_db,"file:%s",uri_plain) > 0);
  CHECK(run_cli(&res,"snapshot",live_db,":memory:",NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"snapshot",live_db,"",NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"audit",":memory:",NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"audit","",NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"init",":memory:",NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"init",uri_db,NULL,NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(run_cli(&res,"verify",live_db,":memory:",NULL,NULL));
  CHECK_RES(res.status == 2 && starts_with(res.err,"store IO "),&res);
  CHECK(absent(":memory:") && absent(uri_db) && absent(uri_plain));

  return 1;
}

int main(int argc, char **argv) {
  if (argc != 2 || !argv[1][0]) return 1;
  bin_path = argv[1];
  char root[] = "build/cli.XXXXXX";
  if (!mkdtemp(root)) return 1;
  int ok = run_tests(root);
  if (!cleanup(root)) ok = 0;
  if (!ok) return 1;
  return printf("S3 CLI passed %d checks against %s\n",cli_checks,bin_path) < 0 ||
         fflush(stdout) != 0;
}
