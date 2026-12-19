/* Print admitted syntax. Keep binder names and the scope of each group. */
#include <string.h>
#include "agent/tools.h"

static const char *spelling(const char *s) {
  static const char *const aliases[][2] = {
    {"Flag","Bool"}, {"flagYes","true"}, {"flagNo","false"}, {"flagIf","boolIf"},
    {"pack","pair"}, {"witness","first"}, {"payload","second"}, {"Eq","Path"},
    {"symm","inv"}, {"hcomp","hcom"}
  };
  for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; ++i)
    if (!strcmp(s,aliases[i][0])) return aliases[i][1];
  return s;
}

enum { EXPRESSION, APPLICATION, ATOM };
static void term(Text *out, const EndpointMap *map, const Term *t, int context);

/* The domain of (x y : A) is checked before either name is bound.
   Splitting or combining groups can change what A means. */
static const Term *group(Text *out, const EndpointMap *map, const Term *t) {
  const Term *dom = t->left;
  if (dom) put_text(out,"(");
  put_text(out,t->name);
  while (t->right->kind == t->kind && t->right->grouped) {
    t = t->right;
    put_text(out," ");
    put_text(out,t->name);
  }
  if (dom) {
    put_text(out," : ");
    term(out,map,dom,EXPRESSION);
    put_text(out,")");
  }
  return t->right;
}

/* Only reached after elaboration, which limits nesting and application depth. */
static void term(Text *out, const EndpointMap *map, const Term *t, int context) {
  if (out->failed) return;
  int precedence = t->kind == TERM_LAM || t->kind == TERM_PI ? EXPRESSION :
                   t->kind == TERM_APP ? APPLICATION : ATOM;
  if (precedence < context) put_text(out,"(");
  switch (t->kind) {
    case TERM_VAR: put_text(out,spelling(t->name)); break;
    case TERM_NAT: {
      const unsigned char *mark = endpoint_at(map,t);
      if (mark && *mark) put_text(out,"i");
      put_number(out,t->nat);
      break;
    }
    case TERM_UNIV:
      put_text(out,"Type ");
      put_number(out,t->nat);
      break;
    case TERM_APP:
      term(out,map,t->left,APPLICATION);
      put_text(out," ");
      term(out,map,t->right,ATOM);
      break;
    case TERM_LAM:
      put_text(out,"fun");
      do {
        put_text(out," ");
        t = group(out,map,t);
      } while (t->kind == TERM_LAM);
      put_text(out," => ");
      term(out,map,t,EXPRESSION);
      break;
    case TERM_PI:
      if (t->name) t = group(out,map,t);
      else {
        term(out,map,t->left,APPLICATION);
        t = t->right;
      }
      put_text(out," -> ");
      term(out,map,t,EXPRESSION);
      break;
    case TERM_SIGMA:
      put_text(out,"Sigma ");
      t = group(out,map,t);
      put_text(out," ");
      term(out,map,t,ATOM);
      break;
  }
  if (precedence < context) put_text(out,")");
}

int canonical(Text *out, const DeclList *syntax, const EndpointMap *map) {
  for (size_t i = 0; i < syntax->count && !out->failed; ++i) {
    const Decl *d = &syntax->items[i];
    put_text(out,i ? "\ndef " : "def ");
    put_text(out,d->name);
    put_text(out," : ");
    term(out,map,d->type,EXPRESSION);
    put_text(out," := ");
    term(out,map,d->body,EXPRESSION);
    put_text(out,"\n");
  }
  return !out->failed;
}
