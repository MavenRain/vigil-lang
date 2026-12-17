/* Only the prover reads the four hidden delivery words. Every other
   input, including the host veto, is part of the public claim. */
#include "store/execution.h"

static const char *const requests[] = {
  "", "node", "validator", "light", "forecast", "audit",
  "node-private", "light-private", "sync-private", "replay"
};

unsigned hidden_arguments(unsigned kind) {
  return kind >= CLAIM_HIDDEN_NODE && kind <= CLAIM_SYNC ? DELIVERY_MASK : 0;
}

static unsigned arity_of(unsigned kind) {
  if (kind == CLAIM_FORECAST) return 10;
  if (kind == CLAIM_AUDIT) return 15;
  if (kind == CLAIM_REPLAY) return 0;
  return 16;
}

static void encode_word(unsigned char *dst, uint64_t x) {
  for (unsigned j = 0; j < 8; ++j) dst[j] = (unsigned char)(x >> (8*j));
}

static uint64_t decode_word(const unsigned char *src) {
  uint64_t x = 0;
  for (unsigned j = 0; j < 8; ++j) x |= (uint64_t)src[j] << (8*j);
  return x;
}

static void encode_claim(const Claim *c, unsigned char *bytes) {
  memset(bytes,0,CLAIM_BYTES);
  memcpy(bytes,"VCL1",4);
  bytes[4] = (unsigned char)c->kind;
  bytes[5] = (unsigned char)c->arity;
  if (c->kind == CLAIM_REPLAY) memcpy(bytes+8,c->subject,strlen(c->subject));
  encode_word(bytes+72,c->result);
  if (c->kind == CLAIM_SYNC) encode_word(bytes+80,c->second);
  unsigned hidden = hidden_arguments(c->kind);
  for (unsigned i = 0; i < c->arity; ++i)
    if (!(hidden & (1u<<i))) encode_word(bytes+88+8*i,c->args[i]);
}

int public_claim(Claim *out, const unsigned char *bytes) {
  memset(out,0,sizeof *out);
  out->kind = bytes[4];
  out->arity = bytes[5];
  if (!out->kind || out->kind > CLAIM_REPLAY || out->arity != arity_of(out->kind))
    return 0;
  memcpy(out->subject,bytes+8,sizeof out->subject);
  if (out->subject[63]) return 0;
  out->result = decode_word(bytes+72);
  out->second = decode_word(bytes+80);
  if (out->kind == CLAIM_REPLAY && (!valid_name(out->subject) || out->result != 1))
    return 0;
  for (unsigned j = 0; j < out->arity; ++j)
    out->args[j] = decode_word(bytes+88+8*j);
  unsigned char check[CLAIM_BYTES];
  encode_claim(out,check);
  return !memcmp(bytes,check,CLAIM_BYTES);
}

static int parse_word(const char *s, uint64_t *x) {
  if (!s[0] || (s[0] == '0' && s[1])) return 0;
  for (unsigned i = 0; s[i]; ++i)
    if (i >= 20 || s[i] < '0' || s[i] > '9') return 0;
  return word_arg(s,x);
}

/* A single line of four canonical decimal words with a final LF. */
static int private_file(Claim *c, const char *path, Report *r) {
  FILE *f = fopen(path,"rb");
  if (!f) return fault(r,"IO",NULL,"cannot open private input");
  char line[85];
  size_t n = fread(line,1,sizeof line,f);
  int bad = ferror(f);
  if (fclose(f) || bad) return fault(r,"IO",NULL,"cannot read private input");
  if (n < 8 || n >= sizeof line || memchr(line,0,n)) return 0;
  size_t at = 0;
  for (unsigned i = 10; i < 14; ++i) {
    size_t start = at;
    while (at < n && line[at] >= '0' && line[at] <= '9') ++at;
    if (at == n || line[at] != (i == 13 ? '\n' : ' ')) return 0;
    line[at++] = 0;
    if (!parse_word(line+start,&c->args[i])) return 0;
  }
  return at == n;
}

