#include <string.h>
#include "total/total.h"

int read_source(K *k, const char *path, const char **src, size_t *length) {
  char *text = arena_alloc(&k->arena, SOURCE_MAX+1);
  if (!text) return diag_fail(&k->diag,"CHECK_MEMORY",NULL,"source arena exhausted");
  FILE *fp = fopen(path,"rb");
  if (!fp) return diag_fail(&k->diag,"IO",NULL,"cannot open %s",path);
  size_t size = fread(text,1,SOURCE_MAX+1,fp);
  int err = ferror(fp);
  if (fclose(fp) || err) return diag_fail(&k->diag,"IO",NULL,"cannot read %s",path);
  if (size > SOURCE_MAX) return diag_fail(&k->diag,"IO_SIZE",NULL,"source exceeds 1 MiB");
  *src = text;
  *length = size;
  return 1;
}

int compile_file(K *k, const char *path, Program *program) {
  const char *src = NULL;
  size_t length = 0;
  return read_source(k,path,&src,&length) && check_source(k,path,src,length) &&
         admit(k,program);
}
