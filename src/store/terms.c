/* A recipe is a postorder DAG. Neither process addresses, fresh kernel
   numbers nor reduction caches cross the database boundary. The immutable
   image replaces each slot operand with the identity of its target. */
#include "store/internal.h"

static int arity(int op) {
  if (op > BAD && op < ATOMS) return 0;
  switch (op) {
    case VAR: case NUM: case EV_TYPE: case EV_NONE: return 0;
    case FST: case SND: case SUC: case POS: case NEG: case IS0: case IS1:
    case TRUNC: case PARTIAL: case GLOBAL: return 1;
    case APP: case PAIR: case ABSURD: case ADD: case MUL: case SUB: case LE:
    case LT: case EQN: case DP: case MEET: case JOIN: case AND: case OR:
    case UNGLUE: case INC: case EV_ADD: case EV_RETRY: return 2;
    case LAM: case PI: case SIG: case UNIT_ELIM: case SIDE: case PATH:
    case PLAM: case AT: case GLUED: case SQUASH: case EV_SWAP: return 3;
    case BOOL_ELIM: case NAT_REC: case COE: case GLUE: case FOLD_APP:
    case SLH_VOTE: return 4;
    case HCOM: case TR_REC: return 5;
    case EV_IND: case SLH_RECOVER: return 6;
    default: return -1;
  }
}

static int binder_op(uint32_t op) {
  return op == LAM || op == PI || op == SIG || op == PLAM;
}

static void put32(unsigned char *b, uint32_t n) {
  for (int i=0;i<4;i++) b[i] = (unsigned char)(n >> (24-8*i));
}

static int word(Plan *p, Bytes *b, uint32_t n) {
  unsigned char data[4];
  put32(data,n);
  return append_bytes(p,b,data,sizeof data);
}

typedef struct {
  Plan *p;
  Item *s;
  unsigned count, *ids;
} Writer;

static int visit_term(Writer *w, V v, unsigned depth) {
  if (!v) return 1;
  Plan *p = w->p;
  int n = arity(v->op);
  if (!v->id || v->id > p->k.serial || v->count != n+(v->op == FOLD_APP))
    return problem(p,w->s,"CORE_NODE","invalid term in derivation");
  if (w->ids[v->id]) return 1;
  if (depth > MAX_HEIGHT) return problem(p,w->s,"CHECK_DEPTH","term graph too deep");
  if (v->op != GLOBAL)
    for (int i=0;i<n;i++) if (!visit_term(w,X(v,i),depth+1)) return 0;
  if (w->count >= MAX_NODES) return problem(p,w->s,"CHECK_LIMIT","term graph too large");
  w->ids[v->id] = ++w->count;
  Bytes *b = &w->s->recipe;
  if (!word(p,b,(unsigned)v->op)) return 0;
  if (v->op == GLOBAL) return word(p,b,v->num.w[0]);
  if (v->op == NUM)
    for (int i=0;i<LIMBS;i++) if (!word(p,b,v->num.w[i])) return 0;
  for (int i=0;i<n;i++) if (!word(p,b,w->ids[X(v,i)->id])) return 0;
  return 1;
}

static int pack(Writer *w, Typed t) {
  Plan *p = w->p;
  Bytes *b = &w->s->recipe;
  if (!word(p,b,0) || !visit_term(w,t.ty,0) || !visit_term(w,t.val,0)) return 0;
  for (Note *n=w->s->journal;n;n=n->next)
    if (!visit_term(w,n->face,0) || !visit_term(w,n->left,0) ||
        !visit_term(w,n->right,0)) return 0;
  put32(b->data,w->count);
  if (!word(p,b,w->ids[t.ty->id]) || !word(p,b,w->ids[t.val->id])) return 0;
  for (Note *n=w->s->journal;n;n=n->next) {
    if (!word(p,b,(unsigned)n->kind) || !word(p,b,n->face ? w->ids[n->face->id] : 0) ||
        !word(p,b,w->ids[n->left->id]) ||
        !word(p,b,n->right ? w->ids[n->right->id] : 0)) return 0;
  }
  return 1;
}

