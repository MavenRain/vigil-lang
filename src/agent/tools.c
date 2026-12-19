/* One admission path for file and in-memory source tools. */
#include <stdlib.h>
#include <string.h>
#include "agent/tools.h"

static const char *hint(const char *code) {
  static const char *const hints[][2] = {
    {"NAME_UNKNOWN","Define the name earlier or correct its spelling."},
    {"REFUSE_REC","Replace self-reference with natRec or a supported fold."},
    {"REFUSE_NAME","Choose a fresh, nonreserved name of at most 63 bytes."},
    {"REFUSE_AXIOM","Supply a checked body or pass the premise as a parameter."},
    {"REFUSE_DATA","Use the base types and a checked finite observation."},
    {"PATH_REFL","Reduce both endpoints. Use refl only when they agree."},
    {"PATH_BOUNDARY","Check the body at i0 and i1 against the declared endpoints."},
    {"PATH_FAMILY","Check the endpoint types in the specified family."},
    {"TYPE_LEVEL","Use Type 0 or Type 1 and check the level of the motive."},
    {"TYPE_INFER","Annotate the binder or give the term an expected type."},
    {"TYPE_APPLY","Check the function and the number of arguments."},
    {"TYPE_MISMATCH","Check the declared type and each argument at the reported term."},
    {"ELIM_ARITY","Supply all arguments and cases of the primitive."},
    {"DIM_KIND","Keep equality and directed dimensions in their declared sorts."},
    {"FACE_CAP","Check each side against the cap on the starting face."},
    {"FACE_OVERLAP","Make the sides agree on their common face."},
    {"GLUE_FACE","Check the equivalence and its image on the glue face."},
    {"LEX_NAT_RANGE","Write the value as arithmetic on literals below 2^64."},
    {"LEX_NUL","Remove the NUL byte from the source."},
    {"LEX_CHAR","Check the byte at the reported position and separate adjacent tokens."},
    {"PARSE_EXPECT","Insert the expected token or close the preceding expression."},
    {"SAFETY_WIDTH","Bound every intermediate to at most 256 bits for every input."},
    {"SAFETY_ARITY","Use at most 16 scalar inputs per entry."},
    {"SAFETY_REP","Reduce the entry to supported scalar operations."},
    {"SAFETY_STEPS","Reduce the iteration count or simplify the step."},
    {"IO_SIZE","Keep the source within 1048576 bytes."},
    {"IO","Check the file path and read permissions."},
    {"CHECK_LIMIT","Use at most 2048 definitions."},
    {"CHECK_DEPTH","Split nested terms into smaller definitions."}
  };
  for (size_t i = 0; i < sizeof hints / sizeof hints[0]; ++i)
    if (!strcmp(code,hints[i][0])) return hints[i][1];
  return "Isolate the failing definition and reduce its size or required work.";
}

/* Count completed definitions, including contracts and proofs under
   binders, by the same exposed result type used in the store. This is
   the final observation on this kernel. Preserve the admission result
   even if exposing a type would exceed the remaining work budget. */
static size_t laws(K *k, int *complete) {
  Diag original = k->diag;
  diag_init(&k->diag);
  size_t result = 0;
  for (size_t i = 0; i < k->count && !k->diag.set; ++i) {
    V ty = wh(k,k->defs[i]->item.ty);
    while (ty->op == PI && spend(k)) ty = wh(k,X(ty,2));
    if (!k->diag.set && ty->op == PATH) ++result;
  }
  *complete = !k->diag.set;
  k->diag = original;
  return result;
}

/* Existing diagnostics start with either line:col: or file:line:col:.
   Match the entire filename before interpreting any digits. */
static void location(const Diag *d, const char *file, unsigned *line, unsigned *col) {
  const char *p = d->msg;
  size_t n = strlen(file);
  if ((!strncmp(d->code,"LEX_",4) || !strncmp(d->code,"PARSE_",6)) &&
      !strncmp(p,file,n) && p[n] == ':') p += n+1;
  char *end = NULL;
  if (*p < '0' || *p > '9') return;
  unsigned long l = strtoul(p,&end,10);
  if (*end != ':' || end[1] < '0' || end[1] > '9') return;
  unsigned long c = strtoul(end+1,&end,10);
  if (*end != ':' || l > SOURCE_MAX+1 || c > SOURCE_MAX+1) return;
  *line = (unsigned)l;
  *col = (unsigned)c;
}

