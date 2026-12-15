/* Compare DLL only. Prime the native thread's scratch stack immediately
   before ctypes calls the rebuild on the same thread. Volatile keeps the
   stores under /O2. The ABI may reuse part of this space for call setup. */
#include <stddef.h>

void dos_prime_stack(const unsigned char *pattern)
{
    volatile unsigned char scratch[65536];
    size_t i;
    for (i = 0; i < sizeof scratch; ++i)
        scratch[i] = pattern[i];
}