int encode_terms(Plan *p, Item *s, Typed t) {
  Writer w = {p,s,0,NULL};
  if (p->k.serial > MAX_WORK) return problem(p,s,"CHECK_LIMIT","too many kernel terms");
  w.ids = calloc((size_t)p->k.serial+1,sizeof *w.ids);
  if (!w.ids) return problem(p,s,"CHECK_MEMORY","cannot index derivation");
  /* The old recipe has already been checked. Reuse its capacity.
     The encoder writes every byte of the new logical length. */
  s->recipe.n = 0;
  int ok = pack(&w,t);
  free(w.ids);
  return ok;
}

typedef struct {
  const unsigned char *data;
  unsigned n, at;
} Cursor;

static int take(Cursor *c, uint32_t *value) {
  if (c->n-c->at < 4) return 0;
  uint32_t x = 0;
  for (int i=0;i<4;i++) x = (x<<8) | c->data[c->at++];
  *value = x;
  return 1;
}

static int root(Cursor *c, uint32_t *v, uint32_t n) {
  return take(c,v) && *v && *v <= n;
}

/* Runtime sharing depends on which names were used. Canonical sharing
   depends only on the resolved children. Bound variables use de Bruijn
   indices. Number free variables of open judgments in first-use order
   across the whole journal, so their relationships survive. */
typedef struct {
  unsigned offset, memo, scope, var;
  unsigned char seen;
} Wire;
typedef struct {
  unsigned offset, size, next;
} Interned;
typedef struct Context Context;
struct Context {
  uint32_t var;
  unsigned number;
  const Context *parent;
};
typedef struct {
  Plan *p;
  Item *s;
  int old, slots;
  Wire *wire;
  Interned *table;
  unsigned *heads;
  unsigned mask, used, capacity, contexts, free_vars, visits;
} Canon;

static int charge(Canon *c) {
  if (++c->visits <= MAX_WORK) return 1;
  return problem(c->p,c->s,"CHECK_WORK","identity traversal too costly");
}

static unsigned intern(Canon *c, const unsigned char *key, unsigned size) {
  /* This table index never stands for equality. Compare every byte. */
  uint32_t bucket = 2166136261u;
  for (unsigned i=0;i<size;i++) bucket = (bucket ^ key[i])*16777619u;
  bucket &= c->mask;
  Bytes *image = &c->s->image;
  for (unsigned i=c->heads[bucket];i;i=c->table[i].next) {
    if (!charge(c)) return 0;
    Interned *v = c->table+i;
    if (v->size == size && !memcmp(image->data+v->offset,key,size)) return i;
  }
  if (c->used >= MAX_NODES) {
    problem(c->p,c->s,"CHECK_LIMIT","too many resolved nodes");
    return 0;
  }
  if (c->used == c->capacity) {
    unsigned capacity = c->capacity*2;
    if (capacity > MAX_NODES) capacity = MAX_NODES;
    Interned *more = realloc(c->table,(capacity+1)*sizeof *more);
    if (!more) {
      problem(c->p,c->s,"CHECK_MEMORY","cannot grow identity table");
      return 0;
    }
    c->table = more;
    c->capacity = capacity;
  }
  unsigned i = ++c->used;
  c->table[i].offset = image->n;
  c->table[i].size = size;
  c->table[i].next = c->heads[bucket];
  c->heads[bucket] = i;
  if (!append_bytes(c->p,image,key,size)) return 0;
  return i;
}

static unsigned variable(Canon *c, const Context *env, uint32_t x) {
  unsigned i = 1;
  for (;env;env=env->parent,i++) {
    if (!charge(c)) return 0;
    if (x == env->var) return i;
  }
  if (!c->wire[x].var) c->wire[x].var = ++c->free_vars;
  return 0x80000000u | c->wire[x].var;
}

