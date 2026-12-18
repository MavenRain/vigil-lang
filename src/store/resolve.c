/* The parser supplies trees. Resolve before rendering. Generated binder
   names and slot symbols cannot capture each other, even after a rename. */
#include "store/internal.h"
#include "kernel/elab.h"

int fault(Report *r, const char *code, const char *name, const char *message) {
  if (!r->code[0]) {
    Digest d;
    snprintf(r->code,sizeof r->code,"%s",code);
    snprintf(r->name,sizeof r->name,"%s",name ? name : "");
    snprintf(r->message,sizeof r->message,"%s",message);
    digest_init(&d,"vigil.s3.failure");
    digest_text(&d,r->code);
    digest_text(&d,r->name);
    digest_text(&d,r->message);
    digest_finish(&d,r->id);
  }
  return 0;
}

static int initial(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

int valid_name(const char *s) {
  static const char *const keywords[] = {"def","rec","fun","family","axiom","Type","Sigma"};
  if (!s || !initial(*s) || strlen(s) >= 64 || kernel_reserved(s)) return 0;
  for (size_t i=0;i<sizeof keywords/sizeof keywords[0];i++)
    if (!strcmp(s,keywords[i])) return 0;
  for (size_t i=1;s[i];i++)
    if (!initial(s[i]) && (s[i]<'0' || s[i]>'9') && s[i]!=39) return 0;
  return 1;
}

int problem(Plan *p, Item *s, const char *code, const char *message) {
  return fault(p->r,code,s ? s->name : NULL,message);
}

int diagnostic(Plan *p, Item *s) {
  Diag *d = &p->k.diag;
  if (!d->set) return problem(p,s,"STORE_FORMAT","invalid definition record");
  if (!s) s = by_symbol(p,d->def);
  return fault(p->r,d->code,s ? s->name : d->def,d->msg);
}

void *space(Plan *p, size_t n) {
  void *v = n <= ((size_t)256<<20) ? arena_alloc(&p->k.arena,n) : NULL;
  if (!v) problem(p,NULL,"CHECK_MEMORY","store arena exhausted");
  return v;
}

int append_bytes(Plan *p, Bytes *buf, const void *data, size_t n) {
  if (n > MAX_IMAGE-buf->n)
    return problem(p,NULL,"CHECK_LIMIT","record exceeds 16 MiB");
  if (n+buf->n > buf->cap) {
    unsigned cap = buf->cap ? buf->cap : 128;
    while (cap < buf->n+n) cap *= 2;
    unsigned char *v = space(p,cap);
    if (!v) return 0;
    if (buf->n) memcpy(v,buf->data,buf->n);
    buf->data = v;
    buf->cap = cap;
  }
  if (n) memcpy(buf->data+buf->n,data,n);
  buf->n += (unsigned)n;
  return 1;
}

Item *by_name(Plan *p, const char *name) {
  for (int i=1;i<=p->count;i++)
    if (!strcmp(name,p->items[i].name)) return p->items+i;
  return NULL;
}

Item *by_symbol(Plan *p, const char *s) {
  unsigned i = 0;
  if (!s || *s != 'g' || s[1] == '0') return NULL;
  for (s++;*s;s++) {
    if (*s<'0' || *s>'9') return NULL;
    i = 10*i+(unsigned)(*s-'0');
    if (i > (unsigned)p->count) return NULL;
  }
  return i ? p->items+i : NULL;
}

typedef struct Scope Scope;
struct Scope {
  const char *input, *output;
  const Scope *outer;
};

static int resolve(Plan *p, Item *s, const Scope *env, const Term *src,
                   const Term **out, const Term *shared, unsigned depth) {
  if (depth >= MAX_DEPTH || !spend(&p->k))
    return problem(p,s,"CHECK_DEPTH","resolved syntax is too deep or costly");
  Term *t = space(p,sizeof *t);
  if (!t) return 0;
  *out = t;
  *t = *src;
  if (t->kind == TERM_VAR) {
    if (kernel_reserved(t->name)) return 1;
    for (const Scope *e=env;e;e=e->outer) {
      if (e->input && !strcmp(t->name,e->input)) {
        t->name = e->output;
        return 1;
      }
    }
    Item *target = s->edited ? by_name(p,t->name) : by_symbol(p,t->name);
    if (!target) {
      char msg[256];
      snprintf(msg,sizeof msg,"%d:%d: unknown name %.160s",t->line,t->col,t->name);
      return problem(p,s,"NAME_UNKNOWN",msg);
    }
    if (target == s) return problem(p,s,"REFUSE_REC","self reference");
    s->deps[target->slot] = 1;
    t->name = target->symbol;
    return 1;
  }
  if (t->grouped) {
    if (!shared) return problem(p,s,"STORE_FORMAT","missing group domain");
    t->left = shared;
  } else if (t->left && !resolve(p,s,env,src->left,&t->left,NULL,depth+1)) return 0;
  if (!t->right) return 1;
  Scope frame = {t->name,NULL,env};
  if (t->kind != TERM_APP && t->name) {
    if (kernel_reserved(t->name))
      return problem(p,s,"REFUSE_NAME","a primitive cannot be rebound");
    char *b = space(p,16);
    if (!b) return 0;
    int n = snprintf(b,16,"v%u",depth);
    if (n < 0 || n >= 16) return problem(p,s,"IO","cannot write binder");
    t->name = b;
    frame.output = b;
    env = &frame;
  }
  return resolve(p,s,env,src->right,&t->right,t->left,depth+1);
}

static int text(Plan *p, Bytes *b, const char *s) {
  return append_bytes(p,b,s,strlen(s));
}

enum { LIVE, PREVIOUS, RESOLVED, DISPLAY };

/* A current namespace name can coincide with an internal binder. Choose
   one fresh spelling per binder depth for a type printed for the user. */
static int local_name(Plan *p, Bytes *b, int mode, const char *name) {
  if (mode != DISPLAY || name[0]!='v' || name[1]<'0' || name[1]>'9')
    return text(p,b,name);
  unsigned depth = 0;
  for (const char *c=name+1;*c;c++) {
    if (*c<'0' || *c>'9') return text(p,b,name);
    depth = 10*depth+(unsigned)(*c-'0');
    if (depth>=MAX_DEPTH) return problem(p,NULL,"STORE_FORMAT","invalid binder depth");
  }
  if (!p->labels[depth]) {
    const char *label = name;
    for (int i=1;by_name(p,label);i++) {
      char *fresh = space(p,24);
      if (!fresh) return 0;
      int n = snprintf(fresh,24,"v%u_%d",depth,i);
      if (n<=0 || n>=24) return problem(p,NULL,"IO","cannot print binder");
      label = fresh;
    }
    p->labels[depth] = label;
  }
  return text(p,b,p->labels[depth]);
}

static int render(Plan *p, Bytes *b, const Term *t, int mode, int nested) {
  char number[32];
  const Term *end = t;
  switch (t->kind) {
    case TERM_NAT: case TERM_UNIV: {
      int n = snprintf(number,sizeof number,"%s%llu",t->kind == TERM_UNIV ? "Type " : "",
                       (unsigned long long)t->nat);
      return n > 0 && (size_t)n < sizeof number && text(p,b,number);
    }
    case TERM_VAR: {
      Item *d = by_symbol(p,t->name);
      if (!d || mode == LIVE) return local_name(p,b,mode,t->name);
      if (mode == DISPLAY) return text(p,b,d->name);
      const char *id = mode == PREVIOUS ? d->old : d->hash;
      return *id && text(p,b,"#") && text(p,b,id);
    }
    case TERM_APP:
      return (!nested || text(p,b,"(")) && render(p,b,t->left,mode,1) &&
             text(p,b," ") && render(p,b,t->right,mode,1) && (!nested || text(p,b,")"));
    case TERM_LAM: case TERM_PI: case TERM_SIGMA:
      break;
  }
  if (nested && !text(p,b,"(")) return 0;
  if (t->kind == TERM_LAM && !text(p,b,"fun ")) return 0;
  if (t->kind == TERM_SIGMA && !text(p,b,"Sigma ")) return 0;
  if (t->name) {
    if (t->left && !text(p,b,"(")) return 0;
    if (!local_name(p,b,mode,t->name)) return 0;
    while (end->right && end->right->grouped) {
      end = end->right;
      if (!end->name || !text(p,b," ") || !local_name(p,b,mode,end->name)) return 0;
    }
    if (t->left && (!text(p,b," : ") || !render(p,b,t->left,mode,0) ||
                    !text(p,b,")"))) return 0;
  } else if (!render(p,b,t->left,mode,1)) return 0;
  const char *sep = t->kind == TERM_LAM ? " => " : t->kind == TERM_PI ? " -> " : " ";
  return text(p,b,sep) && render(p,b,end->right,mode,t->kind == TERM_SIGMA) &&
         (!nested || text(p,b,")"));
}

static const char *render_part(Plan *p, const Term *t, int mode) {
  Bytes b = {0};
  if (!render(p,&b,t,mode,0) || !append_bytes(p,&b,"",1)) return NULL;
  return (const char *)b.data;
}

const char *display_type(Plan *p, Item *s) {
  return render_part(p,s->decl.type,DISPLAY);
}

int render_item(Plan *p, Item *s, int old) {
  int mode = old ? PREVIOUS : RESOLVED;
  s->signature = render_part(p,s->decl.type,mode);
  s->syntax = render_part(p,s->decl.body,mode);
  if (!s->signature || !s->syntax)
    return problem(p,s,"STORE_FORMAT","unresolved reference in definition");
  return 1;
}

int resolve_item(Plan *p, Item *s) {
  Decl *d = &s->decl;
  if (d->kind != DECL_DEF || d->is_rec)
    return problem(p,s,d->kind == DECL_AXIOM ? "REFUSE_AXIOM" :
                   d->kind == DECL_FAMILY ? "REFUSE_DATA" : "REFUSE_REC",
                   "provide a nonrecursive Vigil definition");
  if (!resolve(p,s,NULL,d->type,&d->type,NULL,0) ||
      !resolve(p,s,NULL,d->body,&d->body,NULL,0)) return 0;
  d->name = s->symbol;
  Bytes live = {0};
  if (!text(p,&live,"def ") || !text(p,&live,s->symbol) || !text(p,&live," : ") ||
      !render(p,&live,d->type,LIVE,0) || !text(p,&live," := ") ||
      !render(p,&live,d->body,LIVE,0) || !append_bytes(p,&live,"",1)) return 0;
  if (live.n-1 > STORE_SOURCE)
    return problem(p,s,"IO_SIZE","resolved source exceeds 1 MiB");
  if (!s->edited && (!s->source || strcmp((const char *)live.data,s->source)))
    return problem(p,s,"STORE_FORMAT","invalid stored syntax");
  s->source = (const char *)live.data;
  return 1;
}

static const char *initial_role(const char *name) {
  for (const char *q=name;*q;q++)
    if (q[0]=='_' && q[1]=='_') name = q+2;
  if (!strncmp(name,"test_",5)) return "test";
  if (!strncmp(name,"contract_",9)) return "contract";
  if (!strncmp(name,"proof_",6)) return "proof";
  return "value";
}

int parse_changes(Plan *p, const char *source, size_t n) {
  DeclList list = {0};
  if (!parse_declarations(&p->k,"input",source,n,&list))
    return p->k.diag.set ? fault(p->r,p->k.diag.code,p->k.diag.def,p->k.diag.msg)
                         : problem(p,NULL,"STORE_FORMAT","invalid definition record");
  if (!list.count) return problem(p,NULL,"EMPTY","no definitions in this change");
  for (size_t i=0;i<list.count;i++) {
    Decl d = list.items[i];
    if (!valid_name(d.name)) return fault(p->r,"REFUSE_NAME",d.name,"reserved or long name");
    Item *s = by_name(p,d.name);
    if (!s) {
      if (p->count == MAX_DEFS)
        return fault(p->r,"CHECK_LIMIT",d.name,"more than 2048 definitions");
      int slot = ++p->count;
      s = p->items+slot;
      s->slot = slot;
      strcpy(s->name,d.name);
      strcpy(s->role,initial_role(d.name));
      int len = snprintf(s->symbol,sizeof s->symbol,"g%d",slot);
      if (len <= 0 || (size_t)len >= sizeof s->symbol)
        return problem(p,s,"IO","cannot format slot");
    }
    if (s->edited) return problem(p,s,"REFUSE_NAME","duplicate definition in change");
    const char *previous = s->source;
    const char *domain = s->was ? render_part(p,s->decl.type,LIVE) : NULL;
    if (s->was && !domain) return problem(p,s,"STORE_FORMAT","cannot read saved type");
    memset(s->deps,0,sizeof s->deps);
    s->edited = 1;
    s->decl = d;
    if (!resolve_item(p,s)) return 0;
    if (s->was) {
      /* Two names can share a target today and diverge tomorrow. A caller
         can embed the declared type, including the choice of slot. */
      const char *next = render_part(p,s->decl.type,LIVE);
      if (!next) return problem(p,s,"STORE_FORMAT","cannot read proposed type");
      if (strcmp(domain,next)) s->recheck = 1;
      s->source_changed = strcmp(previous,s->source) != 0;
    }
  }
  return 1;
}

V signature(Plan *p, const char *text_arg) {
  Bytes b = {0};
  DeclList list = {0};
  Item probe = {0};
  probe.edited = 1;
  strcpy(probe.name,"query");
  if (!text_arg) {
    problem(p,&probe,"PARSE_EXPECT","expected a type expression");
    return NULL;
  }
  if (!text(p,&b,"def query : ") || !text(p,&b,text_arg) || !text(p,&b,"\n := unit"))
    return NULL;
  if (!parse_declarations(&p->k,"signature",(const char *)b.data,b.n,&list)) {
    diagnostic(p,&probe);
    return NULL;
  }
  if (list.count != 1) {
    problem(p,&probe,"PARSE_EXPECT","expected a single type expression");
    return NULL;
  }
  const Term *ty = NULL;
  if (!resolve(p,&probe,NULL,list.items[0].type,&ty,NULL,0)) return NULL;
  K *k = &p->k;
  if (ty->kind == TERM_UNIV && ty->nat == 1) return A(U1);
  V v = type_of(k,ty).val;
  if (k->diag.set) {
    diagnostic(p,&probe);
    return NULL;
  }
  return v;
}