static void diagnostic(Text *out, const Diag *d, const char *file, const DeclList *syntax) {
  unsigned line = 0, col = 0;
  location(d,file,&line,&col);
  if (!line) {
    for (size_t i = 0; i < syntax->count; ++i) {
      const Decl *decl = &syntax->items[i];
      if (!strcmp(decl->name,d->def)) {
        line = (unsigned)decl->line;
        col = (unsigned)decl->col;
        break;
      }
    }
  }
  put_text(out,"{\"code\":"); put_string(out,d->code);
  put_text(out,",\"def\":"); put_string(out,d->def);
  put_text(out,",\"line\":"); put_number(out,line);
  put_text(out,",\"col\":"); put_number(out,col);
  put_text(out,",\"message\":"); put_string(out,d->msg);
  put_text(out,",\"hint\":"); put_string(out,hint(d->code));
  put_text(out,"}");
}

static void report(K *k, const char *file, const DeclList *syntax, Text *out) {
  int complete = 0;
  size_t count = laws(k,&complete);
  put_text(out,"{\"schema\":\"vigil-check-v1\",\"ok\":");
  put_text(out,k->diag.set ? "false" : "true");
  put_text(out,",\"counts\":{\"parsed\":"); put_number(out,syntax->count);
  put_text(out,",\"typed\":"); put_number(out,k->count);
  put_text(out,",\"laws_discharged\":"); put_number(out,count);
  if (!complete) put_text(out,",\"laws_complete\":false");
  put_text(out,"},\"diagnostics\":[");
  if (k->diag.set) diagnostic(out,&k->diag,file,syntax);
  put_text(out,"]}\n");
}

int source_tool(K *k, Tool tool, const char *file, const char *src, size_t n, Text *out) {
  DeclList syntax = {0};
  Program program;
  EndpointMap map = {0};
  if (tool == TOOL_FMT && !k->diag.set && n && n <= SOURCE_MAX) {
    map.bytes = n;
    map.lines = 1;
    for (size_t i = 0; i < n; ++i) if (src[i] == '\n') ++map.lines;
    map.start = calloc(map.lines,sizeof *map.start);
    map.mark = calloc(n,1);
    if (!map.start || !map.mark) {
      free(map.start);
      free(map.mark);
      return diag_fail(&k->diag,"CHECK_MEMORY",NULL,"no room for source positions");
    }
    size_t next = 1;
    for (size_t i = 0; i < n; ++i)
      if (src[i] == '\n') map.start[next++] = (unsigned)i+1;
    k->endpoints = &map;
  }
  int ok = !k->diag.set && check_syntax(k,file,src,n,&syntax) && admit(k,&program);
  k->endpoints = NULL;
  if (!ok && !k->diag.set) diag_fail(&k->diag,"CORE_CHECK",NULL,"admission failed");
  switch (tool) {
    case TOOL_JSON:
      report(k,file,&syntax,out);
      break;
    case TOOL_CHECK:
      if (ok) put_text(out,"ok\n");
      break;
    case TOOL_FMT:
      if (ok && !canonical(out,&syntax,&map))
        ok = diag_fail(&k->diag,"FMT_SIZE",NULL,"canonical source exceeds 1 MiB");
      break;
  }
  free(map.start);
  free(map.mark);
  if (out->failed) {
    out->n = 0;
    return diag_fail(&k->diag,"IO_SIZE",NULL,"tool output exceeds its limit");
  }
  return ok;
}

int file_tool(K *k, Tool tool, const char *file, int compare) {
  Text out = {malloc(SOURCE_MAX+1),0,SOURCE_MAX,0};
  if (!out.data) return diag_fail(&k->diag,"CHECK_MEMORY",NULL,"no tool output buffer");
  const char *src = "";
  size_t n = 0;
  /* A read fault still needs a structured check report. */
  read_source(k,file,&src,&n);
  int ok = source_tool(k,tool,file,src,n,&out);
  if (compare) {
    if (ok && (out.n != n || memcmp(out.data,src,n)))
      ok = diag_fail(&k->diag,"FMT_DIFF",NULL,"use langc fmt to print canonical source");
  } else if (out.n && fwrite(out.data,1,out.n,stdout) != out.n) {
    ok = diag_fail(&k->diag,"IO",NULL,"cannot write tool output");
  }
  free(out.data);
  return ok;
}
