/* Run each guest refusal once. Require the manifest to cover every
   source file supplied by the build. */
#include <stdio.h>
#include <string.h>
#include "total/total.h"

static int one(const char *file, const char *code) {
  char source[256];
  int n = snprintf(source,sizeof source,"test/s2/refuse/%s",file);
  if (n < 0 || (size_t)n >= sizeof source) return 0;
  K k;
  Program p;
  kernel_init(&k);
  int accepted = compile_file(&k,source,&p);
  int ok = !accepted && k.diag.set && !strcmp(code,k.diag.code);
  int output = printf("%s %s expected %s, got %s\n",ok ? "ok" : "FAIL",file,code,
                      k.diag.set ? k.diag.code : "accept");
  if (!ok && k.diag.set) diag_print(&k.diag,stderr);
  arena_release(&k.arena);
  return ok && output >= 0;
}

/* A completed definition is closed only in a closed context. Its
   binder still scopes the body, where instantiation must take place. */
static int scope_checks(void) {
  const char id[] =
    "def ident : (A : Type 0) -> A -> A := fun A x => x\n"
    "def line : Path Bool true true := fun i => true\n";
  const char more[] = "def again : (A : Type 0) -> A -> A := fun A x => ident A x\n";
  K k;
  kernel_init(&k);
  int ok = check_source(&k,"closed.lang",id,sizeof id - 1) && k.count == 2;
  if (ok) {
    Typed f = k.defs[0]->item;
    Typed p = k.defs[1]->item;
    ok = !f.val->vars && !f.ty->vars && !p.val->vars && !p.ty->vars &&
         wh(&k,apply(&k,apply(&k,f.val,k.atom[BOOL]),k.atom[YES])) == k.atom[YES] &&
         equal(&k,inst(&k,f.ty,k.atom[BOOL]),constant(&k,PI,k.atom[BOOL],k.atom[BOOL])) &&
         wh(&k,at(&k,p.val,k.atom[ZERO_I],p.ty)) == k.atom[YES] &&
         !k.diag.set;
  }
  /* A second closed source on the same kernel must retain the refinement. */
  if (ok) {
    ok = check_source(&k,"closed2.lang",more,sizeof more - 1) && k.count == 3;
    if (ok) {
      Typed g = k.defs[2]->item;
      ok = !g.val->vars && !g.ty->vars &&
           wh(&k,apply(&k,apply(&k,g.val,k.atom[BOOL]),k.atom[NO])) == k.atom[NO] &&
           !k.diag.set;
    }
  }
  if (!ok) fprintf(stderr,"FAIL api: closed function or its instantiation\n");
  arena_release(&k.arena);

  const char open[] = "def keep : T -> Bool := fun x => ambient\n";
  kernel_init(&k);
  V T = fresh(&k,"T");
  V ambient = fresh(&k,"ambient");
  Binding outer_ty = {0}, outer_val = {0};
  outer_ty.name = "T";
  outer_ty.item.val = T;
  outer_ty.item.ty = k.atom[U0];
  outer_val.name = "ambient";
  outer_val.item.val = ambient;
  outer_val.item.ty = k.atom[BOOL];
  outer_val.outer = &outer_ty;
  k.env = &outer_val;
  int visible = check_source(&k,"open.lang",open,sizeof open - 1) && k.count == 1;
  if (visible) {
    V fn = k.defs[0]->item.val;
    V ty = k.defs[0]->item.ty;
    V replaced = subst(&k,fn,ambient,k.atom[NO]);
    V sub_ty = subst(&k,ty,T,k.atom[BOOL]);
    visible = occurs(&k,fn,ambient) && occurs(&k,ty,T) && !occurs(&k,sub_ty,T) &&
              wh(&k,apply(&k,replaced,k.atom[YES])) == k.atom[NO] &&
              equal(&k,sub_ty,constant(&k,PI,k.atom[BOOL],k.atom[BOOL])) && !k.diag.set;
  }
  if (!visible) fprintf(stderr,"FAIL api: free variable disappeared\n");
  arena_release(&k.arena);

  const char restricted[] = "def keep : Bool -> Bool := fun x => x\n";
  kernel_init(&k);
  k.restriction = face(&k,fresh(&k,"i"),0,0);
  int guarded = check_source(&k,"restricted.lang",restricted,sizeof restricted - 1) && k.count == 1;
  if (guarded) {
    Typed f = k.defs[0]->item;
    guarded = f.ty->vars != 0 && f.val->vars != 0 && !k.diag.set;
  }
  if (!guarded) fprintf(stderr,"FAIL api: face restriction lost variable mask\n");
  arena_release(&k.arena);
  return ok && visible && guarded;
}

