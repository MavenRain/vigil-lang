#ifndef VIGIL_AGENT_TOOLS_H
#define VIGIL_AGENT_TOOLS_H

#include "total/total.h"

typedef enum { TOOL_CHECK, TOOL_JSON, TOOL_FMT } Tool;

/* The caller supplies cap + 1 bytes. Never publish an incomplete result. */
typedef struct {
  char *data;
  size_t n, cap;
  int failed;
} Text;

void append_text(Text *out, const char *bytes, size_t n);
void put_text(Text *out, const char *s);
void put_number(Text *out, uint64_t n);
void put_string(Text *out, const char *s);
int canonical(Text *out, const DeclList *syntax, const EndpointMap *map);
int source_tool(K *k, Tool tool, const char *file, const char *src, size_t n, Text *out);
int file_tool(K *k, Tool tool, const char *file, int compare);
int serve_tools(Diag *diag);

#endif
