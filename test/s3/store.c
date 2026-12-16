/* Exercise the host API with checked guest programs and real connections. */
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#else
#define _POSIX_C_SOURCE 200809L
#endif
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "store/internal.h"

static Report r;
static char live[256], snap[256], stale[256];
static int checks;

static int expect(int result, int line, const char *what) {
  ++checks;
  if (!result) fprintf(stderr,"store.c line %d, %s failed. %s %s %s\n",
                       line,what,r.code,r.name,r.message);
  return result;
}

#define CHECK(e) do { if (!expect((e),__LINE__,#e)) return 0; } while (0)
#define PUT(s) store_put(db,s,strlen(s),&r)
#define FILE_IN(f) store_file(db,"test/s3/" f ".lang",&r)

static int sql(sqlite3 *db, const char *stmt) {
  int rc = sqlite3_exec(db,stmt,NULL,NULL,NULL);
  if (rc != SQLITE_OK) fprintf(stderr,"sql %d %s\n",rc,sqlite3_errmsg(db));
  return rc == SQLITE_OK;
}

static int single(sqlite3 *db, const char *sqltext, char *out, size_t n) {
  sqlite3_stmt *q = NULL;
  int ok = sqlite3_prepare_v2(db,sqltext,-1,&q,NULL) == SQLITE_OK &&
           sqlite3_step(q) == SQLITE_ROW;
  if (ok) {
    const unsigned char *p = sqlite3_column_text(q,0);
    ok = p && strlen((const char *)p) < n;
    if (ok) strcpy(out,(const char *)p);
  }
  return sqlite3_finalize(q) == SQLITE_OK && ok;
}

static int is(sqlite3 *db, const char *query, const char *want) {
  char s[256];
  return single(db,query,s,sizeof s) && !strcmp(s,want);
}

static int answer(sqlite3 *db, const char *verb, const char *arg, const char *want) {
  char s[4096];
  FILE *out = tmpfile();
  if (!out) return 0;
  int ok = store_query(db,verb,arg,out,&r) && !fseek(out,0,SEEK_SET);
  size_t n = ok ? fread(s,1,sizeof s-1,out) : 0;
  s[n] = 0;
  ok = ok && feof(out) && !ferror(out) && !strcmp(s,want);
  if (!ok) fprintf(stderr,"%s %s got [%s] expected [%s]\n",verb,arg,s,want);
  return !fclose(out) && ok;
}

static int failed(const char *code, const char *name) {
  return !strcmp(r.code,code) && !strcmp(r.name,name) && *r.id && *r.message;
}

static int fixture_failures(sqlite3 *db, int count, char **files) {
  char name[80], code[80], def[80], path[160];
  FILE *f = fopen("test/s3/refuse/expect.txt","rb");
  CHECK(f != NULL);
  int n = 0, ok = 1, fields = 0;
  while (ok && (fields=fscanf(f,"%79s %79s %79s",name,code,def)) == 3) {
    int size = snprintf(path,sizeof path,"test/s3/refuse/%s.lang",name);
    int i = 0;
    while (i<count && (!files[i] || strcmp(path,files[i]))) i++;
    ok = i<count && size > 0 && (size_t)size < sizeof path && !store_file(db,path,&r)
      && failed(code,def) && is(db,"SELECT count(*) FROM names","0")
      && is(db,"SELECT count(*) FROM objects","0");
    if (ok) files[i] = NULL;
    if (!ok) fprintf(stderr,"FAIL %s expected %s %s, got %s %s\n",
                     path,code,def,*r.code ? r.code : "accept",r.name);
    n++;
  }
  int end = feof(f) && !ferror(f);
  CHECK(!fclose(f));
  CHECK(ok && fields == EOF && end && n == count && n == 14);
  CHECK(!PUT("axiom fake : Nat"));
  CHECK(!strcmp(r.code,"REFUSE_AXIOM"));
  CHECK(!PUT("def a : Nat := b def b : Nat := 0"));
  CHECK(!PUT("def a : Nat := 1 def a : Nat := 2"));
  CHECK(!PUT("def Nat : Nat := 1"));
  CHECK(!store_put(db,"def a : Nat := 1\0x",sizeof "def a : Nat := 1\0x" - 1,&r));
  CHECK(!PUT("def x : Nat := x"));
  CHECK(!PUT("def qa__contract_bad : Nat := 1"));
  CHECK(!PUT("def qa__test_bad : Nat := 1"));
  CHECK(is(db,"SELECT count(*) FROM names","0"));
  return 1;
}

static int updates(sqlite3 *db) {
  char a[96], b[96], saved[256], mark[128], after[128];
  CHECK(FILE_IN("base"));
  CHECK(r.tests == 1 && r.contracts == 1 && r.proofs == 2);
  CHECK(answer(db,"type","calc__charge","Nat -> Nat\n"));
  CHECK(answer(db,"callers","core__rate","calc__charge\n"));
  CHECK(answer(db,"dependents","calc__charge",
    "api__bill\nqa__contract_cap\nqa__open\nqa__proof_prices\nqa__test_example\n"));
  CHECK(answer(db,"signature","Nat -> Nat",
               "api__bill\ncalc__charge\nlocal__shadow\nother__charge\n"));
  CHECK(!store_query(db,"type","missing",stdout,&r));
  CHECK(single(db,"SELECT hash FROM names WHERE name='calc__charge'",a,sizeof a));
  char want_id[96];
  CHECK(snprintf(want_id,sizeof want_id,"%s\n",a) > 0);
  CHECK(answer(db,"id","calc__charge",want_id));
  CHECK(answer(db,"role","qa__contract_cap","contract\n"));
  CHECK(answer(db,"role","qa__test_example","test\n"));
  CHECK(answer(db,"role","qa__proof_prices","proof\n"));
  CHECK(answer(db,"role","calc__charge","value\n"));
  CHECK(single(db,"SELECT hash FROM names WHERE name='other__charge'",b,sizeof b));
  CHECK(!strcmp(a,b));
  CHECK(is(db,"SELECT count(*) FROM names","11"));
  CHECK(is(db,"SELECT count(*) FROM objects","9"));
  CHECK(store_stamp(db,mark,&r));
  CHECK(!store_rename(db,"core__rate","other__rate",&r));
  CHECK(failed("REFUSE_NAME","core__rate"));
  CHECK(!store_rename(db,"core__rate","core__rate",&r));
  CHECK(failed("REFUSE_NAME","core__rate"));
  CHECK(store_stamp(db,after,&r) && !strcmp(mark,after));
  CHECK(!store_rename(db,"core__rate","Nat",&r));
  CHECK(failed("REFUSE_NAME","Nat"));
  CHECK(!store_rename(db,"core__rate","a b",&r));
  CHECK(failed("REFUSE_NAME","a b"));
  CHECK(!store_rename(db,"Nat","valid__dest",&r));
  CHECK(failed("REFUSE_NAME","Nat"));
  CHECK(!store_rename(db,"a b","valid__dest",&r));
  CHECK(failed("REFUSE_NAME","a b"));
  CHECK(!store_rename(db,NULL,"valid__dest",&r));
  CHECK(!strcmp(r.code,"REFUSE_NAME") && !r.name[0]);
  CHECK(!PUT("def g1 : Nat := )"));
  CHECK(failed("PARSE_EXPECT","g1"));
  CHECK(!PUT("axiom g1 : )"));
  CHECK(failed("PARSE_EXPECT","g1"));
  CHECK(!store_query(db,"signature","Nat := unit def extra : Bool",stdout,&r));
  CHECK(failed("PARSE_EXPECT","query"));
  CHECK(!store_query(db,"signature","Nat := unit family Extra",stdout,&r));
  CHECK(failed("PARSE_EXPECT","query"));
  CHECK(!store_query(db,"signature","Nat := unit def g1 : )",stdout,&r));
  CHECK(failed("PARSE_EXPECT","query"));
  CHECK(store_stamp(db,after,&r) && !strcmp(mark,after));
  CHECK(!PUT("def core__rate : Nat := 2"));
  CHECK(failed("TEST_FALSE","qa__test_example"));
  CHECK(strlen(r.id) < sizeof saved);
  strcpy(saved,r.id);
  CHECK(!PUT("def core__rate : Nat := 2"));
  CHECK(!strcmp(saved,r.id));
  CHECK(!PUT("def core__rate : Nat := 2 def qa__test_example : Bool := true"));
  CHECK(failed("PATH_REFL","qa__contract_cap"));
  CHECK(!PUT("def core__rate : Nat := 2 def qa__test_example : Bool := true "
             "def qa__contract_cap : Path Nat 1 1 := refl"));
  CHECK(failed("PATH_REFL","qa__proof_prices"));
  CHECK(store_stamp(db,after,&r) && !strcmp(mark,after));
  sqlite3_int64 before = sqlite3_total_changes64(db);
  CHECK(store_rename(db,"core__rate","prices__unit",&r));
  CHECK(sqlite3_total_changes64(db)-before <= 2);
  CHECK(answer(db,"callers","prices__unit","calc__charge\n"));
  CHECK(single(db,"SELECT hash FROM names WHERE name='calc__charge'",b,sizeof b));
  CHECK(!strcmp(a,b));
  CHECK(PUT("def prices__unit : Nat := suc 0"));
  CHECK(r.reused == 2 && r.replayed > 0 && r.tests == 1 && r.contracts == 1 && r.proofs == 2);
  CHECK(single(db,"SELECT hash FROM names WHERE name='calc__charge'",b,sizeof b));
  CHECK(strcmp(a,b) != 0);
  CHECK(single(db,"SELECT hash FROM names WHERE name='other__charge'",b,sizeof b));
  CHECK(!strcmp(a,b));
  CHECK(is(db,"SELECT count(*) FROM objects","16"));
  CHECK(!PUT("def prices__unit : Nat := api__bill 0"));
  CHECK(!strcmp(r.code,"REFUSE_REC"));
  CHECK(!PUT("def other__rate : Nat := 8 def api__bill : Nat := missing"));
  CHECK(PUT("def other__rate : Nat := 8"));
  CHECK(r.reused == 1 && r.tests+r.proofs+r.contracts == 0);
  CHECK(store_audit(db,&r));
  return 1;
}

