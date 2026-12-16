/* Two protocol-specific observations on ordinary pairs and functions.
   Keep the operands in the checked graph. Re-evaluate on substitution. */
#include <string.h>
#include "kernel/elab.h"
#include "kernel/slh.h"

enum { CHUNKS = (SLH_SIG+31)/32, SLH_WORK = 4050 };
static const char prefix[] = "slh128s_";

int signature_literal(const char *name) {
  return name && !strncmp(name,prefix,sizeof prefix-1);
}

/* Split off the largest power of two strictly below n.
   The largest type is 246 leaves with depth eight. */
static unsigned split(unsigned n) {
  if (n < 2) return 0;
  unsigned mid = 1;
  while (mid <= (n-1)/2) mid *= 2;
  return mid;
}

static V tuple_type(K *k, unsigned n) {
  if (n == 1) return A(NAT);
  unsigned mid = split(n);
  V l = tuple_type(k,mid);
  V r = n-mid == mid ? l : tuple_type(k,n-mid);
  return constant(k,SIG,l,r);
}

static V signature_part(K *k, const char *hex, unsigned base, unsigned n) {
  if (n > 1) {
    unsigned mid = split(n);
    V l = signature_part(k,hex,base,mid);
    V r = signature_part(k,hex,base+mid,n-mid);
    return N2(PAIR,l,r);
  }
  unsigned start = base*64;
  unsigned size = 2*SLH_SIG-start;
  if (size > 64) size = 64;
  Wide value = number(0);
  for (unsigned i=0;i<size;i++) {
    unsigned char x = (unsigned char)hex[start+size-1-i];
    unsigned digit;
    if (x >= '0' && x <= '9') digit = x-'0';
    else if (x >= 'a' && x <= 'f') digit = x-'a'+10;
    else return fail(k,"SLH_ENCODING","signature needs lower-case hexadecimal");
    value.w[i/8] |= (uint32_t)digit << (4*(i%8));
  }
  return numeral(k,value);
}

Typed decode_signature(K *k, const char *name) {
  if (!signature_literal(name) || strlen(name) != sizeof prefix-1 + 2*SLH_SIG)
    return reject(k,"SLH_ENCODING","expected 7856 signature bytes");
  V value = signature_part(k,name+(sizeof prefix-1),0,CHUNKS);
  return typed(value,tuple_type(k,CHUNKS));
}

Typed protocol_form(K *k, int op, const Term **src) {
  V entry = constant(k,SIG,tuple_type(k,4),A(BOOL));
  V book = constant(k,PI,A(NAT),entry);
  V args[6] = {NULL};
  int books = op == SLH_VOTE ? 1 : 3;
  args[0] = check_at(k,src[0],tuple_type(k,SLH_FRAME));
  for (int i=1;i<=books;i++) args[i] = check_at(k,src[i],book);
  args[books+1] = check_at(k,src[books+1],A(NAT));
  args[books+2] = check_at(k,src[books+2],tuple_type(k,CHUNKS));
  return typed(make(k,op,books+3,args[0],args[1],args[2],args[3],args[4],args[5]),A(BOOL));
}

typedef unsigned char Byte;

/* An open operand stays neutral. A closed word that cannot be
   encoded is invalid. Never truncate a wide natural to fit the wire. */
enum { INVALID = -1, OPEN = 0, READY = 1 };
static int word(K *k, V term, uint64_t *value) {
  V v = wh(k,term);
  if (v->op != NUM) return OPEN;
  for (int i=2;i<LIMBS;i++) if (v->num.w[i]) return INVALID;
  *value = (uint64_t)v->num.w[1]<<32 | v->num.w[0];
  return READY;
}

static int words(K *k, V term, unsigned n, uint64_t *out) {
  if (n == 1) return word(k,term,out);
  V v = wh(k,term);
  if (v->op != PAIR) return OPEN;
  int ok = words(k,X(v,0),n/2,out);
  return ok == READY ? words(k,X(v,1),n/2,out+n/2) : ok;
}

static int signature(K *k, V term, unsigned base, unsigned n, Byte *out) {
  V v = wh(k,term);
  if (n > 1) {
    if (v->op != PAIR) return OPEN;
    unsigned mid = split(n);
    int ok = signature(k,X(v,0),base,mid,out);
    return ok == READY ? signature(k,X(v,1),base+mid,n-mid,out) : ok;
  }
  if (v->op != NUM) return OPEN;
  unsigned start = base*32;
  unsigned size = SLH_SIG-start;
  if (size > 32) size = 32;
  for (unsigned i=size/4;i<LIMBS;i++) if (v->num.w[i]) return INVALID;
  for (unsigned i=0;i<size;i++)
    out[start+size-1-i] = (Byte)(v->num.w[i/4] >> (8*(i%4)));
  return READY;
}

static void encode(Byte *dst, uint64_t n) {
  for (unsigned j=0;j<8;j++) dst[j] = (Byte)(n >> (56-8*j));
}

