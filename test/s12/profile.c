/* S12 host profile. The verifier must reconstruct every size. */
#include "ligero/ligero.h"
#include <stdio.h>

static int layouts(void) {
  Layout12 d = {0};
  if (ligero_layout(0,&d) || ligero_layout(MIN_ROWS-1,&d) ||
      ligero_layout(MIN_ROWS+1,&d) || ligero_layout(MAX_ROWS+1,&d) ||
      ligero_layout(UINT32_MAX,&d) || ligero_layout(MIN_ROWS,NULL)) return 0;
  for (unsigned rows = MIN_ROWS; rows <= MAX_ROWS; rows *= 2) {
    if (!ligero_layout(rows,&d) || !d.ell || !d.groups ||
        (uint64_t)d.ell*d.groups != rows || d.queries != 128 ||
        d.k <= d.ell+d.queries || d.height >= 31 ||
        d.columns != (1u << d.height) || d.columns < 2u*d.k-1 ||
        d.code != d.k || d.linear != d.k+d.ell-1 ||
        d.quadratic != 2u*d.k-1 ||
        d.opening != 4u*(4u*d.groups+3u)+32u*d.height ||
        d.bytes != 64u+4u*(d.code+d.linear+d.quadratic)+d.queries*d.opening ||
        d.bytes > MAX_PROOF) return 0;
    printf("%u rows %u groups %u columns %u bytes\n",
           rows,d.groups,d.columns,d.bytes);
  }
  return 1;
}

int main(void) {
  return layouts() ? 0 : 1;
}