static unsigned canonical(Canon *c, uint32_t x, const Context *env, unsigned depth) {
  if (depth > MAX_HEIGHT || !charge(c)) return 0;
  Wire *w = c->wire+x;
  w->seen = 1;
  unsigned scope = env ? env->number : 0;
  if (w->memo && w->scope == scope) return w->memo;
  Cursor cur = {c->s->recipe.data,c->s->recipe.n,w->offset};
  uint32_t op;
  if (!take(&cur,&op)) return 0;
  unsigned char key[4+KEY_SIZE];
  unsigned size = 4;
  put32(key,op);
  if (op == GLOBAL) {
    uint32_t slot;
    if (!take(&cur,&slot)) return 0;
    Item *d = c->p->items+slot;
    if (c->slots) {
      put32(key+size,slot);
      size += 4;
    } else {
      memcpy(key+size,c->old ? d->old : d->hash,KEY_SIZE-1);
      size += KEY_SIZE-1;
    }
  } else if (op == NUM) {
    memcpy(key+size,cur.data+cur.at,4*LIMBS);
    size += 4*LIMBS;
  } else if (op == VAR) {
    unsigned v = variable(c,env,x);
    if (!v) return 0;
    put32(key+size,v);
    size += 4;
  } else {
    int binds = binder_op(op);
    Context next = {0,0,env};
    if (binds) {
      if (!take(&cur,&next.var)) return 0;
      Cursor var = {cur.data,cur.n,c->wire[next.var].offset};
      uint32_t tag;
      if (!take(&var,&tag) || tag != VAR) return 0;
      c->wire[next.var].seen = 1;
      next.number = ++c->contexts;
    }
    for (int i=binds;i<arity((int)op);i++) {
      uint32_t child;
      if (!take(&cur,&child)) return 0;
      unsigned id = canonical(c,child,binds && i == 2 ? &next : env,depth+1);
      if (!id) return 0;
      put32(key+size,id);
      size += 4;
    }
  }
  w->scope = scope;
  w->memo = intern(c,key,size);
  return w->memo;
}

static int freeze(Canon *c, Cursor cur, uint32_t count) {
  Bytes roots = {0};
  Plan *p = c->p;
  Bytes *image = &c->s->image;
  /* Each previous view was consumed before this pass. Only the
     digest of the slot view survives the next canonicalization. */
  image->n = 0;
  if (!word(p,image,0)) return 0;
  /* Two term roots, then kind, optional face and two term operands. */
  unsigned index = 0;
  while (cur.at < cur.n) {
    uint32_t x;
    if (!take(&cur,&x)) return 0;
    int kind = index >= 2 && (index-2)%4 == 0;
    unsigned v = kind || !x ? x : canonical(c,x,NULL,0);
    if ((x && !v) || !word(p,&roots,v)) return 0;
    index++;
  }
  for (uint32_t i=1;i<=count;i++) if (!c->wire[i].seen) return 0;
  put32(image->data,c->used);
  return append_bytes(p,image,roots.data,roots.n);
}

/* An exposed type can change its reference choice while remaining
   convertible. Compare syntax up to alpha here. In particular, never
   unfold two different globals just because they currently agree. */
static int same_shape(K *k, V a, V b) {
  if (a == b) return 1;
  if (a->op != b->op || a->count != b->count || a->op == VAR) return 0;
  if (a->op == GLOBAL) return a->num.w[0] == b->num.w[0];
  if (a->op == NUM) return !compare(a->num,b->num);
  if (!enter(k)) return 0;
  int ok = 1;
  if (binder(a)) {
    V x = fresh(k,NULL);
    V l = inst(k,a,x);
    V r = inst(k,b,x);
    ok = same_shape(k,X(a,1),X(b,1)) && same_shape(k,l,r);
  } else {
    for (int i=0;i<a->count && ok;i++) ok = same_shape(k,X(a,i),X(b,i));
  }
  k->depth--;
  return ok && !k->diag.set;
}

/* Check every saved equality in the new graph. Comparisons that controlled
   a branch, head reductions and restrictions are part of the evidence too. */
int replay_observation(Plan *p, Item *s, uint32_t kind, V face, V a, V b, int *result) {
  K *k = &p->k;
  if (kind == EXPOSED) {
    V head = wh(k,a);
    *result = same_shape(k,head,b);
  } else *result = face ? under(k,face,a,b) : equal(k,a,b);
  return !k->diag.set || diagnostic(p,s);
}