/* The message contains every enrolled key, including disabled ones.
   A repeated key anywhere in a transition invalidates the transition. */
static int roster(K *k, V book, unsigned n, SlhEvidence *e, size_t *end) {
  for (unsigned i=0;i<n;i++) {
    V member = wh(k,apply(k,book,numeral(k,number(i))));
    if (member->op != PAIR) return OPEN;
    uint64_t key[4];
    int ok = words(k,X(member,0),4,key);
    if (ok != READY) return ok;
    V flag = wh(k,X(member,1));
    if (flag != A(YES) && flag != A(NO)) return OPEN;
    if (*end > SLH_MESSAGE-SLH_KEY-1-8) return INVALID;
    Byte *dst = e->message+*end;
    for (unsigned j=0;j<4;j++) encode(dst+8*j,key[j]);
    dst[SLH_KEY] = flag == A(YES);
    for (size_t j=SLH_HEADER;j<*end;j+=SLH_KEY+1)
      if (!memcmp(dst,e->message+j,SLH_KEY)) return INVALID;
    *end += SLH_KEY+1;
  }
  return READY;
}

static int valid_size(uint64_t n, uint64_t threshold) {
  return threshold && threshold <= n && n <= SLH_ROSTER;
}

static int valid_frame(const uint64_t *f, int change) {
  if (!valid_size(f[4],f[5]) || f[6]>64) return 0;
  if (f[6]<64 && (f[7] >> f[6])) return 0;
  if (change) {
    return f[1]!=f[8] && f[2]!=UINT64_MAX && f[9]==f[2]+1 &&
           valid_size(f[10],f[11]) && valid_size(f[12],f[13]) &&
           f[3]<=f[14] && !f[15];
  }
  if (f[6]>=64 || f[8]!=f[6]+1 || f[9]>1) return 0;
  for (unsigned i=10;i<SLH_FRAME;i++) if (f[i]) return 0;
  return 1;
}

struct SlhSlot {
  SlhEvidence evidence;
  SlhSlot *next;
};

static SlhSlot *acquire_slot(K *k) {
  SlhSlot *slot = k->slh_pool;
  if (slot) {
    k->slh_pool = slot->next;
    slot->next = NULL;
    return slot;
  }
  return arena_alloc(&k->arena,sizeof *slot);
}

static void release_slot(K *k, SlhSlot *slot) {
  slot->next = k->slh_pool;
  k->slh_pool = slot;
}

static V rejected(K *k, V t, int code) {
  return code == INVALID ? A(NO) : t;
}

static V protocol_eval(K *k, V t, int change, int index, const uint64_t *f,
                       uint64_t i, SlhEvidence *e) {
  memcpy(e->message,change ? "VIGILr01" : "VIGILv01",8);
  for (unsigned j=0;j<SLH_FRAME;j++) encode(e->message+8+8*j,f[j]);
  size_t end = SLH_HEADER, keys = end;
  int ok = roster(k,X(t,1),(unsigned)f[4],e,&end);
  if (ok != READY) return rejected(k,t,ok);
  if (change) {
    keys = end;
    ok = roster(k,X(t,2),(unsigned)f[12],e,&end);
    if (ok != READY) return rejected(k,t,ok);
    ok = roster(k,X(t,3),(unsigned)f[10],e,&end);
    if (ok != READY) return rejected(k,t,ok);
  }
  encode(e->message+end,i);
  ok = signature(k,X(t,index+1),0,CHUNKS,e->signature);
  if (ok != READY) return rejected(k,t,ok);
  if (k->verifications >= VERIFY_LIMIT)
    return fail(k,"SLH_LIMIT","more than 256 signature checks");
  if (k->work > MAX_WORK - SLH_WORK)
    return fail(k,"CHECK_WORK","kernel work limit exceeded");
  k->work += SLH_WORK;
  k->verifications++;
  k->epoch_verifs++;
  k->verify_tainted = 1;
  size_t offset = keys+(SLH_KEY+1)*(size_t)i;
  return A(slh_verify(e,end+8,offset) ? YES : NO);
}

V protocol_step(K *k, V t) {
  int change = t->op == SLH_RECOVER;
  int index = change ? 4 : 2;
  uint64_t f[SLH_FRAME], i;
  int ok = words(k,X(t,0),SLH_FRAME,f);
  if (ok != READY) return rejected(k,t,ok);
  if (!valid_frame(f,change)) return A(NO);
  ok = word(k,X(t,index),&i);
  if (ok != READY) return rejected(k,t,ok);
  if (i >= f[change ? 12 : 4]) return A(NO);
  /* Reuse pooled scratch slots off the recursive checker stack. */
  SlhSlot *slot = acquire_slot(k);
  if (!slot) return fail(k,"CHECK_MEMORY","no room for protocol evidence");
  V out = protocol_eval(k,t,change,index,f,i,&slot->evidence);
  release_slot(k,slot);
  return out;
}
