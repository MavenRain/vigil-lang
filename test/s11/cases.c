/* Fixture writer for emitted C compiler artifacts. It never computes
   a verdict. The guest laws and the external test driver supply it. */
#include "verifier/verifier.h"
#include <inttypes.h>

enum { LIMIT = V11_LIMIT+1, PATH_SIZE = 2048 };
typedef struct {
  unsigned size, proof, gas, reject, transaction, fixed, query, phase, rows, nevm, nwasm;
  unsigned char program[32], header[HEADER];
} Manifest;

static unsigned char argument[LIMIT], module[V11_WASM];

static FILE *file(const char *stem, const char *suffix, const char *mode) {
  char name[PATH_SIZE];
  int n = snprintf(name,sizeof name,"%s%s",stem,suffix);
  return n > 0 && n < PATH_SIZE ? fopen(name,mode) : NULL;
}

static int digit(int c) {
  if (c >= '0' && c <= '9') return c-'0';
  return c >= 'a' && c <= 'f' ? c-'a'+10 : -1;
}

static int hex_string(const char *s, unsigned char *out, unsigned n) {
  if (strlen(s) != 2*n+1 || s[2*n] != '\n') return 0;
  for (unsigned i = 0; i < n; ++i) {
    int a = digit(s[2*i]), b = digit(s[2*i+1]);
    if (a < 0 || b < 0) return 0;
    out[i] = (unsigned char)(16*a+b);
  }
  return 1;
}

static int value(const char *s, unsigned *n) {
  char *end = NULL;
  if (*s < '0' || *s > '9') return 0;
  unsigned long x = strtoul(s,&end,10);
  if (x > 1000000000 || !end || strcmp(end,"\n")) return 0;
  *n = (unsigned)x;
  return 1;
}

static int read_manifest(FILE *f, Manifest *m) {
  char buf[256];
  int kind = 0, header = 0, program = 0;
  while (fgets(buf,sizeof buf,f)) {
    char *s = strchr(buf,' ');
    if (!s) return 0;
    *s++ = 0;
    if (!strcmp(buf,"V11")) {
      if (!strncmp(s,"checkpoint ",11) && value(s+11,&m->phase) && m->phase <= 2) kind = 1;
      else if (!strncmp(s,"execution ",10) && value(s+10,&m->rows)) kind = 2;
      else return 0;
    } else if (!strcmp(buf,"bytes")) { if (!value(s,&m->size)) return 0; }
    else if (!strcmp(buf,"proof")) { if (!value(s,&m->proof)) return 0; }
    else if (!strcmp(buf,"gas")) { if (!value(s,&m->gas)) return 0; }
    else if (!strcmp(buf,"reject")) { if (!value(s,&m->reject)) return 0; }
    else if (!strcmp(buf,"transaction")) { if (!value(s,&m->transaction)) return 0; }
    else if (!strcmp(buf,"fixed")) { if (!value(s,&m->fixed)) return 0; }
    else if (!strcmp(buf,"query")) { if (!value(s,&m->query)) return 0; }
    else if (!strcmp(buf,"evm")) { if (!value(s,&m->nevm)) return 0; }
    else if (!strcmp(buf,"wasm")) { if (!value(s,&m->nwasm)) return 0; }
    else if (!strcmp(buf,"program")) program = hex_string(s,m->program,32);
    else if (!strcmp(buf,"header")) header = kind == 1 ? !strcmp(s,"VCP1\n") :
                                                        hex_string(s,m->header,HEADER);
  }
  if (ferror(f) || !header || !program || !m->nevm || m->nevm > V11_CODE ||
      !m->nwasm || m->nwasm > V11_WASM || !m->reject || m->gas <= m->reject) return 0;
  if (m->size > V11_LIMIT) return 0;
  uint64_t standard = 21000+16*m->size+(uint64_t)m->gas, floor = 21000+40*m->size;
  if (m->transaction != (standard > floor ? standard : floor)) return 0;
  if (!m->fixed || (m->query != 0) != (kind == 2) ||
      m->fixed+(uint64_t)QUERIES*m->query != m->gas) return 0;
  if (kind == 1) return m->size == V11_FRAME && !m->proof;
  return kind == 2 && m->rows >= MIN_ROWS && m->rows <= MAX_ROWS &&
         m->proof >= 1024 && m->size >= m->proof+64;
}