static int replay_one(Plan *p, Item *s, uint32_t kind, V face, V a, V b) {
  int result;
  p->r->replayed++;
  if (!replay_observation(p,s,kind,face,a,b,&result)) return 0;
  if (result != (kind == DISTINCT)) return 1;
  if (kind != CONVERTS) {
    s->recheck = 1;
    return 1;
  }
  char detail[256];
  int n = snprintf(detail,sizeof detail,
    "obligation %u (conversion%s) failed after substitution",s->obligations,
    face ? " under a face" : "");
  return problem(p,s,"CONVERSION",n > 0 ? detail : "conversion failed");
}

/* In validation mode this reads the wire format without allocating a
   kernel node. Backward indices make malformed cycles unrepresentable. */
static int unpack(Plan *p, Item *s, Canon *canon, Typed *t, V *nodes, int replay) {
  K *k = &p->k;
  Cursor c = {s->recipe.data,s->recipe.n,0};
  uint32_t count;
  if (!take(&c,&count) || !count || count > MAX_NODES) return 0;
  for (uint32_t i=1;i<=count;i++) {
    if (canon) canon->wire[i].offset = c.at;
    uint32_t op;
    if (!take(&c,&op) || op > SLH_RECOVER || arity((int)op)<0) return 0;
    V v = NULL;
    if (op == GLOBAL) {
      uint32_t ref;
      if (!root(&c,&ref,(unsigned)p->count) || ref == (unsigned)s->slot) return 0;
      Item *target = p->items+ref;
      const char *hash = canon && canon->old ? target->old : target->hash;
      if (!*hash) return 0;
      if (t && !(v = target->ref)) {
        if (replay && ref <= (unsigned)p->original) {
          s->recheck = 1;
          return 1;
        }
        return 0;
      }
    } else if (op == NUM) {
      Wide x;
      for (int j=0;j<LIMBS;j++) if (!take(&c,&x.w[j])) return 0;
      if (t) v = numeral(k,x);
    } else if (op == VAR) {
      if (t) v = fresh(k,NULL);
    } else if (op < ATOMS) {
      if (t) v = A(op);
    } else {
      int n = arity((int)op);
      V children[6] = {0};
      for (int j=0;j<n;j++) {
        uint32_t x;
        if (!root(&c,&x,i-1)) return 0;
        if (j == 0 && binder_op(op)) {
          if (t && nodes[x]->op != VAR) return 0;
          if (canon) {
            Cursor var = {c.data,c.n,canon->wire[x].offset};
            uint32_t tag;
            if (!take(&var,&tag) || tag != VAR) return 0;
          }
        }
        if (t) children[j] = nodes[x];
      }
      if (t) {
        if (op == FOLD_APP) v = stored_fold(k,children[0],children[1],children[2],children[3]);
        else v = make(k,(int)op,n,children[0],children[1],children[2],children[3],
                      children[4],children[5]);
        if (binder(v) && X(v,0)->op != VAR) return 0;
      }
    }
    if (k->diag.set) return diagnostic(p,s);
    if (t) nodes[i] = v;
  }
  Cursor roots = c;
  uint32_t ty, val;
  if (!root(&c,&ty,count) || !root(&c,&val,count)) return 0;
  if (t) {
    t->ty = nodes[ty];
    t->val = nodes[val];
  }
  s->inferred = s->obligations = 0;
  while (c.at < c.n) {
    uint32_t kind, face, a, b;
    if (!take(&c,&kind) || kind < INFERRED || kind > GUARD ||
        !take(&c,&face) || face > count || (kind == EXPOSED && face != 0) ||
        !root(&c,&a,count) || !take(&c,&b) || b > count ||
        (kind == INFERRED) != (b == 0)) return 0;
    if (kind == INFERRED) s->inferred++;
    else {
      s->obligations++;
      if (replay && !s->recheck && !replay_one(p,s,kind,nodes[face],nodes[a],nodes[b]))
        return 0;
    }
  }
  if (!s->inferred || !s->obligations) return 0;
  return !canon || freeze(canon,roots,count);
}

