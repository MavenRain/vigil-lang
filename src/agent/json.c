/* Bounded JSON reader and writer for one MCP stdio frame. */
#include <string.h>
#include "agent/json.h"

void append_text(Text *out, const char *bytes, size_t n) {
  if (out->failed || n > out->cap-out->n) {
    out->failed = 1;
    return;
  }
  memcpy(out->data+out->n,bytes,n);
  out->n += n;
  out->data[out->n] = 0;
}

void put_text(Text *out, const char *s) { append_text(out,s,strlen(s)); }

void put_number(Text *out, uint64_t n) {
  char digits[20];
  size_t i = sizeof digits;
  do {
    digits[--i] = (char)('0'+n%10);
    n /= 10;
  } while (n);
  append_text(out,digits+i,sizeof digits-i);
}

/* Accept only the shortest form of a Unicode scalar. */
static size_t utf8(const char *s, size_t n) {
  const unsigned char *p = (const unsigned char *)s;
  if (!n) return 0;
  if (p[0] < 128) return 1;
  if (p[0] < 0xc2 || p[0] > 0xf4) return 0;
  size_t k = p[0] < 0xe0 ? 2 : p[0] < 0xf0 ? 3 : 4;
  if (k > n) return 0;
  for (size_t i = 1; i < k; ++i) if ((p[i]&0xc0) != 0x80) return 0;
  if ((p[0] == 0xe0 && p[1] < 0xa0) || (p[0] == 0xed && p[1] > 0x9f) ||
      (p[0] == 0xf0 && p[1] < 0x90) || (p[0] == 0xf4 && p[1] > 0x8f)) return 0;
  return k;
}

void quote_text(Text *out, const char *s, size_t n) {
  static const char hex[] = "0123456789abcdef";
  put_text(out,"\"");
  for (size_t i = 0; i < n && !out->failed;) {
    unsigned char c = (unsigned char)s[i];
    size_t k = utf8(s+i,n-i);
    if (c == '\\' || c == '"') {
      put_text(out,"\\");
      append_text(out,s+i,1);
    } else if (c == '\n') put_text(out,"\\n");
    else if (c == '\r') put_text(out,"\\r");
    else if (c == '\t') put_text(out,"\\t");
    else if (c < 32 || !k) {
      char escape[6] = {'\\','u','0','0',hex[c>>4],hex[c&15]};
      append_text(out,escape,sizeof escape);
    } else append_text(out,s+i,k);
    i += k ? k : 1;
  }
  put_text(out,"\"");
}

void put_string(Text *out, const char *s) { quote_text(out,s,strlen(s)); }

typedef struct {
  char *s;
  size_t at, n;
  Json *next, *end;
} Reader;

static int peek(const Reader *r) {
  return r->at < r->n ? (unsigned char)r->s[r->at] : -1;
}

static int take(Reader *r, int c) {
  if (peek(r) != c) return 0;
  ++r->at;
  return 1;
}

static void space(Reader *r) {
  while (take(r,' ') || take(r,'\t') || take(r,'\r') || take(r,'\n')) {}
}

static int hexword(Reader *r, unsigned *code) {
  *code = 0;
  for (int i = 0; i < 4; ++i) {
    int c = peek(r);
    unsigned h;
    if (c >= '0' && c <= '9') h = (unsigned)(c-'0');
    else if (c >= 'A' && c <= 'F') h = (unsigned)(c-'A'+10);
    else if (c >= 'a' && c <= 'f') h = (unsigned)(c-'a'+10);
    else return 0;
    *code = 16 * *code + h;
    ++r->at;
  }
  return 1;
}

/* A decoded escape never writes more bytes than it consumed. */
static int escape(Reader *r, char *dst, size_t *len) {
  static const char codes[] = "\"\\/bfnrt";
  static const char values[] = "\"\\/\b\f\n\r\t";
  for (size_t i = 0; i < sizeof codes-1; ++i)
    if (take(r,codes[i])) { dst[(*len)++] = values[i]; return 1; }
  unsigned u, low;
  if (!take(r,'u') || !hexword(r,&u)) return 0;
  if (u >= 0xd800 && u <= 0xdbff) {
    if (!take(r,'\\') || !take(r,'u') || !hexword(r,&low) ||
        low < 0xdc00 || low > 0xdfff) return 0;
    u = 0x10000 + ((u-0xd800)<<10) + low-0xdc00;
  } else if (u >= 0xdc00 && u <= 0xdfff) return 0;
  if (u < 128) dst[(*len)++] = (char)u;
  else {
    int shift = u < 0x800 ? 6 : u < 0x10000 ? 12 : 18;
    unsigned lead = shift == 6 ? 0xc0 : shift == 12 ? 0xe0 : 0xf0;
    dst[(*len)++] = (char)(lead | (u >> shift));
    while (shift) {
      shift -= 6;
      dst[(*len)++] = (char)(0x80 | ((u >> shift)&63));
    }
  }
  return 1;
}

