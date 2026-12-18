/* Public Vigil driver. All verbs share the same admission checks. */
#include <string.h>
#include "total/total.h"
#include "verifier/verifier.h"

static int dispatch(K *k, Program *program, Report *r, int argc, char **argv) {
  const char *cmd = argc > 1 ? argv[1] : "";
  if (argc >= 3 && (!strcmp(cmd,"verifier") || !strcmp(cmd,"calldata"))) {
    if (v11_request(NULL,argv[2],!strcmp(cmd,"calldata"),argc-3,argv+3,r)) return 1;
    return diag_fail(&k->diag,r->code,r->name[0] ? r->name : NULL,"%s",r->message);
  }
  int eval = !strcmp(cmd,"eval") && argc >= 4;
  int roles = !strcmp(cmd,"roles") || !strcmp(cmd,"role-abi");
  int build = (!strcmp(cmd,"build") || !strcmp(cmd,"roles")) &&
              argc == 5 && !strcmp(argv[3],"-o");
  int check = !strcmp(cmd,"check") && argc == 3;
  int list = (!strcmp(cmd,"ir") || !strcmp(cmd,"abi") ||
              !strcmp(cmd,"role-abi")) && argc == 3;
  if (!eval && !build && !check && !list)
    return diag_fail(&k->diag,"USAGE",NULL,
      "langc check|abi|ir|role-abi PROG, eval PROG NAME [ARGS], build|roles PROG -o FILE, "
      "verifier PROG STEM CLAIM, calldata PROG OUTPUT PROOF CLAIM");
  if (!compile_file(k,argv[2],program)) return 0;
  if (roles && !select_roles(k,program)) return 0;
  if (build) return save_wasm(k,program,argv[4]);
  if (eval) return evaluate(k,program,argv[3],argc-4,argv+4);
  if (list) return describe(k,program,!strcmp(cmd,"ir"));
  return puts("ok") >= 0 || diag_fail(&k->diag,"IO",NULL,"cannot write result");
}

int main(int argc, char **argv) {
  K k;
  Program program;
  kernel_init(&k);
  int status = 0;
  Report report = {0};
  int ok = dispatch(&k,&program,&report,argc,argv);
  if (!ok && !k.diag.set) diag_fail(&k.diag,"CORE_CHECK",NULL,"admission failed");
  if (fflush(stdout)) diag_fail(&k.diag,"IO",NULL,"cannot write result");
  if (k.diag.set) {
    diag_print(&k.diag,stderr);
    const char *code = k.diag.code;
    status = (!strncmp(code,"IO",2) || !strcmp(code,"USAGE") ||
              !strcmp(code,"EVAL_ARGS")) ? 2 : 1;
  }
  arena_release(&k.arena);
  return status;
}