int restore_terms(Plan *p, Item *s, Typed *t, int replay) {
  Cursor c = {s->recipe.data,s->recipe.n,0};
  uint32_t n;
  if (!take(&c,&n) || n > MAX_NODES || !n)
    return problem(p,s,"STORE_FORMAT","invalid term count");
  V *nodes = calloc((size_t)n+1,sizeof *nodes);
  if (!nodes) return problem(p,s,"CHECK_MEMORY","cannot reload derivation");
  int ok = unpack(p,s,NULL,t,nodes,replay);
  free(nodes);
  return ok || problem(p,s,"STORE_FORMAT","invalid checked graph");
}

/* The independent audit also compares the actual reference routes
   with fresh elaboration. A matching hash alone cannot distinguish
   aliases that refer to equal content. */
static int image(Plan *p, Item *s, int old, int slots) {
  Cursor input = {s->recipe.data,s->recipe.n,0};
  uint32_t count;
  if (!take(&input,&count) || !count || count > MAX_NODES)
    return problem(p,s,"STORE_FORMAT","invalid recipe size");
  Canon c = {0};
  c.p = p;
  c.s = s;
  c.old = old;
  c.slots = slots;
  unsigned capacity = 64;
  while (capacity < count) capacity *= 2;
  c.mask = capacity-1;
  c.wire = calloc((size_t)count+1,sizeof *c.wire);
  c.capacity = count;
  c.table = malloc((count+1)*sizeof *c.table);
  c.heads = calloc(capacity,sizeof *c.heads);
  int ok = c.wire && c.table && c.heads;
  if (!ok) problem(p,s,"CHECK_MEMORY","cannot index identity graph");
  if (ok) ok = unpack(p,s,&c,NULL,NULL,0);
  free(c.wire);
  free(c.table);
  free(c.heads);
  return ok || problem(p,s,"STORE_FORMAT","invalid recipe");
}

static void object_key(const char *type, const char *body, const void *data, size_t n,
                       unsigned inferred, unsigned obligations, char out[KEY_SIZE]) {
  Digest d;
  unsigned char counts[8];
  put32(counts,inferred);
  put32(counts+4,obligations);
  digest_init(&d,"vigil.s3.definition");
  digest_text(&d,type);
  digest_text(&d,body);
  digest_field(&d,data,n);
  digest_field(&d,counts,sizeof counts);
  digest_finish(&d,out);
}

int identify(Plan *p, Item *s, int old) {
  if (p->verify) {
    if (!image(p,s,old,1)) return 0;
    Digest d;
    char key[KEY_SIZE];
    digest_init(&d,"vigil.s3.binding");
    digest_field(&d,s->image.data,s->image.n);
    digest_finish(&d,key);
    if (old) strcpy(s->binding,key);
    else if (strcmp(s->binding,key))
      return problem(p,s,"STORE_CONTENT","fresh elaboration chose different bindings");
  }
  if (!image(p,s,old,0)) return 0;
  object_key(s->signature,s->syntax,s->image.data,s->image.n,s->inferred,s->obligations,s->hash);
  if (old && strcmp(s->hash,s->old))
    return problem(p,s,"STORE_CONTENT","stored identity differs from the checked input");
  return 1;
}