static int unpack(FILE *f, const Manifest *m) {
  for (unsigned i = 0; i < m->size; ++i) {
    int a = digit(fgetc(f));
    int b = digit(fgetc(f));
    if (a < 0 || b < 0) return 0;
    argument[i] = (unsigned char)(16*a+b);
  }
  return fgetc(f) == '\n' && fgetc(f) == EOF && !ferror(f);
}

static int original(FILE *f, const Manifest *m) {
  for (unsigned i = 0; i < m->proof; ++i)
    if (fgetc(f) != argument[i]) return 0;
  return fgetc(f) == EOF && !ferror(f);
}

static void frame_word(unsigned i, uint64_t x) {
  for (unsigned j = 0; j < 8; ++j) argument[36+8*i+7-j] = (unsigned char)(x>>(8*j));
}

static void frame(const Manifest *m) {
  static const unsigned values[][16] = {
    {0,17,7,9,42,1,0,1,0,0,142,241,342,442,1,0},
    {1,17,7,9,1,1,0,8,10,2,602,702,0,0,0,0},
    {2,17,8,10,3,1,0,1,0,0,602,702,803,903,1,0}
  };
  memcpy(argument,"VCP1",4);
  memcpy(argument+4,m->program,32);
  for (unsigned i = 0; i < 16; ++i) frame_word(i,values[m->phase][i]);
}

static int change_frame(const char *kind) {
  static const char *const field[] = {
    "phase","network","authority","epoch","slot","height","prefix","proposal",
    "successor","new-epoch","sync"
  };
  /* One additional successor field names the due synchronization
     slot. The first ten words include the proposed successor. */
  if (!strcmp(kind,"veto")) frame_word(15,1);
  else if (!strcmp(kind,"high-veto")) frame_word(15,UINT64_MAX);
  else if (!strcmp(kind,"faults")) frame_word(14,UINT64_MAX);
  else if (!strcmp(kind,"disabled")) frame_word(12,442);
  else if (!strcmp(kind,"late")) frame_word(12,343);
  else if (!strcmp(kind,"damaged")) frame_word(10,501);
  else if (!strcmp(kind,"arrival")) frame_word(10,603);
  else if (!strcmp(kind,"missing")) frame_word(11,0);
  else if (!strcmp(kind,"repeat")) { frame_word(11,142); frame_word(13,342); }
  else if (!strcmp(kind,"mixed")) { frame_word(11,602); frame_word(13,803); }
  else if (!strcmp(kind,"seals")) { frame_word(12,602); frame_word(13,702); }
  else if (!strcmp(kind,"votes")) { frame_word(10,803); frame_word(11,903); }
  else if (!strcmp(kind,"reordered")) {
    frame_word(10,900); frame_word(11,801); frame_word(12,700); frame_word(13,601);
  } else {
    for (unsigned i = 0; i < sizeof field/sizeof field[0]; ++i)
      if (!strcmp(kind,field[i])) {
        unsigned at = i < 8 ? i : i-1;
        argument[36+8*at+7] ^= 1;
        return 1;
      }
    return 0;
  }
  return 1;
}