static int conversions(sqlite3 *db) {
  char a[128], b[128];
  CHECK(FILE_IN("reuse"));
  CHECK(store_stamp(db,a,&r));
  CHECK(!PUT("def index : Nat := 2"));
  CHECK(failed("CONVERSION","hidden") && r.replayed > 0);
  CHECK(!PUT("def index : Nat := 2 def hidden : Nat := 2"));
  CHECK(failed("CONVERSION","openUse"));
  CHECK(!PUT("def observe : Prod Nat Nat := pair 3 4"));
  CHECK(failed("CONVERSION","projection"));
  CHECK(store_stamp(db,b,&r) && !strcmp(a,b));
  CHECK(PUT("def observe : Prod Nat Nat := pair 1 4"));
  CHECK(r.reused == 2 && r.checked == 1 && r.replayed > 0);
  CHECK(PUT("def qa__proof_replay : Path Nat (unchanged 2) 6 := refl"));
  CHECK(store_audit(db,&r));
  CHECK(FILE_IN("conversion"));
  CHECK(!PUT("def base__index : Nat := 2"));
  CHECK(failed("PATH_REFL","proof__index"));
  CHECK(!PUT("def flag : Bool := false"));
  CHECK(!strcmp(r.name,"payloadAt"));
  CHECK(FILE_IN("width"));
  CHECK(!PUT("def cfg__factor : Nat := 2"));
  CHECK(failed("SAFETY_WIDTH","math__entry") && r.reused > 0);
  CHECK(store_audit(db,&r));
  return 1;
}

static int changes(sqlite3 *db) {
  char a[128], b[128];
  CHECK(FILE_IN("type"));
  CHECK(store_stamp(db,a,&r));
  CHECK(!PUT("def base__value : Bool := true"));
  CHECK(failed("TYPE_MISMATCH","mid__copy"));
  CHECK(!PUT("def base__value : Bool := true def mid__copy : Bool := base__value"));
  CHECK(failed("TYPE_MISMATCH","api__read"));
  CHECK(store_stamp(db,b,&r) && !strcmp(a,b));
  CHECK(FILE_IN("type-update"));
  CHECK(r.checked == 5 && !r.reused && r.tests == 1 && r.contracts == 1);
  CHECK(answer(db,"type","api__read","Bool\n"));
  CHECK(PUT("def x : Nat := 1 def keep : (A : Type 0) -> A -> Unit := fun A x => unit "
            "def y : Unit := keep Nat x def z : Unit := y"));
  CHECK(PUT("def x : Bool := true def y : Unit := keep Bool x"));
  CHECK(r.checked == 3 && !r.reused);
  CHECK(FILE_IN("implicit"));
  CHECK(PUT("def amount : Type 0 := Bool"));
  CHECK(r.checked == 4 && r.reused == 1 && r.proofs == 1);
  CHECK(PUT("def qa__proof_bool : Path Bool (keepAmount true) true := refl"));
  CHECK(store_audit(db,&r));
  return 1;
}

static int more_conversions(sqlite3 *db) {
  CHECK(FILE_IN("restricted"));
  CHECK(!PUT("def wallValue : Nat := 2"));
  CHECK(failed("CONVERSION","tube") && strstr(r.message,"face"));
  CHECK(FILE_IN("identity"));
  CHECK(is(db,"SELECT count(DISTINCT hash) FROM names "
              "WHERE name IN ('a__two','b__two')","1"));
  CHECK(!PUT("def b__one : Nat := 2"));
  CHECK(failed("PATH_REFL","law") && r.reused == 1);
  CHECK(PUT("def a__two : Nat := natAdd (a__echo a__one) (a__echo a__one)"));
  CHECK(r.checked == 1 && !r.reused);
  CHECK(store_audit(db,&r));
  return 1;
}

static int scratch_checks(sqlite3 *db, const char *root) {
  char file[256], digest[KEY_SIZE];
  Digest d;
  digest_init(&d,"");
  digest_finish(&d,digest);
  CHECK(!strcmp(digest,"t3-af5570f5a1810b7af78caf4bc70a660f0df51e42baf91d4de5b2328de0e83dfc"));
  sqlite3 *copy = NULL;
  int n = snprintf(file,sizeof file,"%s/mixed.db",root);
  CHECK(n>0 && (size_t)n<sizeof file);
  CHECK(store_snapshot(db,file,&r));
  CHECK(sqlite3_open_v2(file,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  /* The immutable inputs are equal, but the binding choices differ. */
  CHECK(sql(copy,"UPDATE recipes SET graph=(SELECT graph FROM recipes JOIN names USING(slot) "
                 "WHERE name='a__two') WHERE slot=(SELECT slot FROM names WHERE name='b__two')"));
  CHECK(sqlite3_changes(copy) == 1 && is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && failed("STORE_CONTENT","b__two"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  n = snprintf(file,sizeof file,"%s/history.db",root);
  CHECK(n>0 && (size_t)n<sizeof file);
  CHECK(store_snapshot(db,file,&r));
  CHECK(sqlite3_open_v2(file,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sqlite3_exec(copy,"UPDATE objects SET syntax='changed'",NULL,NULL,NULL) ==
        SQLITE_CONSTRAINT);
  CHECK(sqlite3_exec(copy,"DELETE FROM objects",NULL,NULL,NULL) == SQLITE_CONSTRAINT);
  CHECK(sql(copy,"INSERT INTO objects SELECT 'wrong',signature,syntax,image,inferred,obligations "
                 "FROM objects WHERE hash NOT IN (SELECT hash FROM names) LIMIT 1"));
  CHECK(sqlite3_changes(copy) == 1 && is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  return 1;
}

static int alias_type(sqlite3 *db) {
  char before[KEY_SIZE];
  const char *key = "SELECT hash FROM names WHERE name='quote'";
  CHECK(FILE_IN("alias"));
  CHECK(single(db,key,before,sizeof before));
  CHECK(PUT("def quote : b__units := 7"));
  CHECK(is(db,key,before));
  CHECK(answer(db,"type","quote","b__units\n"));
  CHECK(answer(db,"callers","a__units",""));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def quote : a__units := suc 6"));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def b__units : Type 0 := Bool"));
  CHECK(store_audit(db,&r));
  CHECK(!PUT("def a__units : Type 0 := Bool") && failed("TYPE_MISMATCH","quote"));
  CHECK(store_audit(db,&r));
  return 1;
}

static int display(sqlite3 *db) {
  const char *ty = "(v0_1 : Nat) -> ((Path Nat) ((natAdd v0_1) v0)) ((natAdd v0_1) 17)";
  CHECK(FILE_IN("display"));
  CHECK(store_rename(db,"display__unit","v0",&r));
  CHECK(answer(db,"type","display__path",
        "(v0_1 : Nat) -> ((Path Nat) ((natAdd v0_1) v0)) ((natAdd v0_1) 17)\n"));
  CHECK(answer(db,"signature",ty,"display__path\n"));
  return 1;
}

static int fanout(sqlite3 *db) {
  char input[8192];
  size_t size = 0;
  CHECK(PUT("def shared : Nat := 1"));
  for (int i=0;i<128;i++) {
    int len = snprintf(input+size,sizeof input-size,
                       "def use%d : Path Nat shared 1 := refl\n",i);
    if (len<=0 || (size_t)len >= sizeof input-size)
      return expect(0,__LINE__,"format fanout fixture");
    size += (size_t)len;
  }
  CHECK(store_put(db,input,size,&r) && r.proofs == 128);
  CHECK(is(db,"SELECT count(*) FROM links JOIN names ON target=slot "
              "WHERE name='shared'","128"));
  sqlite3_int64 before = sqlite3_total_changes64(db);
  CHECK(store_rename(db,"shared","math__shared",&r));
  CHECK(sqlite3_total_changes64(db)-before == 2 && r.checked == 0 && r.reused == 0);
  CHECK(PUT("def math__shared : Nat := suc 0"));
  CHECK(r.checked == 129 && r.proofs == 128);
  return 1;
}

static int changed_step(sqlite3 *db) {
  CHECK(FILE_IN("fold"));
  CHECK(!PUT("def step : Nat -> Nat := fun n => natAdd n 2"));
  CHECK(failed("PATH_REFL","stepProof"));
  CHECK(PUT("def step : Nat -> Nat := fun n => natAdd n 2 "
            "def stepProof : Path Nat (accumulate 2) 4 := refl"));
  CHECK(r.reused == 1 && r.proofs == 1 && r.checked == 2);
  CHECK(store_audit(db,&r));
  CHECK(FILE_IN("choice"));
  CHECK(PUT("def pick : Bool := false"));
  CHECK(r.checked == 4 && !r.reused);
  CHECK(store_audit(db,&r));
  CHECK(PUT("def rightType : Type 0 := Bool"));
  CHECK(store_audit(db,&r));
  return 1;
}

static int branch_guards(sqlite3 *db) {
  CHECK(PUT("def branch__g : Nat -> Nat := fun n => natAdd n 1 "
            "def branch__f : Nat -> Nat := fun k => fold (fun a => natAdd (branch__g a) k) 0 2 "
            "def branch__proof : Path Nat (branch__f 3) 8 := refl"));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def branch__g : Nat -> Nat := fun n => n "
            "def branch__proof : Path Nat (branch__f 3) 6 := refl"));
  CHECK(r.checked == 3 && !r.reused && store_audit(db,&r));
  CHECK(PUT("def branch__g : Nat -> Nat := fun n => natAdd n 1 "
            "def branch__proof : Path Nat (branch__f 3) 8 := refl"));
  CHECK(r.checked == 3 && !r.reused && store_audit(db,&r));
  CHECK(PUT("def branch__flag : Bool := false "
            "def branch__face : (i : I) -> Nat := fun i => "
            "(fun (p : Path Bool branch__flag branch__flag) => "
            "hcom Nat i0 i1 1 (side (is0 i) (fun j => "
            "(fun (x : boolElim (fun b => Type 0) Nat Nat (at p i)) => x) 1) end)) refl"));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def branch__flag : Bool := true"));
  CHECK(r.checked == 2 && !r.reused && store_audit(db,&r));
  CHECK(PUT("def branch__flag : Bool := false"));
  CHECK(r.checked == 2 && !r.reused && store_audit(db,&r));
  return 1;
}

static int open_fold_type(sqlite3 *db) {
  CHECK(PUT("def openfold__pstep : Prod Nat Nat -> Prod Nat Nat := "
            "fun p => pair (natAdd (first p) 1) (natAdd (second p) 1) "
            "def openfold__outer : Nat -> Nat := fun n => fold (fun y => "
            "(fun (w : Sigma (a : Nat) (boolElim (fun b => Type 0) Nat Nat "
            "(boolOr true (natEq y 0)))) => natAdd y (first (fold openfold__pstep w 2))) "
            "(pair 0 0)) 0 n "
            "def openfold__proof : Path Nat (openfold__outer 5) 10 := refl"));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def openfold__pstep : Prod Nat Nat -> Prod Nat Nat := "
            "fun p => pair (natAdd (first p) 2) (natAdd (second p) 1) "
            "def openfold__proof : Path Nat (openfold__outer 5) 20 := refl"));
  CHECK(store_audit(db,&r));
  return 1;
}