static int api_checks(void) {
  int ok = scope_checks();
  /* Arena limits below one chunk must still serve smaller allocations. */
  Arena small;
  arena_init(&small,4096);
  if (!arena_alloc(&small,16)) {
    fprintf(stderr,"FAIL api: small arena failed\n");
    ok = 0;
  }
  arena_release(&small);

  /* NUL inside a comment must be rejected even through check_source directly. */
  const char nul_src[] = "-- a\0b\ndef x : Nat := 0\n";
  K k;
  kernel_init(&k);
  if (check_source(&k,"nul.lang",nul_src,sizeof nul_src - 1) ||
      !k.diag.set || strcmp(k.diag.code,"LEX_NUL")) {
    fprintf(stderr,"FAIL api: expected LEX_NUL for comment NUL\n");
    ok = 0;
  }
  arena_release(&k.arena);

  /* Failing binder elaboration must leave k->env clean (no dangling stack link). */
  const char bad_binder[] = "def bad : (x : Unknown) -> Nat := fun x => 0\n";
  kernel_init(&k);
  if (check_source(&k,"binder.lang",bad_binder,sizeof bad_binder - 1) ||
      !k.diag.set || strcmp(k.diag.code,"NAME_UNKNOWN") || k.env != NULL) {
    fprintf(stderr,"FAIL api: bad binder left corrupted k->env\n");
    ok = 0;
  }
  arena_release(&k.arena);

  /* Multi-source checking must enforce MAX_DEFS across calls without overflow. */
  kernel_init(&k);
  k.count = MAX_DEFS;
  const char one_def[] = "def extra : Nat := 0\n";
  if (check_source(&k,"extra.lang",one_def,sizeof one_def - 1) ||
      !k.diag.set || strcmp(k.diag.code,"CHECK_LIMIT")) {
    fprintf(stderr,"FAIL api: expected CHECK_LIMIT when k.count == MAX_DEFS\n");
    ok = 0;
  }
  arena_release(&k.arena);

  /* Fiber proof checking must work at high caller depth and propagate CHECK_WORK. */
  const char eq_src[] =
    "def e : Equiv Unit Unit := equiv Unit Unit (fun x => x) (fun x => x) (fun x => refl) (fun x => refl)\n";
  kernel_init(&k);
  k.depth = MAX_DEPTH - 24;
  if (!check_source(&k,"deep-equiv.lang",eq_src,sizeof eq_src - 1) || k.diag.set) {
    fprintf(stderr,"FAIL api: equiv at high caller depth failed (%s)\n",
            k.diag.set ? k.diag.code : "none");
    ok = 0;
  }
  arena_release(&k.arena);

  kernel_init(&k);
  k.work = MAX_WORK - 500;
  if (check_source(&k,"tight-work.lang",eq_src,sizeof eq_src - 1) ||
      !k.diag.set || strcmp(k.diag.code,"CHECK_WORK")) {
    fprintf(stderr,"FAIL api: expected CHECK_WORK from fiber check, got %s\n",
            k.diag.set ? k.diag.code : "accept");
    ok = 0;
  }
  arena_release(&k.arena);

  kernel_init(&k);
  k.arena.limit_bytes = k.arena.used_bytes + 65536;
  if (check_source(&k,"tight-mem.lang",eq_src,sizeof eq_src - 1) ||
      !k.diag.set || strcmp(k.diag.code,"CHECK_MEMORY")) {
    fprintf(stderr,"FAIL api: expected CHECK_MEMORY from fiber OOM, got %s\n",
            k.diag.set ? k.diag.code : "accept");
    ok = 0;
  }
  arena_release(&k.arena);
  return ok;
}

int main(int argc, char **argv) {
  unsigned char seen[4096] = {0};
  if (argc < 2 || argc > 4097) return 2;
  FILE *f = fopen("test/s2/refuse/expect.txt","rb");
  if (!f) return 2;
  int failed = 0, io = 0;
  unsigned count = 0;
  char line[256], file[128], code[64], more[2];
  while (fgets(line,sizeof line,f)) {
    if (count >= 4096 || !strchr(line,'\n') ||
        sscanf(line,"%127s %63s %1s",file,code,more) != 2 ||
        strchr(file,'/') || strstr(file,"..")) {
      failed = 1;
      break;
    }
    int i = 1;
    while (i < argc && strcmp(argv[i],file)) ++i;
    if (i == argc || seen[i-1]) {
      if (fprintf(stderr,"unexpected or duplicate refusal %s\n",file) < 0) io = 1;
      failed = 1;
      break;
    }
    seen[i-1] = 1;
    if (!one(file,code)) failed = 1;
    ++count;
  }
  if (ferror(f)) io = 1;
  if (!feof(f) || count != (unsigned)(argc-1)) failed = 1;
  for (int i = 1; i < argc; ++i) {
    if (!seen[i-1]) {
      if (fprintf(stderr,"unlisted refusal %s\n",argv[i]) < 0) io = 1;
      failed = 1;
    }
  }
  if (fclose(f)) io = 1;
  if (!api_checks()) failed = 1;
  if (printf("Vigil refusals: %u checked\n",count) < 0 || fflush(stdout) || io) return 2;
  return failed ? 1 : 0;
}
