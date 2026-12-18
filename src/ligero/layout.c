#include "ligero/internal.h"

int ligero_layout(unsigned rows, Layout12 *d) {
  if (!d || rows < MIN_ROWS || rows > MAX_ROWS || (rows & (rows-1)) ||
      rows % ELL12 || K12 <= ELL12+T12 || N12 < P12 ||
      (PRIME-1) % N12 || N12 % ELL12) return 0;
  unsigned groups = rows/ELL12;
  unsigned opening = 4*(3+4*groups)+32*HEIGHT12;
  if (FIRST12 > MAX_PROOF || opening > (MAX_PROOF-FIRST12)/T12) return 0;
  Layout12 valid = {ELL12,groups,K12,N12,T12,HEIGHT12,K12,Q12,P12,
                    opening,FIRST12+T12*opening};
  *d = valid;
  return 1;
}
