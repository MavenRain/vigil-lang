/* Only the S3 store frames data with these lengths and test domains. */
#include "store/internal.h"

void digest_field(Digest *d, const void *data, size_t n) {
  unsigned char length[8];
  for (unsigned i=0;i<8;i++) length[i] = (unsigned char)((uint64_t)n >> (56-8*i));
  sha256_write(d,length,sizeof length);
  sha256_write(d,data,n);
}

void digest_text(Digest *d, const char *s) {
  digest_field(d,s,strlen(s));
}

void digest_init(Digest *d, const char *domain) {
  sha256_start(d);
  digest_text(d,domain);
}

void digest_finish(Digest *d, char out[KEY_SIZE]) {
  static const char hex[] = "0123456789abcdef";
  unsigned char bytes[32];
  sha256_end(d,bytes);
  memcpy(out,"t3-",3);
  for (unsigned i=0;i<32;i++) {
    out[3+2*i] = hex[bytes[i] >> 4];
    out[4+2*i] = hex[bytes[i] & 15];
  }
  out[67] = 0;
}
