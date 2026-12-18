/* Walk the proposed graph in dependency order under one writer lock.
   The kernel sees only earlier checked definitions. Nothing is installed
   until the entire graph has also passed scalar admission. */
#include "store/execution.h"

static int witness(Plan *p, Item *s, Typed t) {
  K *k = &p->k;
  V result = wh(k,t.ty);
  while (result->op == PI && spend(k)) result = wh(k,X(result,2));
  if (k->diag.set) return diagnostic(p,s);
  if (!strcmp(s->role,"test")) {
    if (wh(k,t.ty) != A(BOOL))
      return problem(p,s,"TEST_TYPE","a test must have type Bool");
    V answer = wh(k,t.val);
    if (k->diag.set) return diagnostic(p,s);
    if (answer != A(YES)) return problem(p,s,"TEST_FALSE","test did not compute to true");
    p->r->tests++;
  } else if (result->op == PATH) {
    if (!strcmp(s->role,"contract")) p->r->contracts++;
    else {
      if (p->verify && strcmp(s->role,"proof"))
        return problem(p,s,"STORE_CONTENT","unregistered path proof");
      strcpy(s->role,"proof");
      p->r->proofs++;
    }
  } else if (strcmp(s->role,"value"))
    return problem(p,s,"PROOF_TYPE","a proof or contract must conclude in a Path");
  return 1;
}

static Binding *cached(Plan *p, Item *s, Typed t) {
  K *k = &p->k;
  if (k->count >= MAX_DEFS) return NULL;
  Binding *b = space(p,sizeof *b);
  if (!b) return NULL;
  b->outer = k->env;
  b->name = s->symbol;
  b->line = s->decl.line;
  b->col = s->decl.col;
  b->item = t;
  k->env = b;
  k->defs[k->count++] = b;
  return b;
}

static int derive(Plan *p, Item *s, int affected) {
  K *k = &p->k;
  k->name = s->symbol;
  if (!render_item(p,s,0)) return 0;
  if (s->was && strcmp(s->old_signature,s->signature)) s->recheck = 1;
  int fresh = p->verify || s->edited || s->recheck ||
              (affected && strcmp(s->role,"value"));
  Typed t = {0};
  if (!fresh) {
    if (!restore_terms(p,s,&t,affected)) return 0;
    /* A changed inferred head invalidates this entire derivation and
       propagates through callers, even past an unchanged result type. */
    if (s->recheck) fresh = 1;
  }
  Binding *binding;
  if (fresh) {
    p->r->checked++;
    size_t saved_count = k->count;
    Binding *saved_env = k->env;
    Report saved_r = *p->r;
    char saved_role[sizeof s->role];
    strcpy(saved_role,s->role);
    if (p->verify) kernel_begin_unit(k);
    for (int pass = 0; ; pass++) {
      k->journal = &s->journal;
      int ok = check_definition(k,&s->decl);
      k->journal = NULL;
      if (!ok || k->diag.set) return diagnostic(p,s);
      binding = k->defs[k->count-1];
      if (!witness(p,s,binding->item)) return 0;
      if (!p->verify || pass || !kernel_verifications_ambiguous(k)) break;
      k->count = saved_count;
      k->env = saved_env;
      s->journal = NULL;
      *p->r = saved_r;
      strcpy(s->role,saved_role);
      kernel_flush_verifications(k);
    }
    if (!encode_terms(p,s,binding->item)) return 0;
  } else {
    if (affected) p->r->reused++;
    binding = cached(p,s,t);
    if (!binding) return problem(p,s,"CHECK_LIMIT","no room for cached binding");
  }
  if ((fresh || affected) && !identify(p,s,0)) return 0;
  s->changed = strcmp(s->hash,s->old) != 0;
  /* A change of slot in the body can also leave the identity unchanged.
     Refresh any inferred references copied into callers in that case. */
  if (s->source_changed && !s->changed) s->recheck = 1;
  if (p->verify && s->changed)
    return problem(p,s,"STORE_CONTENT","fresh elaboration disagrees with stored derivation");
  /* Only a closed, checked definition can be a link. Clear both root
     variable masks to match check_source on fresh and restored terms.
     The reducer sees its body; substitution never descends into a closed
     global or closed root. */
  binding->item.ty->vars = 0;
  binding->item.val->vars = 0;
  s->type = binding->item.ty;
  s->ref = N1(GLOBAL,binding->item.val);
  if (k->diag.set) return diagnostic(p,s);
  s->ref->num.w[0] = (uint32_t)s->slot;
  s->ref->vars = 0;
  binding->item.val = s->ref;
  return 1;
}

static int visit(Plan *p, Item *s, int depth) {
  if (s->state == 2) return 1;
  if (s->state) return problem(p,s,"REFUSE_REC","cycle in proposed definitions");
  if (depth >= MAX_DEPTH)
    return problem(p,s,"CHECK_DEPTH","dependency path exceeds checker depth");
  s->state = 1;
  int affected = 0;
  for (int j=1;j<=p->count;j++) {
    if (!s->deps[j]) continue;
    Item *d = p->items+j;
    if (!visit(p,d,depth+1)) return 0;
    if (d->height+1 > s->height) s->height = d->height+1;
    if (s->height >= MAX_DEPTH)
      return problem(p,s,"CHECK_DEPTH","dependency path exceeds checker depth");
    if (d->changed) affected = 1;
    if (d->recheck) s->recheck = 1;
  }
  if (!derive(p,s,affected)) return 0;
  s->state = 2;
  return 1;
}