static int change_proof(const Manifest *m, const char *kind) {
  unsigned layers = 0;
  for (unsigned n = DEGREE*m->rows; n > 1; n /= 2) ++layers;
  unsigned last = HEADER+32*(layers+2), salt = last+16;
  if (!strcmp(kind,"suite")) argument[4] ^= 1;
  else if (!strcmp(kind,"length")) argument[12] ^= 1;
  else if (!strcmp(kind,"statement")) argument[16] ^= 1;
  else if (!strcmp(kind,"root")) argument[HEADER] ^= 1;
  else if (!strcmp(kind,"final")) argument[last] ^= 1;
  else if (!strcmp(kind,"constant")) memset(argument+last,255,4);
  else if (!strcmp(kind,"noncanonical")) memset(argument+salt+32,255,4);
  else if (!strcmp(kind,"salt")) argument[salt] ^= 1;
  else if (!strcmp(kind,"trace")) argument[salt+32] ^= 1;
  else if (!strcmp(kind,"fri")) argument[m->proof-1] ^= 1;
  else if (!strcmp(kind,"selector")) argument[m->proof] ^= 1;
  else if (!strcmp(kind,"copy")) argument[m->proof+5*4] ^= 1;
  else if (!strcmp(kind,"path")) argument[m->size-1] ^= 1;
  else return 0;
  return 1;
}

static int change(const Manifest *m, const char *kind, unsigned *n) {
  *n = m->size;
  if (!strcmp(kind,"valid") || !strcmp(kind,"chain") || !strcmp(kind,"foreign")) return 1;
  if (m->proof && !strcmp(kind,"retarget")) {
    if (!memcmp(argument,m->header,HEADER)) return 0;
    memcpy(argument,m->header,HEADER);
    return 1;
  }
  if (!strcmp(kind,"empty")) *n = 0;
  else if (!strcmp(kind,"short")) --*n;
  else if (!strcmp(kind,"trailer")) argument[(*n)++] = 1;
  else if (!strcmp(kind,"identity")) { memcpy(argument,m->program,32); *n = 32; }
  else if (!strcmp(kind,"maximum")) memset(argument,255,*n);
  else if (!strcmp(kind,"zero")) memset(argument,0,*n);
  else if (!strcmp(kind,"version")) argument[3] ^= 1;
  else if (!strcmp(kind,"program")) argument[m->proof ? 16 : 4] ^= 1;
  else return m->proof ? change_proof(m,kind) : change_frame(kind);
  return 1;
}

static int leb(FILE *f, unsigned x) {
  do {
    unsigned byte = x & 127;
    x >>= 7;
    if (fputc((int)(x ? byte|128 : byte),f) == EOF) return 0;
  } while (x);
  return 1;
}

static unsigned size_leb(unsigned n) { return n < 128 ? 1 : n < 16384 ? 2 : 3; }

/* Append only data segments. Dirty scratch tests independence from
   caller memory. The verifier's actual code section stays identical. */
static int fixture(FILE *f, unsigned length, unsigned n) {
  static const unsigned char dirty[] = {0,0x41,0,0x0b,0x80,0x20};
  unsigned bytes = 1+sizeof dirty+4096+3+size_leb(V11_INPUT)+size_leb(n)+n;
  if (fwrite(module,1,length,f) != length || fputc(11,f) == EOF || !leb(f,bytes) ||
      !leb(f,2) || fwrite(dirty,1,sizeof dirty,f) != sizeof dirty) return 0;
  for (unsigned i = 0; i < 4096; ++i) if (fputc(255,f) == EOF) return 0;
  return fputc(0,f) != EOF && fputc(0x41,f) != EOF && leb(f,V11_INPUT) &&
         fputc(0x0b,f) != EOF && leb(f,n) && fwrite(argument,1,n,f) == n;
}

/* Geth 1.14.12 takes gas from the genesis when using a prestate.
   Set both limits to the same value. Leave the chain rules intact. */
static int state(const char *root, const char *stem, const char *net, unsigned gas) {
  char source[96], dest[96], data[2048];
  int a = snprintf(source,sizeof source,"/test/s11/%s.json",net);
  int b = snprintf(dest,sizeof dest,"-%s-%u.json",net,gas);
  if (a < 0 || b < 0 || (size_t)a >= sizeof source || (size_t)b >= sizeof dest) return 0;
  FILE *f = file(root,source,"rb");
  if (!f) return 0;
  size_t n = fread(data,1,sizeof data,f);
  int bad = ferror(f);
  if (fclose(f) || bad || n >= sizeof data || memchr(data,0,n)) return 0;
  data[n] = 0;
  const char *match = "0x5f5e100";
  char *p = strstr(data,match);
  if (!p || strstr(p+1,match)) return 0;
  *p = 0;
  f = file(stem,dest,"wb");
  if (!f) return 0;
  int ok = fprintf(f,"%s0x%x%s",data,gas,p+strlen(match)) > 0;
  return !fclose(f) && ok;
}

