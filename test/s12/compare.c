/* Compare the two independent verifiers on an admitted source. With
   --frozen, read a reference VST1 proof and keep a fresh VLG1 proof. */
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include "store/execution.h"
#include "ligero/ligero.h"
#include "stark/internal.h"

static int read_reference(const char *path, Proof *proof) {
  proof->bytes = malloc(MAX_PROOF+1u);
  if (!proof->bytes) return 0;
  FILE *f = fopen(path,"rb");
  if (!f) return 0;
  size_t n = fread(proof->bytes,1,MAX_PROOF+1u,f);
  int bad = ferror(f);
  if (fclose(f) || bad || !n || n > MAX_PROOF) return 0;
  proof->n = (unsigned)n;
  return 1;
}

static int save_new(const char *path, const Proof *proof) {
  int fd = open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
  if (fd < 0) return 0;
  ssize_t n = write(fd,proof->bytes,proof->n);
  if (close(fd) || n < 0 || (size_t)n != proof->n) {
    (void)unlink(path);
    return 0;
  }
  return 1;
}

static int compare_proofs(Plan *p, const Machine *m, Execution *private_run,
                          Execution *public_run, const char *reference,
                          const char *output) {
  const Suite *s = &production_suite;
  Hash program = definitions(p,m,s->definition);
  Hash claim = statement(s,program,private_run);
  Hash expected = statement(s,program,public_run);
  Trace *t = &public_run->trace;
  Layout12 d;
  if (memcmp(claim.b,expected.b,32) || !ligero_layout(t->n,&d) ||
      !trace_satisfied(&private_run->trace)) return 0;
  for (unsigned i = 0; i < t->n; ++i)
    for (unsigned j = 0; j < 3; ++j) t->row[i].v[j] = PRIME;
  Proof a = {0}, b = {0};
  clock_t start = clock();
  int ok = reference ? read_reference(reference,&a) :
           stark_prove(&private_run->trace,s,claim,&a);
  clock_t ready = clock();
  if (ok) ok = stark_verify(t,s,expected,a.bytes,a.n);
  clock_t verified = clock();
  if (ok) ok = ligero_prove(&private_run->trace,s,claim,&b) && b.n == d.bytes;
  clock_t generated = clock();
  if (ok) ok = ligero_verify(t,s,expected,b.bytes,b.n);
  clock_t checked = clock();
  if (ok) {
    program.b[0] ^= 1;
    Hash changed = statement(s,program,public_run);
    program.b[0] ^= 1;
    public_run->public_data[72] ^= 1;
    Hash result = statement(s,program,public_run);
    public_run->public_data[72] ^= 1;
    ok = !ligero_verify(t,s,changed,b.bytes,b.n) &&
         !ligero_verify(t,s,result,b.bytes,b.n) &&
         !ligero_verify(t,s,expected,a.bytes,a.n) &&
         !stark_verify(t,s,expected,b.bytes,b.n);
  }
  if (ok && output) ok = save_new(output,&b);
  if (ok) {
    double scale = 1.0/CLOCKS_PER_SEC;
    ok = start != (clock_t)-1 && ready >= start && verified >= ready &&
         generated >= verified && checked >= generated &&
         printf("rows=%u used=%u replay=%u vst1=%u %s=%.6f verify=%.6f "
                "vlg1=%u generate=%.6f verify=%.6f cpu seconds\n",
                t->n,t->used,public_run->decisions,a.n,reference ? "read" : "generate",
                ((double)ready-(double)start)*scale,((double)verified-(double)ready)*scale,
                b.n,((double)generated-(double)verified)*scale,
                ((double)checked-(double)generated)*scale) >= 0;
  }
  free(a.bytes);
  free(b.bytes);
  return ok;
}

int main(int argc, char **argv) {
  const char *reference = NULL, *output = NULL;
  if (argc >= 4 && !strcmp(argv[1],"--frozen")) {
    reference = argv[2];
    output = argv[3];
    argv += 3;
    argc -= 3;
  }
  if (argc < 4) return 2;
  Plan p = {0};
  Report r = {0};
  Machine m = {0};
  Claim c = {0}, visible = {0};
  Execution x = {0}, y = {0};
  p.r = &r;
  kernel_init(&p.k);
  int ok = source_machine(&p,&m,argv[1]) && parse_claim(&c,1,argc-2,argv+2,&r) &&
           execution(&p,&m,&c,&x) && public_claim(&visible,x.public_data) &&
           execution(&p,&m,&visible,&y) && compare_proofs(&p,&m,&x,&y,reference,output);
  free(x.trace.row);
  free(y.trace.row);
  arena_release(&p.k.arena);
  if (!ok) fprintf(stderr,"S12 comparison failed %s %s\n",r.code,r.message);
  return ok && !fflush(stdout) ? 0 : 1;
}