static int compile_plan(Plan *p, Program *program, int roles, Entry **step) {
  if (admit(&p->k,program)) {
    if (step) {
      *step = NULL;
      for (unsigned i=0;i<program->count;i++)
        if (!strcmp(program->entry[i]->name,"replayStep10")) *step = program->entry[i];
    }
    if (!roles || select_roles(&p->k,program)) return 1;
  }
  return diagnostic(p,roles ? by_name(p,p->k.diag.def) : NULL);
}

#ifndef VIGIL_SOURCE_ONLY
/* Compare at most the admitted size plus one byte. A digest, a
   matching prefix and a module with a trailer all fail this check. */
static int same_module(Program *p, const char *file, Report *r) {
  FILE *input = fopen(file,"rb");
  if (!input) return fault(r,"IO",NULL,"cannot open role module");
  unsigned char buf[4096];
  unsigned offset = 0;
  while (offset < p->size) {
    unsigned n = p->size-offset;
    if (n > sizeof buf) n = sizeof buf;
    if (fread(buf,1,n,input) != n || memcmp(buf,p->module+offset,n)) break;
    offset += n;
  }
  int same = offset == p->size && fgetc(input) == EOF;
  int err = ferror(input);
  if (fclose(input) || err) return fault(r,"IO",NULL,"cannot read role module");
  return same || fault(r,"ROLE_MISMATCH",NULL,"role module differs from audited definitions");
}
#endif

int checked_program(Plan *p, Program *out, int roles, Entry **step) {
  for (int i=1;i<=p->count;i++) if (!visit(p,p->items+i,0)) return 0;
  /* A role audit ends here. Resolve export names only after every
     reference and proof has been checked under its slot symbol. */
  if (roles) {
    for (size_t i=0;i<p->k.count;++i) {
      Binding *b = p->k.defs[i];
      Item *s = by_symbol(p,b->name);
      if (!s || b->item.val != s->ref)
        return problem(p,s,"STORE_CONTENT","missing checked role binding");
      b->name = s->name;
    }
  }
  if (p->verify) kernel_begin_unit(&p->k);
  if (!compile_plan(p,out,roles,step)) return 0;
  if (p->verify && kernel_verifications_ambiguous(&p->k)) {
    kernel_flush_verifications(&p->k);
    if (!compile_plan(p,out,roles,step)) return 0;
  }
  p->r->entries = out->count;
  return 1;
}

#ifndef VIGIL_SOURCE_ONLY
static int check_output(Plan *p, const char *file) {
  Program program;
  return checked_program(p,&program,file!=NULL,NULL) &&
         (!file || same_module(&program,file,p->r));
}

int check_plan(Plan *p) {
  return check_output(p,NULL);
}

/* Reopen the pending rows through the normal loader before commit. This
   also checks that reparsing the stored form recovers the same bindings.
   No kernel derivations are repeated here. */
static int read_back(Plan *p) {
  Plan copy = {0};
  kernel_init(&copy.k);
  copy.db = p->db;
  copy.r = p->r;
  int ok = load_plan(&copy);
  if (ok && p->count != copy.count)
    ok = problem(p,NULL,"STORE_CONTENT","wrong number of stored definitions");
  for (int i=1;ok && i<=p->count;i++) {
    Item *a = p->items+i, *b = copy.items+i;
    if (strcmp(a->name,b->name) || strcmp(a->hash,b->old) || strcmp(a->role,b->role) ||
        strcmp(a->source,b->source) || a->recipe.n != b->recipe.n ||
        memcmp(a->recipe.data,b->recipe.data,a->recipe.n))
      ok = problem(p,a,"STORE_CONTENT","saved definition differs from checked input");
  }
  arena_release(&copy.k.arena);
  return ok;
}

static int install(Plan *p) {
  for (int i=1;i<=p->count;i++) {
    Item *s = p->items+i;
    if ((s->edited || s->changed || s->recheck) && !save_item(p,s)) return 0;
  }
  return save_edges(p) && advance(p->db,p->r) && read_back(p);
}

static int change(sqlite3 *db, const char *src, size_t size, int publish, Report *r) {
  memset(r,0,sizeof *r);
  if (!src || size > STORE_SOURCE) return fault(r,"IO_SIZE",NULL,"source limit is 1 MiB");
  if (!execute(db,"BEGIN IMMEDIATE",r)) return 0;
  Plan p = {0};
  kernel_init(&p.k);
  p.db = db;
  p.r = r;
  int ok = load_plan(&p) && parse_changes(&p,src,size) && check_plan(&p) && install(&p);
  arena_release(&p.k.arena);
  if (ok) ok = proof_audit(db,r);
  return end_tx(db,ok,publish,r);
}