static int drop_global(sqlite3 *db) {
  CHECK(PUT("def drop_f : Type 0 := Prod Nat Nat "
            "def drop_c : Nat := (fun (x : drop_f) => first x) (pair 0 1) "
            "def drop_a : Type 0 := Nat"));
  CHECK(PUT("def drop_f : Type 0 := Prod drop_a Nat"));
  CHECK(store_audit(db,&r));
  CHECK(PUT("def drop_f : Type 0 := Prod Nat Nat"));
  CHECK(r.checked == 2 && !r.reused && store_audit(db,&r));
  CHECK(PUT("def drop_f : Type 0 := Prod drop_a Nat"));
  CHECK(PUT("def drop_f : Type 0 := Prod Nat Nat "
            "def drop_a : Type 0 := (fun (n : Nat) => Nat) drop_c"));
  CHECK(store_audit(db,&r));
  return 1;
}

static uint32_t get32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void set32(unsigned char *p, uint32_t v) {
  p[0] = (unsigned char)(v >> 24);
  p[1] = (unsigned char)(v >> 16);
  p[2] = (unsigned char)(v >> 8);
  p[3] = (unsigned char)v;
}

static int recipe_roots(const unsigned char *buf, size_t len,
                        uint32_t *out_count, size_t *out_roots) {
  if (len < 12) return 0;
  uint32_t cnt = get32(buf);
  size_t pos = 4;
  for (uint32_t i=0;i<cnt;i++) {
    if (len - pos < 4) return 0;
    uint32_t op = get32(buf+pos);
    pos += 4;
    if (op == NUM) {
      size_t skip = (size_t)LIMBS * 4;
      if (len - pos < skip) return 0;
      pos += skip;
    } else if (op == GLOBAL) {
      if (len - pos < 4) return 0;
      pos += 4;
    } else if (op >= ATOMS && op != VAR) {
      return 0;
    }
  }
  if (len - pos < 8) return 0;
  *out_count = cnt;
  *out_roots = pos;
  return 1;
}

static void make_recipe_key(const char *src_text, const char *role_text,
                            const char *hash_text, const unsigned char *graph,
                            size_t graph_len, char out[KEY_SIZE]) {
  Digest d;
  digest_init(&d,"vigil.s3.recipe");
  digest_text(&d,src_text);
  digest_text(&d,role_text);
  digest_text(&d,hash_text);
  digest_field(&d,graph,graph_len);
  digest_finish(&d,out);
}

static void make_object_key(const char *sig_text, const char *syn_text,
                            const void *img_data, size_t img_len,
                            unsigned inf_cnt, unsigned obl_cnt, char out[KEY_SIZE]) {
  Digest d;
  unsigned char counts[8];
  set32(counts,inf_cnt);
  set32(counts+4,obl_cnt);
  digest_init(&d,"vigil.s3.definition");
  digest_text(&d,sig_text);
  digest_text(&d,syn_text);
  digest_field(&d,img_data,img_len);
  digest_field(&d,counts,sizeof counts);
  digest_finish(&d,out);
}

static int read_recipe_row(sqlite3 *tdb, int slot, char *src_out, size_t src_cap,
                           char *role_out, size_t role_cap, char *hash_out, size_t hash_cap,
                           unsigned char *graph_out, size_t graph_cap, size_t *graph_len) {
  sqlite3_stmt *q = NULL;
  int ok = sqlite3_prepare_v2(tdb,
      "SELECT r.source,n.role,n.hash,r.graph FROM recipes r JOIN names n USING(slot) "
      "WHERE r.slot=?1",-1,&q,NULL) == SQLITE_OK &&
      sqlite3_bind_int(q,1,slot) == SQLITE_OK &&
      sqlite3_step(q) == SQLITE_ROW;
  if (ok) {
    const unsigned char *s0 = sqlite3_column_text(q,0);
    const unsigned char *s1 = sqlite3_column_text(q,1);
    const unsigned char *s2 = sqlite3_column_text(q,2);
    const void *b3 = sqlite3_column_blob(q,3);
    int blen = sqlite3_column_bytes(q,3);
    ok = s0 && s1 && s2 && b3 && blen > 0 &&
         strlen((const char *)s0) < src_cap &&
         strlen((const char *)s1) < role_cap &&
         strlen((const char *)s2) < hash_cap &&
         (size_t)blen <= graph_cap;
    if (ok) {
      strcpy(src_out,(const char *)s0);
      strcpy(role_out,(const char *)s1);
      strcpy(hash_out,(const char *)s2);
      memcpy(graph_out,b3,(size_t)blen);
      *graph_len = (size_t)blen;
    }
  }
  return sqlite3_finalize(q) == SQLITE_OK && ok;
}

