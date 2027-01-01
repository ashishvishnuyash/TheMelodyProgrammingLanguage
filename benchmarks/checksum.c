#include <stdio.h>

#ifdef USE_RUST
extern long long checksum(long long n);
#else
static long long checksum(long long n) {
    long long state = 17;
    for (long long i = 0; i < n; i++)
        state = (state * 48271 + i) % 2147483647;
    return state;
}
#endif

int main(void) {
    long long n;
    if (scanf("%lld", &n) != 1) return 1;
    printf("%lld\n", checksum(n));
    return 0;
}
