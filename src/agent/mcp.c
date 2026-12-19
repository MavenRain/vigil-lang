/* A local MCP server. The client supplies text, never a path or command. */
#include <stdlib.h>
#include <string.h>
#include "agent/json.h"

enum { FRAME_MAX = 7 * SOURCE_MAX, REPLY_MAX = 8 * SOURCE_MAX, ID_MAX = 4096 };
typedef enum { START, NEGOTIATED, READY } Phase;
typedef struct {
  Tool tool;
  const char *name, *description;
} Service;

static const Service services[] = {
  {TOOL_CHECK,"check","Check one Vigil program, including every scalar bound."},
  {TOOL_JSON,"check_json","Return vigil-check-v1 counts and the first diagnostic with a hint."},
  {TOOL_FMT,"fmt","Print canonical Vigil source after admission. Comments are omitted."}
};
#define SERVICE_COUNT (sizeof services / sizeof services[0])

static void begin(Text *out, const Json *id) {
  put_text(out,"{\"jsonrpc\":\"2.0\",\"id\":");
  if (!id) put_text(out,"null");
  else if (id->kind == J_INTEGER) append_text(out,id->bytes,id->n);
  else quote_text(out,id->bytes,id->n);
}

static void fault(Text *out, const Json *id, const char *code, const char *message) {
  begin(out,id);
  put_text(out,",\"error\":{\"code\":");
  put_text(out,code);
  put_text(out,",\"message\":");
  put_string(out,message);
  put_text(out,"}}");
}

static void list(Text *out, const Json *id) {
  begin(out,id);
  put_text(out,",\"result\":{\"tools\":[");
  for (size_t i = 0; i < SERVICE_COUNT; ++i) {
    if (i) put_text(out,",");
    put_text(out,"{\"name\":");
    put_string(out,services[i].name);
    put_text(out,",\"description\":");
    put_string(out,services[i].description);
    put_text(out,",\"inputSchema\":{\"type\":\"object\",\"properties\":{"
                 "\"source\":{\"type\":\"string\",\"description\":\"Vigil source, at most 1 MiB\"}},"
                 "\"required\":[\"source\"],\"additionalProperties\":false},"
                 "\"annotations\":{\"readOnlyHint\":true,\"openWorldHint\":false}}");
  }
  put_text(out,"]}}");
}

static void call(Text *out, const Json *id, const Json *params, char *buffer) {
  const Json *args = member(params,"arguments");
  const Json *source = member(args,"source");
  const Json *name = member(params,"name");
  size_t i = 0;
  while (i < SERVICE_COUNT && !string_is(name,services[i].name)) ++i;
  if (i == SERVICE_COUNT || !source || source->kind != J_STRING || args->n != 1) {
    fault(out,id,"-32602","Expected a known tool with one source string");
    return;
  }
  K k;
  kernel_init(&k);
  Text text = {buffer,0,SOURCE_MAX,0};
  int ok = source_tool(&k,services[i].tool,"<source>",source->bytes,source->n,&text);
  if (!ok && !text.n) {
    text.failed = 0;
    put_text(&text,k.diag.code);
    put_text(&text,": ");
    if (k.diag.def[0]) {
      put_text(&text,k.diag.def);
      put_text(&text,": ");
    }
    put_text(&text,k.diag.msg);
  }
  begin(out,id);
  put_text(out,",\"result\":{\"content\":[{\"type\":\"text\",\"text\":");
  quote_text(out,text.data,text.n);
  put_text(out,"}],\"isError\":");
  put_text(out,ok ? "false}}" : "true}}");
  arena_release(&k.arena);
}

static int client(const Json *params) {
  const Json *version = member(params,"protocolVersion");
  const Json *info = member(params,"clientInfo");
  const Json *caps = member(params,"capabilities");
  const Json *name = member(info,"name");
  const Json *release = member(info,"version");
  return version && version->kind == J_STRING && caps && caps->kind == J_OBJECT &&
         name && name->kind == J_STRING && release && release->kind == J_STRING;
}

static void respond(Text *out, Phase *phase, const Json *request, char *buffer) {
  const Json *id = member(request,"id");
  const Json *method = member(request,"method");
  const Json *params = member(request,"params");
  if (!request) {
    fault(out,NULL,"-32700","Invalid JSON or frame limit");
  } else if (!string_is(member(request,"jsonrpc"),"2.0") ||
             !method || method->kind != J_STRING ||
             (id && ((id->kind != J_INTEGER && id->kind != J_STRING) || id->n > ID_MAX))) {
    fault(out,NULL,"-32600","Invalid request");
  } else if (!id) {
    if (*phase == NEGOTIATED && string_is(method,"notifications/initialized") &&
        (!params || params->kind == J_OBJECT)) *phase = READY;
  } else if (params && params->kind != J_OBJECT) {
    fault(out,id,"-32602","Expected object parameters");
  } else if (string_is(method,"ping")) {
    begin(out,id);
    put_text(out,",\"result\":{}}");
  } else if (string_is(method,"initialize")) {
    if (*phase != START) fault(out,id,"-32600","Already initialized");
    else if (!client(params)) fault(out,id,"-32602","Expected protocolVersion, clientInfo and capabilities");
    else {
      begin(out,id);
      put_text(out,",\"result\":{\"protocolVersion\":\"2025-06-18\","
                   "\"capabilities\":{\"tools\":{\"listChanged\":false}},"
                   "\"serverInfo\":{\"name\":\"vigil-lang\",\"version\":\"13\"}}}");
      *phase = NEGOTIATED;
    }
  } else if (*phase != READY) {
    fault(out,id,"-32002","Initialize the session first");
  } else if (string_is(method,"tools/list")) {
    if (member(params,"cursor")) fault(out,id,"-32602","No cursor is available");
    else list(out,id);
  } else if (string_is(method,"tools/call")) {
    call(out,id,params,buffer);
  } else {
    fault(out,id,"-32601","Method not found");
  }
}

int serve_tools(Diag *diag) {
  char *line = malloc(FRAME_MAX);
  char *reply = malloc(REPLY_MAX+1);
  char *buffer = malloc(SOURCE_MAX+1);
  Json *nodes = malloc(JSON_NODES * sizeof *nodes);
  int ok = line && reply && buffer && nodes;
  if (!ok) diag_fail(diag,"CHECK_MEMORY",NULL,"cannot allocate MCP buffers");
  Phase phase = START;
  while (ok) {
    size_t n = 0;
    int c, over = 0;
    while ((c = fgetc(stdin)) != EOF && c != '\n') {
      if (n < FRAME_MAX) line[n++] = (char)c;
      else over = 1;
    }
    if (ferror(stdin)) {
      ok = diag_fail(diag,"IO",NULL,"cannot read MCP input");
      break;
    }
    if (c == EOF && !n) break;
    Text out = {reply,0,REPLY_MAX,0};
    respond(&out,&phase,over ? NULL : json_parse(line,n,nodes),buffer);
    if (out.failed || (out.n && (fwrite(reply,1,out.n,stdout) != out.n ||
                                 fputc('\n',stdout) == EOF || fflush(stdout))))
      ok = diag_fail(diag,"IO",NULL,"cannot write MCP response");
    if (c == EOF) break;
  }
  free(nodes);
  free(buffer);
  free(reply);
  free(line);
  return ok;
}