static int update_recipe(sqlite3 *tdb, int slot, const unsigned char *graph,
                         size_t graph_len, const char *checksum) {
  sqlite3_stmt *q = NULL;
  int ok = sqlite3_prepare_v2(tdb,"UPDATE recipes SET graph=?1,checksum=?2 WHERE slot=?3",
                              -1,&q,NULL) == SQLITE_OK;
  if (ok) ok = sqlite3_bind_blob(q,1,graph,(int)graph_len,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_text(q,2,checksum,-1,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_int(q,3,slot) == SQLITE_OK &&
               sqlite3_step(q) == SQLITE_DONE &&
               sqlite3_changes(tdb) == 1;
  return sqlite3_finalize(q) == SQLITE_OK && ok;
}

static int insert_object(sqlite3 *tdb, const char *hash, const char *sig, const char *syn,
                         const void *img, size_t len, int inf, int obl) {
  sqlite3_stmt *q = NULL;
  int ok = sqlite3_prepare_v2(tdb,"INSERT INTO objects VALUES(?1,?2,?3,?4,?5,?6)",
                              -1,&q,NULL) == SQLITE_OK;
  if (ok) ok = sqlite3_bind_text(q,1,hash,-1,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_text(q,2,sig,-1,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_text(q,3,syn,-1,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_blob(q,4,img,(int)len,SQLITE_STATIC) == SQLITE_OK &&
               sqlite3_bind_int(q,5,inf) == SQLITE_OK &&
               sqlite3_bind_int(q,6,obl) == SQLITE_OK &&
               sqlite3_step(q) == SQLITE_DONE;
  return sqlite3_finalize(q) == SQLITE_OK && ok;
}

static int dir_empty(const char *dirpath) {
  DIR *d = opendir(dirpath);
  if (!d) return 0;
  int empty = 1;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    if (strcmp(ent->d_name,".") && strcmp(ent->d_name,"..")) {
      empty = 0;
      break;
    }
  }
  return closedir(d) == 0 && empty;
}

static int write_text(const char *fpath, const char *text_s) {
  FILE *f = fopen(fpath,"wb");
  if (!f) return 0;
  size_t len = strlen(text_s);
  size_t wrote = fwrite(text_s,1,len,f);
  return fclose(f) == 0 && wrote == len;
}

static int query_fails(sqlite3 *tdb, const char *verb, const char *arg,
                       const char *code, const char *name) {
  FILE *out = tmpfile();
  if (!out) return 0;
  int ok = !store_query(tdb,verb,arg,out,&r) && failed(code,name);
  if (ok && (!strcmp(verb,"id") || !strcmp(verb,"role")))
    ok = ftell(out) == 0;
  return fclose(out) == 0 && ok;
}

static int recipe_tamper(const char *root) {
  char dbfile[256], src_copy[256], role_copy[32], hash_copy[KEY_SIZE], chk[KEY_SIZE];
  unsigned char orig[2048], bad[2080];
  size_t orig_len = 0, roots_off = 0;
  uint32_t cnt = 0;
  sqlite3 *tdb = NULL;
  int n = snprintf(dbfile,sizeof dbfile,"%s/recipe-dead.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  CHECK(store_open(&tdb,dbfile,1,&r));
  const char *seed = "def a : Nat := 1 def b : Nat := a";
  CHECK(store_put(tdb,seed,strlen(seed),&r) && store_audit(tdb,&r));
  CHECK(read_recipe_row(tdb,1,src_copy,sizeof src_copy,role_copy,sizeof role_copy,
                        hash_copy,sizeof hash_copy,orig,sizeof orig,&orig_len));
  CHECK(recipe_roots(orig,orig_len,&cnt,&roots_off));
  /* Insert dead malformed binder node [LAM, 1, 1, 1] before roots. */
  CHECK(orig_len + 16 <= sizeof bad);
  memcpy(bad,orig,roots_off);
  set32(bad,cnt+1u);
  set32(bad+roots_off,(uint32_t)LAM);
  set32(bad+roots_off+4,1u);
  set32(bad+roots_off+8,1u);
  set32(bad+roots_off+12,1u);
  memcpy(bad+roots_off+16,orig+roots_off,orig_len-roots_off);
  make_recipe_key(src_copy,role_copy,hash_copy,bad,orig_len+16,chk);
  CHECK(update_recipe(tdb,1,bad,orig_len+16,chk));
  CHECK(!store_audit(tdb,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(!store_put(tdb,"def c : Nat := 3",sizeof "def c : Nat := 3"-1,&r) &&
        !strcmp(r.code,"STORE_FORMAT"));
  /* Insert unreachable dead node [GLOBAL, 2] before roots. */
  memcpy(bad,orig,roots_off);
  set32(bad,cnt+1u);
  set32(bad+roots_off,(uint32_t)GLOBAL);
  set32(bad+roots_off+4,2u);
  memcpy(bad+roots_off+8,orig+roots_off,orig_len-roots_off);
  make_recipe_key(src_copy,role_copy,hash_copy,bad,orig_len+8,chk);
  CHECK(update_recipe(tdb,1,bad,orig_len+8,chk));
  CHECK(!store_audit(tdb,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(!store_put(tdb,"def c : Nat := 3",sizeof "def c : Nat := 3"-1,&r) &&
        !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(tdb) == SQLITE_OK);

  /* Corrupt an EXPOSED journal entry face word to non-zero (1). */
  tdb = NULL;
  n = snprintf(dbfile,sizeof dbfile,"%s/recipe-face.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  CHECK(store_open(&tdb,dbfile,1,&r));
  CHECK(store_put(tdb,"def a : Nat := 1",sizeof "def a : Nat := 1"-1,&r));
  CHECK(read_recipe_row(tdb,1,src_copy,sizeof src_copy,role_copy,sizeof role_copy,
                        hash_copy,sizeof hash_copy,orig,sizeof orig,&orig_len));
  CHECK(recipe_roots(orig,orig_len,&cnt,&roots_off));
  int found_exposed = 0;
  for (size_t pos=roots_off+8;pos+16<=orig_len;pos+=16) {
    if (get32(orig+pos) == (uint32_t)EXPOSED) {
      set32(orig+pos+4,1u);
      found_exposed = 1;
      break;
    }
  }
  CHECK(found_exposed);
  make_recipe_key(src_copy,role_copy,hash_copy,orig,orig_len,chk);
  CHECK(update_recipe(tdb,1,orig,orig_len,chk));
  CHECK(!store_audit(tdb,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(tdb) == SQLITE_OK);
  return 1;
}

static int schema_tamper(sqlite3 *db, const char *root) {
  char dbfile[256];
  sqlite3 *copy = NULL;

  int n = snprintf(dbfile,sizeof dbfile,"%s/schema-drop-trg.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"DROP TRIGGER fixed_object"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  copy = NULL;
  CHECK(!store_open(&copy,dbfile,0,&r) && !copy && !strcmp(r.code,"STORE_FORMAT"));

  n = snprintf(dbfile,sizeof dbfile,"%s/schema-add-trg.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"CREATE TRIGGER sabotage AFTER UPDATE ON names "
                 "BEGIN UPDATE state SET revision=0 WHERE singleton=1; END"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  copy = NULL;
  CHECK(!store_open(&copy,dbfile,0,&r) && !copy && !strcmp(r.code,"STORE_FORMAT"));

  n = snprintf(dbfile,sizeof dbfile,"%s/schema-add-tbl.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"CREATE TABLE hidden(x BLOB)"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  copy = NULL;
  CHECK(!store_open(&copy,dbfile,0,&r) && !copy && !strcmp(r.code,"STORE_FORMAT"));
  /* Trigger snapshot failure after backup() + WAL->DELETE and verify no temp sidecars remain. */
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(is(copy,"PRAGMA journal_mode=WAL","wal"));
  char snapdir[256], snapout[280];
  n = snprintf(snapdir,sizeof snapdir,"%s/snap-clean",root);
  CHECK(n > 0 && (size_t)n < sizeof snapdir && !mkdir(snapdir,0700));
  n = snprintf(snapout,sizeof snapout,"%s/out.db",snapdir);
  CHECK(n > 0 && (size_t)n < sizeof snapout);
  CHECK(!store_snapshot(copy,snapout,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  CHECK(dir_empty(snapdir));

  n = snprintf(dbfile,sizeof dbfile,"%s/schema-edges.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"PRAGMA foreign_keys=OFF; DROP TABLE edges; CREATE TABLE edges(owner,target); "
                 "INSERT INTO edges VALUES(NULL,NULL);"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  copy = NULL;
  CHECK(!store_open(&copy,dbfile,0,&r) && !copy && !strcmp(r.code,"STORE_FORMAT"));

  n = snprintf(dbfile,sizeof dbfile,"%s/schema-names.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"PRAGMA foreign_keys=OFF; DROP TABLE names; "
                 "CREATE TABLE names(slot INTEGER,name TEXT,hash TEXT,role TEXT); "
                 "INSERT INTO names VALUES"
                 "(1,'dup','t3-0000000000000000000000000000000000000000000000000000000000000000','bogus'),"
                 "(2,'dup','t3-0000000000000000000000000000000000000000000000000000000000000000','value');"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  copy = NULL;
  CHECK(!store_open(&copy,dbfile,0,&r) && !copy && !strcmp(r.code,"STORE_FORMAT"));

  n = snprintf(dbfile,sizeof dbfile,"%s/schema-orphan.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"PRAGMA foreign_keys=OFF; "
                 "INSERT INTO recipes VALUES(2047,'def g2047 : Nat := 1',X'00000001',"
                 "'t3-0000000000000000000000000000000000000000000000000000000000000000')"));
  CHECK(!store_put(copy,"def orphan_probe : Nat := 1",
                   sizeof "def orphan_probe : Nat := 1"-1,&r) &&
        !strcmp(r.code,"STORE_FORMAT"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_FORMAT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  return 1;
}

static int retired_tamper(sqlite3 *db, const char *root) {
  char dbfile[256], key[KEY_SIZE];
  unsigned char one_byte[1] = {0};
  sqlite3 *copy = NULL;

  /* 1. Empty signature and syntax with matching object_key. */
  int n = snprintf(dbfile,sizeof dbfile,"%s/retired-empty.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  make_object_key("","",one_byte,sizeof one_byte,1,1,key);
  CHECK(insert_object(copy,key,"","",one_byte,sizeof one_byte,1,1));
  CHECK(is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);

  /* 2. Non-empty signature/syntax with invalid 1-byte image. */
  n = snprintf(dbfile,sizeof dbfile,"%s/retired-badimg.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  make_object_key("Nat","1",one_byte,sizeof one_byte,1,1,key);
  CHECK(insert_object(copy,key,"Nat","1",one_byte,sizeof one_byte,1,1));
  CHECK(is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);

  /* 3. Valid image whose journal counts disagree with objects.inferred. */
  unsigned char img_counts[48];
  set32(img_counts+0,1u);
  set32(img_counts+4,(uint32_t)NAT);
  set32(img_counts+8,1u);
  set32(img_counts+12,1u);
  set32(img_counts+16,(uint32_t)INFERRED);
  set32(img_counts+20,0u);
  set32(img_counts+24,1u);
  set32(img_counts+28,0u);
  set32(img_counts+32,(uint32_t)CONVERTS);
  set32(img_counts+36,0u);
  set32(img_counts+40,1u);
  set32(img_counts+44,1u);
  n = snprintf(dbfile,sizeof dbfile,"%s/retired-counts.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  make_object_key("Nat","1",img_counts,sizeof img_counts,2,1,key);
  CHECK(insert_object(copy,key,"Nat","1",img_counts,sizeof img_counts,2,1));
  CHECK(is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);

  /* 4. Image with an unreachable dead node. */
  unsigned char img_dead[52];
  set32(img_dead+0,2u);
  set32(img_dead+4,(uint32_t)NAT);
  set32(img_dead+8,(uint32_t)BOOL);
  set32(img_dead+12,1u);
  set32(img_dead+16,1u);
  set32(img_dead+20,(uint32_t)INFERRED);
  set32(img_dead+24,0u);
  set32(img_dead+28,1u);
  set32(img_dead+32,0u);
  set32(img_dead+36,(uint32_t)CONVERTS);
  set32(img_dead+40,0u);
  set32(img_dead+44,1u);
  set32(img_dead+48,1u);
  n = snprintf(dbfile,sizeof dbfile,"%s/retired-dead.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  make_object_key("Nat","1",img_dead,sizeof img_dead,1,1,key);
  CHECK(insert_object(copy,key,"Nat","1",img_dead,sizeof img_dead,1,1));
  CHECK(is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);

  /* 5. Image with GLOBAL referencing a non-existent hash. */
  const char *missing_hash =
    "t3-ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
  CHECK(strlen(missing_hash) == KEY_SIZE - 1);
  unsigned char img_dang[115];
  set32(img_dang+0,1u);
  set32(img_dang+4,(uint32_t)GLOBAL);
  memcpy(img_dang+8,missing_hash,KEY_SIZE-1);
  set32(img_dang+75,1u);
  set32(img_dang+79,1u);
  set32(img_dang+83,(uint32_t)INFERRED);
  set32(img_dang+87,0u);
  set32(img_dang+91,1u);
  set32(img_dang+95,0u);
  set32(img_dang+99,(uint32_t)CONVERTS);
  set32(img_dang+103,0u);
  set32(img_dang+107,1u);
  set32(img_dang+111,1u);
  n = snprintf(dbfile,sizeof dbfile,"%s/retired-dangling.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  make_object_key("Nat","1",img_dang,sizeof img_dang,1,1,key);
  CHECK(insert_object(copy,key,"Nat","1",img_dang,sizeof img_dang,1,1));
  CHECK(is(copy,"PRAGMA integrity_check","ok"));
  CHECK(!store_audit(copy,&r) && !strcmp(r.code,"STORE_CONTENT"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  return 1;
}

static int query_tamper(sqlite3 *db, const char *root) {
  char dbfile[256];
  sqlite3 *copy = NULL;

  int n = snprintf(dbfile,sizeof dbfile,"%s/query-nul.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"UPDATE names SET name=CAST(X'610062' AS TEXT) WHERE name='calc__charge'"));
  CHECK(sqlite3_changes(copy) == 1);
  CHECK(query_fails(copy,"callers","prices__unit","STORE_FORMAT","prices__unit"));
  CHECK(query_fails(copy,"dependents","prices__unit","STORE_FORMAT","prices__unit"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);

  n = snprintf(dbfile,sizeof dbfile,"%s/query-bad.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile && store_snapshot(db,dbfile,&r));
  CHECK(sqlite3_open_v2(dbfile,&copy,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(copy,"PRAGMA foreign_keys=OFF; DROP TABLE names; "
                 "CREATE TABLE names(slot,name,hash,role); "
                 "INSERT INTO names VALUES"
                 "('bad','bad_slot','t3-aaa','value'),"
                 "(1,'null_hash',NULL,'value'),"
                 "(2,'dup_name','h1','value'),"
                 "(3,'dup_name','h2','value'),"
                 "(4,'dup_slot','h1','value'),"
                 "(4,'other','h2','value');"));
  CHECK(query_fails(copy,"id","bad_slot","STORE_FORMAT","bad_slot"));
  CHECK(query_fails(copy,"id","null_hash","STORE_FORMAT","null_hash"));
  CHECK(query_fails(copy,"role","dup_name","STORE_FORMAT","dup_name"));
  CHECK(query_fails(copy,"id","dup_slot","STORE_FORMAT","dup_slot"));
  CHECK(sqlite3_close(copy) == SQLITE_OK);
  return 1;
}

typedef struct {
  int ticks, trip;
} Progress;

static int on_progress(void *arg) {
  Progress *p = arg;
  p->ticks++;
  return p->trip > 0 && p->ticks >= p->trip;
}

static int progress_checks(sqlite3 *db) {
  Progress prog = {0, 1};
  sqlite3_progress_handler(db,1,on_progress,&prog);
  memset(&r,0,sizeof r);
  int hok = check_history(db,&r);
  sqlite3_progress_handler(db,0,NULL,NULL);
  CHECK(!hok && !strcmp(r.code,"SQLITE") && strstr(r.message,"interrupted") != NULL);

  Progress measure = {0, 0};
  sqlite3_progress_handler(db,1,on_progress,&measure);
  memset(&r,0,sizeof r);
  int base_ok = valid_store(db,&r);
  sqlite3_progress_handler(db,0,NULL,NULL);
  CHECK(base_ok && measure.ticks > 0);

  int sweep_ok = 1;
  for (int trip=1;trip<=measure.ticks;trip++) {
    Progress sw = {0, trip};
    sqlite3_progress_handler(db,1,on_progress,&sw);
    memset(&r,0,sizeof r);
    int vok = valid_store(db,&r);
    sqlite3_progress_handler(db,0,NULL,NULL);
    if (vok || strcmp(r.code,"SQLITE") || !strstr(r.message,"interrupted")) {
      sweep_ok = 0;
      break;
    }
  }
  CHECK(sweep_ok);
  return 1;
}

static int path_and_io(sqlite3 *db, const char *root) {
  char uri_plain[256], uri_path[280];
  int un = snprintf(uri_plain,sizeof uri_plain,"%s/uri-test.db",root);
  CHECK(un > 0 && (size_t)un < sizeof uri_plain);
  un = snprintf(uri_path,sizeof uri_path,"file:%s",uri_plain);
  CHECK(un > 0 && (size_t)un < sizeof uri_path);
  const char *bad_paths[4];
  bad_paths[0] = NULL;
  bad_paths[1] = "";
  bad_paths[2] = ":memory:";
  bad_paths[3] = uri_path;
  for (size_t i=0;i<sizeof bad_paths/sizeof bad_paths[0];i++) {
    sqlite3 *tmp = NULL;
    CHECK(!store_open(&tmp,bad_paths[i],0,&r) && !tmp && !strcmp(r.code,"IO"));
    CHECK(!store_open(&tmp,bad_paths[i],1,&r) && !tmp && !strcmp(r.code,"IO"));
    CHECK(!store_snapshot(db,bad_paths[i],&r) && !strcmp(r.code,"IO"));
    CHECK(!store_verify(db,bad_paths[i],&r) && !strcmp(r.code,"IO"));
  }
  struct stat st;
  CHECK(lstat(":memory:",&st) != 0 && errno == ENOENT);
  CHECK(lstat("(null)",&st) != 0 && errno == ENOENT);
  CHECK(lstat(uri_path,&st) != 0 && errno == ENOENT);
  CHECK(lstat(uri_plain,&st) != 0 && errno == ENOENT);
  CHECK(!store_file(db,NULL,&r) && !strcmp(r.code,"IO"));
  CHECK(!store_file(db,"",&r) && !strcmp(r.code,"IO"));
  CHECK(!store_preview(db,NULL,&r) && !strcmp(r.code,"IO"));
  CHECK(!store_preview(db,"",&r) && !strcmp(r.code,"IO"));

  char long_path[4076];
  memset(long_path,'a',4075);
  long_path[4075] = '\0';
  CHECK(!store_snapshot(db,long_path,&r) && !strcmp(r.code,"IO") &&
        strstr(r.message,"snapshot path too long") != NULL);

  /* Direct store_preview() API check (both valid edit rollback and failure). */
  char before[KEY_SIZE], after[KEY_SIZE], ok_lang[256], fail_lang[256];
  CHECK(store_stamp(db,before,&r));
  int n = snprintf(ok_lang,sizeof ok_lang,"%s/preview-ok.lang",root);
  CHECK(n > 0 && (size_t)n < sizeof ok_lang && write_text(ok_lang,"def preview__ok : Nat := 7\n"));
  CHECK(store_preview(db,ok_lang,&r) && r.checked == 1);
  CHECK(store_stamp(db,after,&r) && !strcmp(before,after));
  CHECK(query_fails(db,"type","preview__ok","NAME_UNKNOWN","preview__ok"));
  n = snprintf(fail_lang,sizeof fail_lang,"%s/preview-fail.lang",root);
  CHECK(n > 0 && (size_t)n < sizeof fail_lang &&
        write_text(fail_lang,"def prices__unit : Nat := 2\n"));
  CHECK(!store_preview(db,fail_lang,&r) && failed("TEST_FALSE","qa__test_example"));
  CHECK(store_stamp(db,after,&r) && !strcmp(before,after));
  return 1;
}

static int global_height(const char *root) {
  char dbfile[256];
  int n = snprintf(dbfile,sizeof dbfile,"%s/height.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  sqlite3 *hdb = NULL;
  CHECK(store_open(&hdb,dbfile,1,&r));
  char *buf = malloc(65536);
  CHECK(buf != NULL);
  size_t pos = 0;
  int w = snprintf(buf,65536,
      "def chain__d1 : Type 0 := Prod Nat (Prod Nat (Prod Nat (Prod Nat Nat)))\n");
  int fmt_ok = w > 0 && (size_t)w < 65536;
  if (fmt_ok) pos = (size_t)w;
  for (int i=2;fmt_ok && i<=256;i++) {
    w = snprintf(buf+pos,65536-pos,
        "def chain__d%d : Type 0 := Prod Nat (Prod Nat (Prod Nat (Prod Nat chain__d%d)))\n",
        i,i-1);
    if (w <= 0 || (size_t)w >= 65536-pos) fmt_ok = 0;
    else pos += (size_t)w;
  }
  int put_ok = fmt_ok && store_put(hdb,buf,pos,&r);
  free(buf);
  CHECK(put_ok && store_audit(hdb,&r));
  const char *over = "def chain__d257 : Type 0 := Prod Nat chain__d256";
  CHECK(!store_put(hdb,over,strlen(over),&r) && failed("CHECK_DEPTH","chain__d257"));
  const char *deeper =
    "def chain__d1 : Type 0 := Prod Nat (Prod Nat (Prod Nat (Prod Nat (Prod Nat Nat))))";
  CHECK(!store_put(hdb,deeper,strlen(deeper),&r) && failed("CHECK_DEPTH","chain__d256"));
  CHECK(sqlite3_close(hdb) == SQLITE_OK);
  return 1;
}

static int depth_limit(const char *root) {
  char dbfile[256];
  sqlite3 *ddb = NULL;

  /* 1. Ascending slot order: 384 nodes (height 383) ok, 385th node rejected. */
  int n = snprintf(dbfile,sizeof dbfile,"%s/depth-asc.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  CHECK(store_open(&ddb,dbfile,1,&r));
  char *buf = malloc(32768);
  CHECK(buf != NULL);
  size_t pos = 0;
  int w = snprintf(buf,32768,"def c0 : Type 0 := Nat\n");
  int fmt_ok = w > 0 && (size_t)w < 32768;
  if (fmt_ok) pos = (size_t)w;
  for (int i=1;fmt_ok && i<=383;i++) {
    w = snprintf(buf+pos,32768-pos,"def c%d : Type 0 := c%d\n",i,i-1);
    if (w <= 0 || (size_t)w >= 32768-pos) fmt_ok = 0;
    else pos += (size_t)w;
  }
  int put_ok = fmt_ok && store_put(ddb,buf,pos,&r);
  free(buf);
  CHECK(put_ok && store_audit(ddb,&r));
  const char *c384 = "def c384 : Type 0 := c383";
  CHECK(!store_put(ddb,c384,strlen(c384),&r) && failed("CHECK_DEPTH","c384"));
  CHECK(sqlite3_close(ddb) == SQLITE_OK);

  /* 2. Descending slot order: 385-node chain rejected, 384-node chain accepted. */
  ddb = NULL;
  n = snprintf(dbfile,sizeof dbfile,"%s/depth-desc.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  CHECK(store_open(&ddb,dbfile,1,&r));
  buf = malloc(32768);
  CHECK(buf != NULL);
  pos = 0;
  fmt_ok = 1;
  for (int i=0;fmt_ok && i<=384;i++) {
    w = snprintf(buf+pos,32768-pos,"def r%d : Type 0 := Nat\n",i);
    if (w <= 0 || (size_t)w >= 32768-pos) fmt_ok = 0;
    else pos += (size_t)w;
  }
  put_ok = fmt_ok && store_put(ddb,buf,pos,&r);
  if (put_ok) {
    pos = 0;
    for (int i=0;fmt_ok && i<=383;i++) {
      w = snprintf(buf+pos,32768-pos,"def r%d : Type 0 := r%d\n",i,i+1);
      if (w <= 0 || (size_t)w >= 32768-pos) fmt_ok = 0;
      else pos += (size_t)w;
    }
  }
  int bad385 = put_ok && fmt_ok && !store_put(ddb,buf,pos,&r) && !strcmp(r.code,"CHECK_DEPTH");
  if (bad385) {
    pos = 0;
    for (int i=0;fmt_ok && i<=382;i++) {
      w = snprintf(buf+pos,32768-pos,"def r%d : Type 0 := r%d\n",i,i+1);
      if (w <= 0 || (size_t)w >= 32768-pos) fmt_ok = 0;
      else pos += (size_t)w;
    }
  }
  int ok384 = bad385 && fmt_ok && store_put(ddb,buf,pos,&r);
  free(buf);
  CHECK(put_ok && bad385 && ok384 && store_audit(ddb,&r));
  const char *r383_link = "def r383 : Type 0 := r384";
  CHECK(!store_put(ddb,r383_link,strlen(r383_link),&r) && !strcmp(r.code,"CHECK_DEPTH"));
  CHECK(sqlite3_close(ddb) == SQLITE_OK);
  return 1;
}

static int wal_bound(const char *root) {
  char dbfile[256];
  int n = snprintf(dbfile,sizeof dbfile,"%s/wal-bound.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  sqlite3 *wdb = NULL;
  CHECK(store_open(&wdb,dbfile,1,&r));
  CHECK(is(wdb,"PRAGMA wal_autocheckpoint","1000"));
  const char *seed = "def a : Nat := 1";
  CHECK(store_put(wdb,seed,strlen(seed),&r));
  int renamed = 1;
  for (int i=0;i<600;i++) {
    if (!store_rename(wdb,(i & 1) ? "b" : "a",(i & 1) ? "a" : "b",&r)) {
      renamed = 0;
      break;
    }
  }
  CHECK(renamed);
  sqlite3_stmt *q = NULL;
  CHECK(sqlite3_prepare_v2(wdb,"PRAGMA wal_checkpoint(PASSIVE)",-1,&q,NULL) == SQLITE_OK);
  int step_rc = sqlite3_step(q);
  int busy = step_rc == SQLITE_ROW ? sqlite3_column_int(q,0) : -1;
  int log_frames = step_rc == SQLITE_ROW ? sqlite3_column_int(q,1) : -1;
  int ckpt_frames = step_rc == SQLITE_ROW ? sqlite3_column_int(q,2) : -1;
  CHECK(sqlite3_finalize(q) == SQLITE_OK);
  CHECK(step_rc == SQLITE_ROW && busy == 0 && log_frames > 0 &&
        log_frames < 1000 && ckpt_frames == log_frames);
  CHECK(store_audit(wdb,&r));
  CHECK(sqlite3_close(wdb) == SQLITE_OK);
  return 1;
}

static int append_fmt(char *buf, size_t cap, size_t *pos, const char *s) {
  size_t len = strlen(s);
  if (len >= cap - *pos) return 0;
  memcpy(buf + *pos, s, len + 1);
  *pos += len;
  return 1;
}

static int append_drop_tree(char *buf, size_t cap, size_t *pos, int depth) {
  if (depth == 0) return append_fmt(buf,cap,pos,"(drop (at p i0))");
  return append_fmt(buf,cap,pos,"(natAdd ") &&
         append_drop_tree(buf,cap,pos,depth-1) &&
         append_fmt(buf,cap,pos," ") &&
         append_drop_tree(buf,cap,pos,depth-1) &&
         append_fmt(buf,cap,pos,")");
}

/* Closed-root variable mask clearing must match between check_source and
   both fresh and restored derivations in the store (MAX_WORK parity). */
static int closed_root_parity(const char *root) {
  char dbfile[256];
  int n = snprintf(dbfile,sizeof dbfile,"%s/closed-vars.db",root);
  CHECK(n > 0 && (size_t)n < sizeof dbfile);
  size_t cap = 32768, pos = 0;
  char *defs = malloc(cap);
  char *work = malloc(cap);
  CHECK(defs != NULL && work != NULL);
  int ok = append_fmt(defs,cap,&pos,"def P : Type 0 := Prod Nat Nat\ndef f : (");
  for (int i=0;ok && i<64;i++) {
    char var[16];
    int w = snprintf(var,sizeof var,"%sa%d",i ? " " : "",i);
    ok = w > 0 && (size_t)w < sizeof var && append_fmt(defs,cap,&pos,var);
  }
  ok = ok && append_fmt(defs,cap,&pos," : P) -> Nat := fun ");
  for (int i=0;ok && i<64;i++) {
    char var[16];
    int w = snprintf(var,sizeof var,"%sa%d",i ? " " : "",i);
    ok = w > 0 && (size_t)w < sizeof var && append_fmt(defs,cap,&pos,var);
  }
  ok = ok && append_fmt(defs,cap,&pos," => 0\ndef p : Path ((");
  for (int i=0;ok && i<64;i++) {
    char var[16];
    int w = snprintf(var,sizeof var,"%sa%d",i ? " " : "",i);
    ok = w > 0 && (size_t)w < sizeof var && append_fmt(defs,cap,&pos,var);
  }
  ok = ok && append_fmt(defs,cap,&pos," : P) -> Nat) f f := refl\ndef drop : ((");
  for (int i=0;ok && i<64;i++) {
    char var[16];
    int w = snprintf(var,sizeof var,"%sa%d",i ? " " : "",i);
    ok = w > 0 && (size_t)w < sizeof var && append_fmt(defs,cap,&pos,var);
  }
  ok = ok && append_fmt(defs,cap,&pos," : P) -> Nat) -> Nat := fun g => 0\n");

  size_t wpos = 0;
  ok = ok && append_fmt(work,cap,&wpos,"def step : Nat -> Nat -> Nat := fun m acc => natAdd acc ");
  ok = ok && append_drop_tree(work,cap,&wpos,9);
  ok = ok && append_fmt(work,cap,&wpos,
    "\ndef proof_run : Path Nat "
    "(natRec (fun x => Nat) 0 (fun u a => natRec (fun y => Nat) a (fun v b => step v b) 60) 60) "
    "0 := refl\n");
  CHECK(ok);

  char *all = malloc(pos + wpos + 1);
  CHECK(all != NULL);
  memcpy(all,defs,pos);
  memcpy(all+pos,work,wpos+1);

  K k;
  Program prog;
  kernel_init(&k);
  int direct = check_source(&k,"parity.lang",all,pos+wpos) && admit(&k,&prog);
  arena_release(&k.arena);
  int fresh_ok = 0, split_ok = 0;
  if (direct) {
    sqlite3 *pdb = NULL;
    if (store_open(&pdb,dbfile,1,&r)) {
      /* Fresh derivation path in one transaction, then audit. */
      fresh_ok = store_put(pdb,all,pos+wpos,&r) && store_audit(pdb,&r);
      if (sqlite3_close(pdb) != SQLITE_OK) fresh_ok = 0;
    }
    /* Cached/restored derivation path: store defs first, then put step and proof_run. */
    n = snprintf(dbfile,sizeof dbfile,"%s/closed-vars-split.db",root);
    pdb = NULL;
    if (fresh_ok && n > 0 && (size_t)n < sizeof dbfile && store_open(&pdb,dbfile,1,&r)) {
      split_ok = store_put(pdb,defs,pos,&r) && store_put(pdb,work,wpos,&r) &&
                 store_audit(pdb,&r);
      if (sqlite3_close(pdb) != SQLITE_OK) split_ok = 0;
    }
  }
  free(all);
  free(work);
  free(defs);
  CHECK(direct);
  CHECK(fresh_ok);
  CHECK(split_ok);
  return 1;
}

typedef struct {
  sqlite3 *reader;
  char old[KEY_SIZE];
  int count, bad;
} Observation;

static void observe(void *arg, int op, const char *schema, const char *table,
                    sqlite3_int64 row) {
  Observation *o = arg;
  (void)row;
  if (op != SQLITE_UPDATE || strcmp(schema,"main") || strcmp(table,"names")) return;
  char now[KEY_SIZE];
  Report result;
  o->count++;
  if (!store_stamp(o->reader,now,&result) || strcmp(o->old,now)) o->bad = 1;
}

static int late_failure(sqlite3 *db, sqlite3 *reader) {
  Observation o = {0};
  o.reader = reader;
  CHECK(store_stamp(reader,o.old,&r));
  CHECK(sql(db,"CREATE TEMP TRIGGER stop_late AFTER UPDATE OF hash ON names "
               "WHEN NEW.name='wallCopy' BEGIN SELECT raise(ABORT,'late fault'); END"));
  sqlite3_update_hook(db,observe,&o);
  int ok = PUT("def wall : Nat := 11");
  sqlite3_update_hook(db,NULL,NULL);
  CHECK(!ok && !strcmp(r.code,"SQLITE") && strstr(r.message,"late fault"));
  CHECK(o.count >= 2 && !o.bad && sqlite3_get_autocommit(db));
  CHECK(sql(db,"DROP TRIGGER temp.stop_late"));
  char now[KEY_SIZE];
  CHECK(store_stamp(db,now,&r) && !strcmp(o.old,now));
  CHECK(store_stamp(reader,now,&r) && !strcmp(o.old,now));
  CHECK(sql(db,"CREATE TEMP TRIGGER skip_graph BEFORE UPDATE ON recipes "
               "WHEN NEW.slot=(SELECT slot FROM names WHERE name='wall') "
               "BEGIN SELECT raise(IGNORE); END"));
  CHECK(!PUT("def wall : Nat := 11") && failed("STORE_CONTENT","wall"));
  CHECK(sqlite3_get_autocommit(db));
  CHECK(sql(db,"DROP TRIGGER temp.skip_graph"));
  CHECK(store_stamp(db,now,&r) && !strcmp(o.old,now));
  CHECK(store_stamp(reader,now,&r) && !strcmp(o.old,now));
  return 1;
}

static int isolation(sqlite3 *db) {
  sqlite3 *reader = NULL;
  char a[128], b[128], c[128];
  CHECK(store_open(&reader,live,0,&r));
  CHECK(sql(reader,"BEGIN"));
  CHECK(store_stamp(reader,a,&r));
  CHECK(PUT("def wall : Nat := 5 def wallCopy : Nat := wall"));
  CHECK(store_stamp(reader,b,&r) && !strcmp(a,b));
  CHECK(store_stamp(db,c,&r) && strcmp(a,c));
  CHECK(sql(reader,"COMMIT"));
  CHECK(store_stamp(reader,b,&r) && !strcmp(b,c));
  CHECK(late_failure(db,reader));
  CHECK(sql(db,"BEGIN IMMEDIATE"));
  CHECK(!store_put(reader,"def later : Nat := 0",sizeof "def later : Nat := 0"-1,&r));
  CHECK(!strcmp(r.code,"BUSY"));
  CHECK(sql(db,"ROLLBACK"));
  CHECK(store_stamp(reader,b,&r) && !strcmp(b,c));
  CHECK(sqlite3_close(reader) == SQLITE_OK);
  CHECK(sql(db,"PRAGMA wal_checkpoint(TRUNCATE)"));
  CHECK(store_snapshot(db,stale,&r));
  CHECK(sql(db,"PRAGMA wal_autocheckpoint=0"));
  CHECK(PUT("def wall : Nat := 6"));
  CHECK(r.reused == 1);
  struct stat st;
  char wal[280];
  int n = snprintf(wal,sizeof wal,"%s-wal",live);
  CHECK(n > 0 && (size_t)n < sizeof wal && !stat(wal,&st) && st.st_size > 32);
  CHECK(sqlite3_open_v2(stale,&reader,SQLITE_OPEN_READONLY,NULL) == SQLITE_OK);
  CHECK(is(reader,"PRAGMA integrity_check","ok"));
  CHECK(sqlite3_close(reader) == SQLITE_OK);
  CHECK(!store_verify(db,stale,&r) && !strcmp(r.code,"STALE"));
  /* An independently valid old graph, with the new revision number. */
  CHECK(sqlite3_open_v2(stale,&reader,SQLITE_OPEN_READWRITE,NULL) == SQLITE_OK);
  CHECK(sql(reader,"UPDATE state SET revision=revision+1"));
  CHECK(single(db,"SELECT revision FROM state",b,sizeof b));
  CHECK(is(reader,"SELECT revision FROM state",b));
  CHECK(store_audit(reader,&r));
  CHECK(sqlite3_close(reader) == SQLITE_OK);
  CHECK(!store_verify(db,stale,&r) && !strcmp(r.code,"STALE"));
  CHECK(store_snapshot(db,snap,&r));
  CHECK(store_verify(db,snap,&r));
  CHECK(!store_snapshot(db,snap,&r));
  CHECK(store_verify(db,snap,&r));
  CHECK(!store_snapshot(db,live,&r));
  CHECK(sqlite3_open_v2(snap,&reader,SQLITE_OPEN_READONLY,NULL) == SQLITE_OK);
  CHECK(is(reader,"PRAGMA journal_mode","delete"));
  CHECK(store_stamp(reader,b,&r) && store_stamp(db,c,&r) && !strcmp(b,c));
  CHECK(store_audit(reader,&r));
  CHECK(sqlite3_close(reader) == SQLITE_OK);
  CHECK(sql(db,"PRAGMA wal_autocheckpoint=1000"));
  return 1;
}

/* Abandon a transaction after dirty pages have reached disk. No handle
   is inherited. The next open must recover the committed names. */
static int interrupted(void) {
  pid_t child = fork();
  CHECK(child >= 0);
  if (child == 0) {
    sqlite3 *db = NULL;
    int ok = store_open(&db,live,0,&r) && sql(db,"PRAGMA cache_size=1") &&
      sql(db,"BEGIN IMMEDIATE") && sql(db,"UPDATE names SET name='lost'||slot") &&
      sqlite3_db_cacheflush(db) == SQLITE_OK;
    _exit(ok ? 0 : 1);
  }
  int status = 0;
  CHECK(waitpid(child,&status,0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
  sqlite3 *db = NULL;
  CHECK(store_open(&db,live,0,&r));
  CHECK(answer(db,"callers","wall","wallCopy\n"));
  CHECK(store_verify(db,snap,&r));
  CHECK(store_audit(db,&r));
  CHECK(sqlite3_close(db) == SQLITE_OK);
  return 1;
}

static int audit_verify_cap(const char *root) {
  char def_path[256], sc1_path[256], sc2_path[256];
  int n1 = snprintf(def_path,sizeof def_path,"%s/audit-def.db",root);
  int n2 = snprintf(sc1_path,sizeof sc1_path,"%s/audit-scalar.db",root);
  int n3 = snprintf(sc2_path,sizeof sc2_path,"%s/audit-scalar2.db",root);
  CHECK(n1 > 0 && (size_t)n1 < sizeof def_path &&
        n2 > 0 && (size_t)n2 < sizeof sc1_path &&
        n3 > 0 && (size_t)n3 < sizeof sc2_path);

  char *sig = malloc(15713);
  char *base = malloc(20000);
  CHECK(sig != NULL && base != NULL);
  memset(sig,'0',15712);
  sig[15712] = 0;

  int bn = snprintf(base,20000,
    "def W2 : Type 0 := Prod Nat Nat\n"
    "def W4 : Type 0 := Prod W2 W2\n"
    "def W8 : Type 0 := Prod W4 W4\n"
    "def W16 : Type 0 := Prod W8 W8\n"
    "def W32 : Type 0 := Prod W16 W16\n"
    "def W64 : Type 0 := Prod W32 W32\n"
    "def W128 : Type 0 := Prod W64 W64\n"
    "def Sig : Type 0 := Prod W128 (Prod W64 (Prod W32 (Prod W16 (Prod W4 W2))))\n"
    "def Hdr : Type 0 := Prod (Prod W4 W4) (Prod W4 W4)\n"
    "def neg : Bool -> Bool := fun x => boolIf x false true\n"
    "def andb : Bool -> Bool -> Bool := fun x y => boolIf x y false\n"
    "def h : Hdr := pair (pair (pair (pair 17 7) (pair 9 42)) (pair (pair 1 1) (pair 1 0))) "
    "(pair (pair (pair 2 1) (pair 0 0)) (pair (pair 0 0) (pair 0 0)))\n"
    "def b : Nat -> Prod W4 Bool := fun i => pair (pair (pair 1 2) (pair 3 4)) true\n"
    "def s : Sig := slh128s_%s\n"
    "def b1 : Type 0 -> Bool := fun A => natRec (fun i => Bool) true (fun j prev => andb prev (neg (slhVote h b (natSub j j) s))) 130\n"
    "def b2 : Type 0 -> Bool := fun A => natRec (fun i => Bool) true (fun j prev => andb prev (neg (slhVote h b (natSub j j) s))) 130\n",
    sig);
  CHECK(bn > 0 && bn < 20000);

  /* Multi-commit proofs exceeding 256 checks in aggregate: audit and signature query succeed;
     exceeding 256 in a single query candidate fails with SLH_LIMIT and zero stdout. */
  sqlite3 *db = NULL;
  CHECK(store_open(&db,def_path,1,&r));
  CHECK(store_put(db,base,(size_t)bn,&r));
  const char *p1 = "def p1 : Path Bool (b1 Nat) true := refl\n";
  const char *p2 = "def p2 : Path Bool (b2 Nat) true := refl\n";
  const char *p3 = "def p3 : Path Bool (andb (b1 Nat) (b2 Nat)) true := refl\n";
  CHECK(store_put(db,p1,strlen(p1),&r));
  CHECK(store_put(db,p2,strlen(p2),&r));
  CHECK(!store_put(db,p3,strlen(p3),&r) && !strcmp(r.code,"SLH_LIMIT"));
  CHECK(store_audit(db,&r));
  CHECK(answer(db,"signature","Path Bool true true","p1\np2\n"));
  FILE *out = tmpfile();
  CHECK(out != NULL);
  CHECK(!store_query(db,"signature","Path Bool (andb (b1 Nat) (b2 Nat)) true",out,&r));
  CHECK(!strcmp(r.code,"SLH_LIMIT") && ftell(out) == 0);
  CHECK(!fclose(out));
  CHECK(sqlite3_close(db) == SQLITE_OK);

  /* Crafted DB with two 130-check scalar tests: witness caches must not bypass admit() SLH_LIMIT. */
  sqlite3 *db1 = NULL, *db2 = NULL;
  CHECK(store_open(&db1,sc1_path,1,&r));
  CHECK(store_open(&db2,sc2_path,1,&r));
  CHECK(store_put(db1,base,(size_t)bn,&r));
  CHECK(store_put(db2,base,(size_t)bn,&r));
  const char *ta = "def test_a : Bool := b1 Nat\n";
  const char *tb = "def pad : Nat := 0\ndef test_b : Bool := b2 Nat\n";
  CHECK(store_put(db1,ta,strlen(ta),&r));
  CHECK(store_put(db2,tb,strlen(tb),&r));
  CHECK(sqlite3_close(db2) == SQLITE_OK);
  char attach[320];
  int an = snprintf(attach,sizeof attach,"ATTACH DATABASE '%s' AS other",sc2_path);
  CHECK(an > 0 && (size_t)an < sizeof attach);
  CHECK(sql(db1,attach));
  CHECK(sql(db1,"BEGIN IMMEDIATE"));
  CHECK(sql(db1,"INSERT OR IGNORE INTO objects SELECT * FROM other.objects"));
  CHECK(sql(db1,"INSERT INTO names SELECT slot,name,hash,role FROM other.names WHERE name='test_b'"));
  CHECK(sql(db1,"INSERT INTO recipes SELECT slot,source,graph,checksum FROM other.recipes WHERE slot=(SELECT slot FROM other.names WHERE name='test_b')"));
  CHECK(sql(db1,"INSERT INTO links SELECT owner,target FROM other.links WHERE owner=(SELECT slot FROM other.names WHERE name='test_b')"));
  CHECK(sql(db1,"INSERT OR IGNORE INTO edges SELECT * FROM other.edges"));
  CHECK(advance(db1,&r));
  CHECK(sql(db1,"COMMIT"));
  CHECK(sql(db1,"DETACH DATABASE other"));
  CHECK(!store_audit(db1,&r) && !strcmp(r.code,"SLH_LIMIT"));
  CHECK(sqlite3_close(db1) == SQLITE_OK);

  free(base);
  free(sig);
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
  static const char *const dbs[] = {
    "live.db","stale.db","snapshot.db","mixed.db","history.db",
    "recipe-dead.db","recipe-face.db",
    "schema-drop-trg.db","schema-add-trg.db","schema-add-tbl.db",
    "schema-edges.db","schema-names.db","schema-orphan.db",
    "retired-empty.db","retired-badimg.db","retired-counts.db",
    "retired-dead.db","retired-dangling.db",
    "query-nul.db","query-bad.db",
    "height.db","depth-asc.db","depth-desc.db","wal-bound.db",
    "closed-vars.db","closed-vars-split.db",
    "audit-def.db","audit-scalar.db","audit-scalar2.db"
  };
  static const char *const files[] = {"preview-ok.lang","preview-fail.lang"};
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
  char sub[280];
  int n = snprintf(sub,sizeof sub,"%s/snap-clean/out.db",root);
  if (n <= 0 || (size_t)n >= sizeof sub || !remove_db(sub)) ok = 0;
  n = snprintf(sub,sizeof sub,"%s/snap-clean",root);
  if (n <= 0 || (size_t)n >= sizeof sub || (rmdir(sub) && errno != ENOENT)) ok = 0;
  if (rmdir(root)) {
    perror(root);
    ok = 0;
  }
  return ok;
}

static int run(const char *root, int count, char **files) {
  sqlite3 *db = NULL;
  CHECK(strlen(root) < 200);
  CHECK(snprintf(live,sizeof live,"%s/live.db",root) > 0);
  CHECK(snprintf(stale,sizeof stale,"%s/stale.db",root) > 0);
  CHECK(snprintf(snap,sizeof snap,"%s/snapshot.db",root) > 0);
  CHECK(store_open(&db,live,1,&r));
  CHECK(is(db,"PRAGMA wal_autocheckpoint","1000"));
  int ok = fixture_failures(db,count,files) && updates(db) && changes(db) && conversions(db) &&
           more_conversions(db) && changed_step(db) && branch_guards(db) &&
           open_fold_type(db) && drop_global(db) && scratch_checks(db,root) &&
           recipe_tamper(root) && schema_tamper(db,root) && retired_tamper(db,root) &&
           query_tamper(db,root) && progress_checks(db) && path_and_io(db,root) &&
           global_height(root) && depth_limit(root) && wal_bound(root) &&
           closed_root_parity(root) && audit_verify_cap(root) &&
           alias_type(db) && display(db) && fanout(db) && isolation(db);
  CHECK(sqlite3_close(db) == SQLITE_OK);
  return ok && interrupted();
}

int main(int argc, char **argv) {
  int keep = 0, first = 1;
  if (argc >= 2 && !strcmp(argv[1],"--keep")) {
    keep = 1;
    first = 2;
  }
  int count = argc - first;
  if (count < 1) return 1;
  char root[] = "build/s3.XXXXXX";
  if (!mkdtemp(root)) return 1;
  int ok = printf("S3 files in %s\n",root) >= 0 && run(root,count,argv+first);
  if (!keep && !cleanup(root)) ok = 0;
  if (!ok) return 1;
  return printf("S3 store passed %d checks including %d refusal files\n",
                checks,count) < 0 || fflush(stdout) != 0;
}
