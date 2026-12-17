/* Source and database commands build the same checked namespace.
   Hashes are computed only after fresh admission. */
#include "store/execution.h"

int source_machine(Plan *p, Machine *m, const char *path) {
  p->items = space(p,(MAX_DEFS+1)*sizeof *p->items);
  char *source = space(p,STORE_SOURCE+1);
  if (!p->items || !source) return fault(p->r,"CHECK_MEMORY",NULL,"no room for source");
  FILE *f = fopen(path,"rb");
  if (!f) return fault(p->r,"IO",NULL,"cannot open source");
  size_t n = fread(source,1,STORE_SOURCE+1,f);
  int bad = ferror(f);
  if (fclose(f) || bad) return fault(p->r,"IO",NULL,"cannot read source");
  if (n > STORE_SOURCE || memchr(source,0,n))
    return fault(p->r,"PROOF_INPUT",NULL,"expected at most 1 MiB of source text");
  return parse_changes(p,source,n) && checked_program(p,&m->roles,1,&m->step);
}

static void text_field(Hasher *h, const char *s) {
  hash_field(h,s,strlen(s));
}

static void program_entry(Hasher *h, const Entry *e) {
  text_field(h,e->name);
  hash_word(h,e->arity);
  hash_word(h,e->count);
  hash_word(h,(uint32_t)e->result);
  hash_word(h,e->host_steps);
  hash_word(h,e->words);
  hash_word(h,e->locals);
  hash_word(h,e->stack);
  hash_word(h,e->ops);
  hash_word(h,e->bytes);
  for (unsigned i = 0; i < e->count; ++i) {
    const Instruction *v = &e->code[i];
    hash_word(h,(uint32_t)v->op);
    hash_word(h,(uint32_t)v->kind);
    hash_word(h,(uint32_t)v->a);
    hash_word(h,(uint32_t)v->b);
    hash_word(h,(uint32_t)v->c);
    for (unsigned j = 0; j < LIMBS; ++j) hash_word(h,v->high.w[j]);
  }
}

int execution_binding(const char *name) {
  return role_binding(name) || !strcmp(name,"replayStep10") ||
         !strcmp(name,"contract_replayStep10");
}

Hash definitions(const Plan *p, const Machine *m, unsigned alg) {
  Hasher h;
  hash_start(&h,alg);
  hash_bytes(&h,"V10D",4);
  hash_word(&h,(uint32_t)p->count);
  for (int i = 1; i <= p->count; ++i) {
    const Item *s = p->items+i;
    hash_word(&h,(uint32_t)s->slot);
    /* Other display names are metadata. The resolved source keeps
       the complete reference route by stable slot. */
    text_field(&h,execution_binding(s->name) ? s->name : "");
    text_field(&h,s->role);
    text_field(&h,s->source);
    text_field(&h,s->signature);
    text_field(&h,s->syntax);
    hash_word(&h,s->inferred);
    hash_word(&h,s->obligations);
    hash_field(&h,s->image.data,s->image.n);
  }
  hash_field(&h,m->roles.module,m->roles.size);
  hash_word(&h,m->roles.count);
  for (unsigned i = 0; i < m->roles.count; ++i) program_entry(&h,m->roles.entry[i]);
  hash_word(&h,m->step != NULL);
  if (m->step) program_entry(&h,m->step);
  return hash_end(&h);
}

Hash statement(const Suite *s, Hash program, const Execution *x) {
  Hasher h;
  hash_start(&h,s->verifier);
  hash_bytes(&h,"V10S",4);
  hash_word(&h,s->definition);
  hash_word(&h,s->trace);
  hash_word(&h,s->verifier);
  hash_bytes(&h,program.b,32);
  hash_bytes(&h,x->public_data,CLAIM_BYTES);
  hash_field(&h,x->records,x->decisions);
  return hash_end(&h);
}