static int string_value(Reader *r, Json *v) {
  if (!take(r,'"')) return 0;
  char *dst = r->s+r->at;
  v->kind = J_STRING;
  v->bytes = dst;
  v->n = 0;
  while (!take(r,'"')) {
    if (peek(r) < 32) return 0;
    if (take(r,'\\')) {
      if (!escape(r,dst,&v->n)) return 0;
    } else {
      size_t k = utf8(r->s+r->at,r->n-r->at);
      if (!k) return 0;
      memmove(dst+v->n,r->s+r->at,k);
      v->n += k;
      r->at += k;
    }
  }
  dst[v->n] = 0;
  return 1;
}

static int digits(Reader *r) {
  size_t start = r->at;
  while (peek(r) >= '0' && peek(r) <= '9') ++r->at;
  return start != r->at;
}

static int primitive(Reader *r, Json *v) {
  static const char *const literals[] = {"true","false","null"};
  v->kind = J_OTHER;
  for (int i = 0; i < 3; ++i) {
    size_t n = strlen(literals[i]);
    if (n <= r->n-r->at && !memcmp(r->s+r->at,literals[i],n)) {
      r->at += n;
      return 1;
    }
  }
  size_t start = r->at;
  take(r,'-');
  if (!take(r,'0') && !digits(r)) return 0;
  v->kind = J_INTEGER;
  if (take(r,'.')) {
    v->kind = J_OTHER;
    if (!digits(r)) return 0;
  }
  if (take(r,'e') || take(r,'E')) {
    v->kind = J_OTHER;
    if (!take(r,'+')) take(r,'-');
    if (!digits(r)) return 0;
  }
  v->bytes = r->s+start;
  v->n = r->at-start;
  return 1;
}

static int value(Reader *r, int depth) {
  if (depth > JSON_DEPTH || r->next == r->end) return 0;
  Json *v = r->next++;
  space(r);
  int c = peek(r);
  if (c == '{' || c == '[') {
    ++r->at;
    v->kind = c == '{' ? J_OBJECT : J_ARRAY;
    v->n = 0;
    int close = c == '{' ? '}' : ']';
    space(r);
    if (!take(r,close)) {
      for (;;) {
        if (c == '{') {
          if (v->n == JSON_KEYS || r->next == r->end) return 0;
          Json *key = r->next++;
          if (!string_value(r,key)) return 0;
          key->after = r->next;
          for (Json *p = v+1; p < key; p = (p+1)->after)
            if (p->n == key->n && !memcmp(p->bytes,key->bytes,p->n)) return 0;
          space(r);
          if (!take(r,':')) return 0;
        }
        if (!value(r,depth+1)) return 0;
        ++v->n;
        space(r);
        if (take(r,close)) break;
        if (!take(r,',')) return 0;
        space(r);
      }
    }
  } else if (c == '"') {
    if (!string_value(r,v)) return 0;
  } else if (!primitive(r,v)) return 0;
  v->after = r->next;
  return 1;
}

Json *json_parse(char *input, size_t size, Json nodes[JSON_NODES]) {
  Reader r = {input,0,size,nodes,nodes+JSON_NODES};
  if (!value(&r,0)) return NULL;
  space(&r);
  return r.at == r.n ? nodes : NULL;
}

int string_is(const Json *v, const char *s) {
  return v && v->kind == J_STRING && v->n == strlen(s) && !memcmp(v->bytes,s,v->n);
}

const Json *member(const Json *obj, const char *name) {
  if (!obj || obj->kind != J_OBJECT) return NULL;
  for (const Json *p = obj+1; p < obj->after; p = (p+1)->after)
    if (string_is(p,name)) return p+1;
  return NULL;
}