static int arguments(Claim *c, int prove, int argc, char **args, Report *r) {
  if (argc < 2) return 0;
  memset(c,0,sizeof *c);
  for (unsigned i = 1; i <= CLAIM_REPLAY; ++i)
    if (!strcmp(args[0],requests[i])) c->kind = i;
  if (!c->kind || !parse_word(args[1],&c->result)) return 0;
  c->arity = arity_of(c->kind);
  if (c->kind == CLAIM_REPLAY) {
    if (argc != 3 || c->result != 1 || strlen(args[2]) >= sizeof c->subject || !valid_name(args[2])) return 0;
    strcpy(c->subject,args[2]);
    return 1;
  }
  int at = 2;
  if (c->kind == CLAIM_SYNC && (at >= argc || !parse_word(args[at++],&c->second)))
    return 0;
  unsigned hidden = hidden_arguments(c->kind);
  for (unsigned i = 0; i < c->arity; ++i) {
    if (hidden & (1u<<i)) continue;
    if (at >= argc || !parse_word(args[at++],&c->args[i])) return 0;
  }
  if (hidden && prove) return at+1 == argc && private_file(c,args[at],r);
  return at == argc;
}

int parse_claim(Claim *out, int prove, int argc, char **args, Report *r) {
  return arguments(out,prove,argc,args,r) ||
         fault(r,"PROOF_INPUT",NULL,"expected a complete canonical execution claim");
}

/* Repeat the same primitive tests as the store. Never import a file
   of caller-supplied verdicts. Keep the order from the checked journal. */
static int observations(Plan *p, Item *s, Execution *x) {
  kernel_begin_unit(&p->k);
  x->decisions = 0;
  for (Note *n = s->journal; n; n = n->next) {
    if (n->kind == INFERRED) continue;
    if (n->kind < CONVERTS || n->kind > GUARD || !n->left || !n->right ||
        (n->kind == EXPOSED && n->face) || x->decisions >= MAX_DECISIONS)
      return problem(p,s,"PROOF_REPLAY","invalid or oversized replay journal");
    int result;
    if (!replay_observation(p,s,(uint32_t)n->kind,n->face,n->left,n->right,&result))
      return 0;
    unsigned tag = (unsigned)(n->kind-CONVERTS);
    if (!!result == (n->kind == DISTINCT))
      return problem(p,s,"PROOF_REPLAY","checked observation no longer agrees");
    x->records[x->decisions++] =
      (unsigned char)(4u*tag+(n->face ? 2u : 0u)+(result ? 1u : 0u));
  }
  if (!x->decisions || x->decisions != s->obligations)
    return problem(p,s,"PROOF_REPLAY","incomplete replay journal");
  return 1;
}

static int replay_trace(Plan *p, const Machine *m, const Claim *c, Execution *x) {
  Item *s = by_name(p,c->subject);
  Item *law = by_name(p,"contract_replayStep10");
  Item *step = by_name(p,"replayStep10");
  if (!s || !law || !step || !m->step || strcmp(law->role,"contract"))
    return fault(p->r,"PROOF_REPLAY",c->subject,"expected the checked step, law and subject");
  K *k = &p->k;
  kernel_begin_unit(k);
  V ty = wh(k,law->type);
  if (ty->op != PATH || !equal(k,ty,path(k,step->type,step->ref,X(ty,2))) || k->diag.set)
    return problem(p,law,"PROOF_REPLAY","the contract must start at the admitted step");
  if (!observations(p,s,x)) return 0;
  if (kernel_verifications_ambiguous(k)) {
    kernel_flush_verifications(k);
    if (!observations(p,s,x)) return 0;
  }
  p->r->replayed += x->decisions;
  return trace_replay(&x->trace,m->step,x->records,x->decisions);
}

int execution(Plan *p, const Machine *m, const Claim *c, Execution *x) {
  if (!c->kind || c->kind > CLAIM_REPLAY || c->arity != arity_of(c->kind) ||
      m->roles.count != ROLE_COUNT || !m->roles.guarded)
    return fault(p->r,"PROOF_INPUT",NULL,"claim does not match the admitted profile");
  if (!trace_begin(&x->trace)) return fault(p->r,"CHECK_MEMORY",NULL,"no room for trace");
  encode_claim(c,x->public_data);
  x->decisions = 0;
  unsigned mask = hidden_arguments(c->kind);
  int ok;
  if (c->kind == CLAIM_REPLAY) ok = replay_trace(p,m,c,x);
  else if (c->kind == CLAIM_SYNC)
    ok = trace_pair(&x->trace,m->roles.entry[0],m->roles.entry[2],
                    c->args,mask,c->result,c->second);
  else {
    unsigned index = c->kind == CLAIM_HIDDEN_NODE ? 0 :
                     c->kind == CLAIM_HIDDEN_LIGHT ? 2 : c->kind-1;
    const Entry *e = m->roles.entry[index];
    ok = e->arity == c->arity && trace_program(&x->trace,e,c->args,mask,c->result);
  }
  return ok || fault(p->r,"PROOF_TRACE",NULL,"invalid entry, result bound or row count");
}
