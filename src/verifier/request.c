/* Specialize on the admitted program and public statement. Preparing
   an argument adds public openings. It never calls a proof verifier. */
#include <fcntl.h>
#include <inttypes.h>
#include <unistd.h>
#include "verifier/verifier.h"

static int prepare_proof(Plan *p, Machine *m, V11Spec *s, Tree *tree, int argc, char **args) {
  Claim c = {0};
  Execution x = {0};
  Public pub = {0};
  Protocol *v = &s->protocol;
  const Suite *h = &production_suite;
  int ok = parse_claim(&c,0,argc,args,p->r) && execution(p,m,&c,&x);
  if (ok) {
    ok = h->definition == H_SHA3 && h->trace == H_SHA256 && h->verifier == H_KECCAK &&
         initialize(v,&x.trace,h,statement(h,s->program,&x)) &&
         selectors(&pub,&x.trace,v->length) && public_coset(v,&pub) && public_tree(v,&pub,tree);
    if (ok) {
      s->columns = tree->node[1];
      s->size = v->size+QUERIES*(64+32*(v->rounds+1));
      ok = s->size <= V11_LIMIT;
    }
    if (!ok) fault(p->r,"VERIFIER_LIMIT",NULL,"cannot bound the public opening tree");
  }
  release_public(&pub);
  free(x.trace.row);
  return ok;
}

static int specialize(Plan *p, Machine *m, V11Spec *s, Tree *tree, int argc, char **args) {
  if (argc < 1) return fault(p->r,"USAGE",NULL,"missing public claim");
  s->program = definitions(p,m,production_suite.definition);
  if (strcmp(args[0],"checkpoint")) return prepare_proof(p,m,s,tree,argc,args);
  if (argc != 2 || args[1][0] < '0' || args[1][0] > '2' || args[1][1])
    return fault(p->r,"CHECKPOINT_INPUT",NULL,"choose one checkpoint phase from 0 to 2");
  kernel_begin_unit(&p->k);
  if (!checkpoint_interface(&p->k))
    return fault(p->r,"CHECKPOINT_ERASURE","checkpoint11","missing checked light projection");
  if (kernel_verifications_ambiguous(&p->k)) {
    kernel_flush_verifications(&p->k);
    if (!checkpoint_interface(&p->k))
      return fault(p->r,"CHECKPOINT_ERASURE","checkpoint11","cannot repeat projection check");
  }
  s->light = m->roles.entry[2];
  s->phase = (unsigned)(args[1][0]-'0');
  s->size = V11_FRAME;
  return 1;
}

static int write_new(const char *name, const unsigned char *data, unsigned n, Report *r) {
  int fd = open(name,O_WRONLY|O_CREAT|O_EXCL,0600);
  if (fd < 0) return fault(r,"IO",NULL,"choose a new verifier output file");
  unsigned i = 0;
  while (i < n) {
    ssize_t k = write(fd,data+i,n-i);
    if (k <= 0) break;
    i += (unsigned)k;
  }
  if (close(fd) || i != n) {
    (void)unlink(name);
    return fault(r,"IO",NULL,"cannot complete verifier output");
  }
  return 1;
}

static void encode_hex(char *out, const unsigned char *data, unsigned n) {
  static const char digit[] = "0123456789abcdef";
  for (unsigned i = 0; i < n; ++i) {
    out[2*i] = digit[data[i]>>4];
    out[2*i+1] = digit[data[i]&15];
  }
  out[2*n] = 0;
}

static int write_hex(const char *name, const unsigned char *data, unsigned n, Report *r) {
  if (n > V11_LIMIT) return fault(r,"VERIFIER_LIMIT",NULL,"oversized encoding");
  char *buf = malloc(2*n+1);
  if (!buf) return fault(r,"CHECK_MEMORY",NULL,"no room for hex");
  encode_hex(buf,data,n);
  buf[2*n] = '\n';
  int ok = write_new(name,(const unsigned char *)buf,2*n+1,r);
  free(buf);
  return ok;
}

static int input_bytes(const char *path, unsigned char *dst, unsigned n, Report *r) {
  FILE *f = fopen(path,"rb");
  if (!f) return fault(r,"IO",NULL,"cannot read proof");
  int ok = fread(dst,1,n,f) == n && fgetc(f) == EOF;
  int bad = ferror(f);
  if (fclose(f) || bad) return fault(r,"IO",NULL,"failed to read proof");
  return ok || fault(r,"PROOF_SIZE",NULL,"expected exact VST1 length");
}

