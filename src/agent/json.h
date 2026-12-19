#ifndef VIGIL_AGENT_JSON_H
#define VIGIL_AGENT_JSON_H
#include "agent/tools.h"

/* One bounded preorder tree per frame. Strings decode in the input
   buffer. Their lengths include embedded NUL bytes. */
enum { JSON_NODES = 2048, JSON_DEPTH = 32, JSON_KEYS = 128 };
typedef enum { J_OBJECT, J_ARRAY, J_STRING, J_INTEGER, J_OTHER } JsonKind;
typedef struct Json Json;
struct Json {
  JsonKind kind;
  const char *bytes;
  size_t n;
  Json *after;
};

Json *json_parse(char *input, size_t size, Json nodes[JSON_NODES]);
const Json *member(const Json *object, const char *name);
int string_is(const Json *value, const char *s);
void quote_text(Text *out, const char *s, size_t n);

#endif
