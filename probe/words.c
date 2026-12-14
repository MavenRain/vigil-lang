/* Measure the TinyCC host. These are host widths, not guest Nat bounds. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

int main(void) {
    volatile uint64_t one = UINT64_C(1);
    volatile unsigned shift = 63;
    volatile uint64_t high = one << shift;
    volatile uint64_t a = UINT64_C(4294967295);
    volatile uint64_t b = UINT64_C(4294967297);
    volatile uint64_t product = a * b;
    if (printf("CHAR_BIT=%d bytes: int=%zu long=%zu long_long=%zu "
               "size_t=%zu pointer=%zu uint32_t=%zu uint64_t=%zu\n",
               CHAR_BIT, sizeof(int), sizeof(long), sizeof(long long),
               sizeof(size_t), sizeof(void *), sizeof(uint32_t),
               sizeof(uint64_t)) < 0)
        return 1;
    if (a == 0 || b == 0 || product != UINT64_MAX ||
        product / a != b || product % b != 0 ||
        (high >> shift) != 1 || high + (high - 1) != UINT64_MAX ||
        product + UINT64_C(1) != 0)
        return 2;
    if (printf("product=%llu divide, remainder, shifts, add, unsigned wrap ok\n",
               (unsigned long long)product) < 0 || fflush(stdout) != 0)
        return 1;
    return 0;
}