#ifndef VIGIL_SOURCE_ONLY
static int validate_image(sqlite3 *db, sqlite3_stmt *obj, const char *owner,
                          const unsigned char *data, unsigned n,
                          unsigned inferred_want, unsigned obligations_want,
                          Report *r) {
  Cursor cur = {data,n,0};
  uint32_t count;
  if (n < 48u || !take(&cur,&count) || !count || count > MAX_NODES ||
      count > (n-44u)/4u) return 0;
  size_t cap = (size_t)count+1;
  unsigned *off = malloc(cap*sizeof *off);
  unsigned char *seen = calloc(cap,sizeof *seen);
  unsigned short *ht = calloc(cap,sizeof *ht);
  if (!off || !seen || !ht) {
    free(off);
    free(seen);
    free(ht);
    return fault(r,"CHECK_MEMORY",owner,"cannot validate historical object");
  }
  int ok = 0;
  uint32_t ty = 0, val = 0;
  unsigned inferred_got = 0, obligations_got = 0;
  for (uint32_t i=1;i<=count;i++) {
    off[i] = cur.at;
    uint32_t op;
    if (!take(&cur,&op) || op > SLH_RECOVER || arity((int)op) < 0) goto cleanup;
    if (op == GLOBAL) {
      if (cur.n-cur.at < (unsigned)(KEY_SIZE-1)) goto cleanup;
      const char *target = (const char *)(cur.data+cur.at);
      cur.at += (unsigned)(KEY_SIZE-1);
      if (memchr(target,0,KEY_SIZE-1) || !memcmp(target,owner,KEY_SIZE-1))
        goto cleanup;
      int rc = sqlite3_reset(obj);
      if (rc == SQLITE_OK)
        rc = sqlite3_bind_text(obj,1,target,KEY_SIZE-1,SQLITE_TRANSIENT);
      if (rc == SQLITE_OK) rc = sqlite3_step(obj);
      if (rc != SQLITE_ROW) {
        if (rc != SQLITE_DONE) db_fault(db,r);
        goto cleanup;
      }
    } else if (op == NUM) {
      if (cur.n-cur.at < (unsigned)(4*LIMBS)) goto cleanup;
      cur.at += (unsigned)(4*LIMBS);
    } else if (op == VAR) {
      uint32_t v;
      if (!take(&cur,&v) || !v || v == 0x80000000u) goto cleanup;
    } else if (op >= ATOMS) {
      int nchildren = arity((int)op)-binder_op(op);
      unsigned short h = 0;
      for (int j=0;j<nchildren;j++) {
        uint32_t child;
        if (!root(&cur,&child,i-1)) goto cleanup;
        if (ht[child] >= MAX_HEIGHT) goto cleanup;
        unsigned short ch = (unsigned short)(ht[child]+1u);
        if (ch > h) h = ch;
      }
      ht[i] = h;
    }
  }
  if (!root(&cur,&ty,count) || !root(&cur,&val,count)) goto cleanup;
  seen[ty] = 1;
  seen[val] = 1;
  while (cur.at < cur.n) {
    uint32_t kind, phi, a, b;
    if (!take(&cur,&kind) || kind < INFERRED || kind > GUARD ||
        !take(&cur,&phi) || phi > count || (kind == EXPOSED && phi != 0) ||
        !root(&cur,&a,count) || !take(&cur,&b) || b > count ||
        (kind == INFERRED) != (b == 0)) goto cleanup;
    if (phi) seen[phi] = 1;
    seen[a] = 1;
    if (b) seen[b] = 1;
    if (kind == INFERRED) inferred_got++;
    else obligations_got++;
  }
  if (inferred_got != inferred_want || obligations_got != obligations_want)
    goto cleanup;
  for (uint32_t i=count;i>=1;i--) {
    if (!seen[i]) goto cleanup;
    Cursor node = {data,n,off[i]};
    uint32_t op;
    if (!take(&node,&op)) goto cleanup;
    if (op == GLOBAL || op == NUM || op == VAR || op < ATOMS) continue;
    int nchildren = arity((int)op)-binder_op(op);
    for (int j=0;j<nchildren;j++) {
      uint32_t child;
      if (!take(&node,&child)) goto cleanup;
      seen[child] = 1;
    }
  }
  ok = 1;
cleanup:
  free(off);
  free(seen);
  free(ht);
  return ok;
}

/* All references in resolved surface syntax are # followed by a test
   identity. Check the corresponding edge even for a retired definition. */
static int saved_edges(sqlite3 *db, sqlite3_stmt *edge, const char *owner,
                       const char *text, Report *r) {
  for (const char *s=text;*s;s++) {
    if (*s != '#') continue;
    for (int j=1;j<KEY_SIZE;j++) if (!s[j]) return 0;
    int rc = sqlite3_reset(edge);
    if (rc == SQLITE_OK) rc = sqlite3_bind_text(edge,1,owner,-1,SQLITE_TRANSIENT);
    if (rc == SQLITE_OK) rc = sqlite3_bind_text(edge,2,s+1,KEY_SIZE-1,SQLITE_TRANSIENT);
    if (rc == SQLITE_OK) rc = sqlite3_step(edge);
    if (rc != SQLITE_ROW) {
      if (rc != SQLITE_DONE) db_fault(db,r);
      return 0;
    }
    s += KEY_SIZE-1;
  }
  return 1;
}

