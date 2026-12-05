#ifndef WARLORDS1_BLOCK_HOOKS_H
#define WARLORDS1_BLOCK_HOOKS_H
#include <stdint.h>

/* Block-form rebuilds of retail 2.10 functions: C that takes the original's globals as blocks with the
   original byte layout (a pointer to the DGROUP bytes), checked by tools/check_function.py against the
   original code. tools/check_hooks.py is the checker's side of the callee convention below.

   Original callees. A rebuilt function may call a callee before that callee has block-form C.
   W1C_CALLEE declares the callee's block-form entry with the original's own arguments (16-bit words, and
   near or far pointers as C pointers into blocks); the callee reaches its globals itself. W1C_CALL(name)
   calls it. In game builds that is a direct call to the block-form C function `name`, which the callee's
   rebuild provides. In the compare DLL (W1C_COMPARE) the call goes through a hook the checker points at the
   original code in Unicorn, on the same block memory, so both sides see the same callee behaviour.
   W1C_CALLEE_HOOK defines that hook: once per callee in the whole library, next to its first caller. */

#ifdef W1C_COMPARE
#define W1C_CALLEE(ret, name, params) extern ret (*name##_original) params
#define W1C_CALLEE_HOOK(ret, name, params) \
    ret (*name##_original) params; \
    void name##_hook(ret (*fn) params) { name##_original = fn; }
#define W1C_CALL(name) (*name##_original)
#else
#define W1C_CALLEE(ret, name, params) ret name params
#define W1C_CALLEE_HOOK(ret, name, params) extern ret name params;
#define W1C_CALL(name) name
#endif

/* The Microsoft C run-time's near heap, run as original code against the spec's `dosmem` model
   (tools/check_memory.py): malloc (39e5:1d1c) returns a near offset, 0 when the heap cannot grow; reach its
   bytes with w1_near_pointer (block_io.h). blocks/mem_checked.c defines the hook; free (39e5:1d0a) is
   w1c_free_near_heap_block (city_lists.c). */
W1C_CALLEE(uint16_t, w1c_ms_nmalloc, (uint16_t size));
W1C_CALLEE(void, w1c_free_near_heap_block, (uint16_t block));

#endif