/* Decode the very words supplied to both targets for guest evaluation. */
static int frame_arguments(const char *stem) {
  FILE *f = file(stem,".args","wb");
  if (!f) return 0;
  int ok = 1;
  for (unsigned i = 0; i < 16; ++i) {
    uint64_t word = 0;
    for (unsigned j = 0; j < 8; ++j)
      word = (word<<8) | argument[36+8*i+j];
    if (fprintf(f,"%" PRIu64 "%c",word,i == 15 ? '\n' : ' ') < 0) ok = 0;
  }
  return !fclose(f) && ok;
}

static int output(const Manifest *m, const char *stem, const char *kind, unsigned n, const char *root) {
  if (!m->proof && n == V11_FRAME && !frame_arguments(stem)) return 0;
  FILE *f = file(stem,".wasm","wb");
  if (!f) return 0;
  int ok = fixture(f,m->nwasm,n);
  if (fclose(f) || !ok) return 0;
  f = file(stem,".hex","wb");
  if (!f) return 0;
  unsigned tokens = 0;
  for (unsigned i = 0; i < n; ++i) {
    if (fprintf(f,"%02x",(unsigned)argument[i]) < 0) ok = 0;
    tokens += argument[i] ? 4 : 1;
  }
  if (fputc('\n',f) == EOF) ok = 0;
  if (fclose(f) || !ok) return 0;
  unsigned gas = n == m->size && strcmp(kind,"chain") ? m->gas : m->reject;
  static const char *const net[] = {"adiri","sepolia","other"};
  for (unsigned i = 0; i < 3; ++i)
    if (!state(root,stem,net[i],gas) || !state(root,stem,net[i],gas-1)) return 0;
  uint64_t standard = 21000+4*tokens+(uint64_t)gas, floor = 21000+10*tokens;
  return printf("%u %u %u %" PRIu64 " %u %u %u\n",n,gas,gas-1,
                standard > floor ? standard : floor,tokens,m->nevm,m->nwasm) >= 0;
}

static int make_case(int argc, char **argv) {
  if (argc != 5 && argc != 7) return 0;
  Manifest m = {0};
  FILE *f = file(argv[1],".abi","rb");
  if (!f) return 0;
  int ok = read_manifest(f,&m);
  if (fclose(f) || !ok) return 0;
  f = file(argv[1],".wasm","rb");
  if (!f) return 0;
  ok = fread(module,1,m.nwasm,f) == m.nwasm && fgetc(f) == EOF && !ferror(f);
  if (fclose(f) || !ok) return 0;
  if (m.proof) {
    if (argc != 7) return 0;
    f = fopen(argv[5],"rb");
    if (!f) return 0;
    ok = unpack(f,&m);
    if (fclose(f) || !ok) return 0;
    f = fopen(argv[6],"rb");
    if (!f) return 0;
    ok = original(f,&m);
    if (fclose(f) || !ok) return 0;
    int differs = memcmp(argument,m.header,HEADER) != 0;
    int negative = !strcmp(argv[3],"foreign") || !strcmp(argv[3],"retarget");
    if (differs != negative) return 0;
  } else {
    if (argc != 5) return 0;
    frame(&m);
  }
  unsigned n = 0;
  return change(&m,argv[3],&n) && output(&m,argv[2],argv[3],n,argv[4]);
}

int main(int argc, char **argv) {
  if (make_case(argc,argv) && !fflush(stdout)) return 0;
  fputs("S11 fixture failed\n",stderr);
  return 1;
}