int check_history(sqlite3 *db, Report *r) {
  sqlite3_stmt *edge = NULL, *obj = NULL, *q = NULL;
  if (!prepare(db,&edge,"SELECT 1 FROM edges WHERE owner=?1 AND target=?2",r)) return 0;
  if (!prepare(db,&obj,"SELECT 1 FROM objects WHERE hash=?1",r))
    return finish(db,edge,0,r);
  if (!prepare(db,&q,"SELECT hash,signature,syntax,image,inferred,obligations FROM objects",r)) {
    int ok = finish(db,obj,0,r);
    return finish(db,edge,ok,r);
  }
  int rc;
  while ((rc=sqlite3_step(q)) == SQLITE_ROW) {
    if (sqlite3_column_type(q,0) != SQLITE_TEXT ||
        sqlite3_column_type(q,1) != SQLITE_TEXT ||
        sqlite3_column_type(q,2) != SQLITE_TEXT ||
        sqlite3_column_type(q,3) != SQLITE_BLOB ||
        sqlite3_column_type(q,4) != SQLITE_INTEGER ||
        sqlite3_column_type(q,5) != SQLITE_INTEGER) {
      fault(r,"STORE_CONTENT",NULL,"malformed historical object");
      break;
    }
    const char *hash = (const char *)sqlite3_column_text(q,0);
    int hash_len = sqlite3_column_bytes(q,0);
    const char *ty = (const char *)sqlite3_column_text(q,1);
    int ty_len = sqlite3_column_bytes(q,1);
    const char *body = (const char *)sqlite3_column_text(q,2);
    int body_len = sqlite3_column_bytes(q,2);
    const unsigned char *data = sqlite3_column_blob(q,3);
    int bytes = sqlite3_column_bytes(q,3);
    sqlite3_int64 types = sqlite3_column_int64(q,4), checks = sqlite3_column_int64(q,5);
    if (!hash || !ty || !body || !data ||
        hash_len != KEY_SIZE-1 || ty_len < 1 || ty_len > MAX_IMAGE ||
        body_len < 1 || body_len > MAX_IMAGE || bytes < 1 || bytes > MAX_IMAGE ||
        types < 1 || types > MAX_IMAGE || checks < 1 || checks > MAX_IMAGE ||
        (size_t)hash_len != strlen(hash) ||
        (size_t)ty_len != strlen(ty) ||
        (size_t)body_len != strlen(body)) {
      fault(r,"STORE_CONTENT",NULL,"malformed historical object");
      break;
    }
    char key[KEY_SIZE];
    object_key(ty,body,data,(size_t)bytes,(unsigned)types,(unsigned)checks,key);
    if (strcmp(key,hash) ||
        !validate_image(db,obj,hash,data,(unsigned)bytes,(unsigned)types,(unsigned)checks,r) ||
        !saved_edges(db,edge,hash,ty,r) || !saved_edges(db,edge,hash,body,r)) {
      fault(r,"STORE_CONTENT",hash,"historical object or dependency mismatch");
      break;
    }
  }
  int ok = finish(db,q,rc == SQLITE_DONE,r);
  ok = finish(db,obj,ok,r);
  if (!finish(db,edge,ok,r)) return 0;
  if (!prepare(db,&q,"SELECT 1 FROM edges e JOIN objects o ON e.owner=o.hash "
             "WHERE instr(o.syntax,'#'||e.target)=0 AND instr(o.signature,'#'||e.target)=0 LIMIT 1",r))
    return 0;
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) fault(r,"STORE_CONTENT",NULL,"extraneous historical edge");
  return finish(db,q,rc == SQLITE_DONE,r);
}
#endif