int store_put(sqlite3 *db, const char *src, size_t size, Report *r) {
  return change(db,src,size,1,r);
}

static int from_file(sqlite3 *db, const char *path, int publish, Report *r) {
  memset(r,0,sizeof *r);
  if (!path || !*path) return fault(r,"IO",NULL,"cannot open source file");
  char *source = malloc(STORE_SOURCE+1);
  if (!source) return fault(r,"CHECK_MEMORY",NULL,"no room for source file");
  FILE *f = fopen(path,"rb");
  if (!f) {
    free(source);
    return fault(r,"IO",NULL,"cannot open source file");
  }
  size_t n = fread(source,1,STORE_SOURCE+1,f);
  int error = ferror(f);
  if (fclose(f)) error = 1;
  int ok = error ? fault(r,"IO",NULL,"cannot read source file") :
                   change(db,source,n,publish,r);
  free(source);
  return ok;
}

int store_file(sqlite3 *db, const char *path, Report *r) {
  return from_file(db,path,1,r);
}

int store_preview(sqlite3 *db, const char *path, Report *r) {
  return from_file(db,path,0,r);
}

static int audit_output(sqlite3 *db, const char *file, Report *r) {
  Plan p = {0};
  kernel_init(&p.k);
  p.db = db;
  p.r = r;
  p.verify = 1;
  int pinned = 0;
  int ok = integrity(db,r) && check_history(db,r) && load_plan(&p) &&
           has_proofs(db,&pinned,r);
  if (ok && pinned) {
    Machine m = {0};
    ok = checked_program(&p,&m.roles,1,&m.step) &&
         (!file || same_module(&m.roles,file,r)) && check_proofs(&p,&m);
  } else if (ok) ok = check_output(&p,file);
  arena_release(&p.k.arena);
  return ok;
}

int audit(sqlite3 *db, Report *r) {
  return audit_output(db,NULL,r);
}

int store_match_roles(sqlite3 *db, const char *file, Report *r) {
  memset(r,0,sizeof *r);
  if (!file) return fault(r,"USAGE",NULL,"missing role module");
  if (!execute(db,"BEGIN",r)) return 0;
  return end_tx(db,audit_output(db,file,r),0,r);
}

int store_audit(sqlite3 *db, Report *r) {
  memset(r,0,sizeof *r);
  if (!execute(db,"BEGIN",r)) return 0;
  return end_tx(db,audit(db,r),0,r);
}

static int matching(Plan *p, const char *arg, FILE *out) {
  if (!check_plan(p)) return 0;
  kernel_begin_unit(&p->k);
  V requested = signature(p,arg);
  if (!requested) return 0;
  int *hits = p->count ? space(p,(size_t)p->count * sizeof *hits) : NULL;
  if (p->count && !hits)
    return problem(p,NULL,"CHECK_MEMORY","no room for query matches");
  sqlite3_stmt *q = NULL;
  if (!prepare(p->db,&q,"SELECT slot FROM names ORDER BY name",p->r)) return 0;
  int found = 0, rc;
  while ((rc=sqlite3_step(q)) == SQLITE_ROW) {
    if (sqlite3_column_type(q,0) != SQLITE_INTEGER) {
      problem(p,NULL,"STORE_FORMAT","bad query slot");
      break;
    }
    sqlite3_int64 raw = sqlite3_column_int64(q,0);
    if (raw < 1 || raw > p->count) {
      problem(p,NULL,"STORE_FORMAT","bad query slot");
      break;
    }
    int i = (int)raw;
    Item *s = p->items+i;
    kernel_begin_unit(&p->k);
    int yes = equal(&p->k,s->type,requested);
    if (!p->k.diag.set && kernel_verifications_ambiguous(&p->k)) {
      kernel_flush_verifications(&p->k);
      yes = equal(&p->k,s->type,requested);
    }
    if (p->k.diag.set) {
      diagnostic(p,s);
      break;
    }
    if (yes) {
      if (found >= p->count) {
        problem(p,s,"STORE_FORMAT","too many query matches");
        break;
      }
      hits[found++] = i;
    }
  }
  int ok = finish(p->db,q,rc == SQLITE_DONE,p->r);
  for (int j=0;ok && j<found;j++) {
    Item *s = p->items+hits[j];
    if (fprintf(out,"%s\n",s->name)<0)
      ok = problem(p,s,"IO","cannot print match");
  }
  return ok;
}

int query_terms(sqlite3 *db, const char *form, const char *arg, FILE *out, Report *r) {
  Plan p = {0};
  kernel_init(&p.k);
  p.db = db;
  p.r = r;
  int ok = load_plan(&p);
  if (ok && !strcmp(form,"type")) {
    Item *s = arg ? by_name(&p,arg) : NULL;
    if (!s) ok = fault(r,"NAME_UNKNOWN",arg,"no such definition");
    else {
      const char *ty = display_type(&p,s);
      if (!ty || fprintf(out,"%s\n",ty)<0) ok = problem(&p,s,"IO","cannot print type");
    }
  } else if (ok) ok = matching(&p,arg,out);
  arena_release(&p.k.arena);
  return ok;
}
#endif