int v11_package(const V11Spec *s, const Tree *tree, const char *proof, const char *out, Report *r) {
  if (s->light) return fault(r,"USAGE",NULL,"calldata expects an execution proof");
  Protocol state = s->protocol;
  Protocol *p = &state;
  if (p->rounds > MAX_LAYERS || p->size < HEADER+32*(p->rounds+2)+16 ||
      p->size > s->size || s->size > V11_LIMIT || tree->tag ||
      tree->leaves != p->length/2 || !tree->node || !tree->data)
    return fault(r,"VERIFIER_LIMIT",NULL,"invalid argument dimensions");
  unsigned char *raw = malloc(s->size);
  if (!raw) return fault(r,"CHECK_MEMORY",NULL,"no room for calldata");
  int ok = input_bytes(proof,raw,p->size,r) && !memcmp(p->header,raw,HEADER);
  for (unsigned i = 1; ok && i <= p->rounds+2; ++i) {
    memcpy(p->roots[i].b,raw+HEADER+(i-1)*32,32);
    ok = challenge(p,i);
  }
  if (ok) ok = unpack_ext(raw+HEADER+32*(p->rounds+2),&p->last) && sample(p);
  Cursor c = {p->size,s->size,raw,NULL};
  for (unsigned i = 0; ok && i < QUERIES; ++i)
    ok = emit_opening(&c,tree,p->query[i]);
  if (!ok || c.pos != c.size)
    ok = fault(r,"PROOF_INPUT",NULL,"cannot locate openings for this statement");
  else ok = write_hex(out,raw,s->size,r);
  free(raw);
  return ok;
}

int v11_artifacts(const V11Spec *s, const V11Output *o, const char *stem, Report *r) {
  if (o->nevm > V11_CODE || o->nwasm > V11_WASM || s->size > V11_LIMIT)
    return fault(r,"VERIFIER_LIMIT",NULL,"invalid artifact dimensions");
  char files[3][1024], program[65], header[2*HEADER+1], columns[65], text[1800];
  static const char *const suffix[] = {".evm",".wasm",".abi"};
  if (!*stem || strlen(stem) > sizeof files[0]-6)
    return fault(r,"IO",NULL,"invalid verifier output stem");
  for (unsigned i = 0; i < 3; ++i) {
    strcpy(files[i],stem);
    strcat(files[i],suffix[i]);
  }
  encode_hex(program,s->program.b,32);
  encode_hex(columns,s->columns.b,32);
  encode_hex(header,s->protocol.header,HEADER);
  uint64_t ordinary = 21000+16*s->size+o->gas, floor = 21000+40*s->size;
  int n = snprintf(text,sizeof text,
    "V11 %s %u\nbytes %u\nproof %u\ngas %" PRIu64 "\nreject %" PRIu64
    "\ntransaction %" PRIu64 "\nfixed %" PRIu64 "\nquery %" PRIu64
    "\nevm %u\nstack %u\nmemory %u\nwasm %u\npages %u\ninput %u\n"
    "chains 11155111 2017\nprogram %s\nheader %s\ncolumns %s\n",
    s->light ? "checkpoint" : "execution",s->light ? s->phase : s->protocol.n,
    s->size,s->protocol.size,o->gas,o->reject,ordinary > floor ? ordinary : floor,
    o->fixed,o->query,o->nevm,o->stack,o->memory,o->nwasm,o->pages,V11_INPUT,program,
    s->light ? "VCP1" : header,s->light ? "none" : columns);
  if (n < 0 || (size_t)n >= sizeof text) return fault(r,"IO",NULL,"cannot describe verifier");
  if (!write_hex(files[0],o->evm,o->nevm,r)) return 0;
  if (write_new(files[1],o->wasm,o->nwasm,r)) {
    if (write_new(files[2],(const unsigned char *)text,(unsigned)n,r)) return 1;
    (void)unlink(files[1]);
  }
  (void)unlink(files[0]);
  return 0;
}

int v11_request(sqlite3 *db, const char *source, int pack, int argc, char **args, Report *r) {
  Plan p = {0};
  Machine m = {0};
  V11Spec spec = {0};
  V11Guest guest;
  Tree public = {0};
  V11Output *out = NULL;
  int skip = pack ? 2 : 1;
  if (argc <= skip) return fault(r,"USAGE",NULL,"expected output, optional proof and claim");
  if (!v11_guest(&guest)) return fault(r,"VERIFIER_GUEST",NULL,"unsupported checked verifier");
  p.db = db;
  p.r = r;
  kernel_init(&p.k);
  int ok;
#ifndef VIGIL_SOURCE_ONLY
  if (db) {
    if (!execute(db,"BEGIN",r)) {
      arena_release(&p.k.arena);
      return 0;
    }
    ok = stored_machine(&p,&m);
  } else
#endif
  ok = source_machine(&p,&m,source);
  if (ok) ok = specialize(&p,&m,&spec,&public,argc-skip,args+skip);
#ifndef VIGIL_SOURCE_ONLY
  if (db) ok = end_tx(db,ok,0,r);
#endif
  if (ok && pack) ok = v11_package(&spec,&public,args[1],args[0],r);
  else if (ok) {
    out = calloc(1,sizeof *out);
    if (!out) ok = fault(r,"CHECK_MEMORY",NULL,"no room for verifier");
    else ok = v11_build(&spec,&guest,out,r) && v11_artifacts(&spec,out,args[0],r);
  }
  release_tree(&public);
  free(out);
  arena_release(&p.k.arena);
  return ok && (puts(pack ? "packed" : "emitted") >= 0 || fault(r,"IO",NULL,"output failed"));
}
