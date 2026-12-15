#include <string.h>
#include "total/total.h"

enum { SOURCE_MAX = 1048576 };

int compile_file(K *k, const char *path, Program *program) {
  char *text = arena_alloc(&k->arena, SOURCE_MAX+1);
  if (!text) return diag_fail(&k->diag,"CHECK_MEMORY",NULL,"source arena exhausted");
  FILE *fp = fopen(path,"rb");
  if (!fp) return diag_fail(&k->diag,"IO",NULL,"cannot open %s",path);
  size_t size = fread(text,1,SOURCE_MAX+1,fp);
  int err = ferror(fp);
  if (fclose(fp) || err) return diag_fail(&k->diag,"IO",NULL,"cannot read %s",path);
  if (size > SOURCE_MAX) return diag_fail(&k->diag,"IO_SIZE",NULL,"source exceeds 1 MiB");
  if (memchr(text,0,size)) return diag_fail(&k->diag,"LEX_NUL",NULL,"NUL in source");
  return check_source(k,path,text,size) && admit(k,program);
}
