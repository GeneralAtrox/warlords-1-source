#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff.h"

/* Demo 1.02 IFF groups (segment 2fac): the file-level container, LIST and CAT groups, the chunk dispatchers
   the client's callbacks use, and the LBM loader that opens a picture file and runs the reader on it. The
   client's far callbacks (LIST +0, PROP +4, FORM +8, CAT +0Ch) are original code reached through pinned
   pointers. */

W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_open_stream, (int16_t handle, uint8_t *context, uint16_t client))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_next, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_close_context, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_open_child, (uint16_t parent, uint8_t *child))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_list_callback, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_prop_callback, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_form_callback, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_cat_callback, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_group, (uint16_t parent, uint16_t client))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_container, (int16_t handle, uint8_t *client))
W1C_CALLEE_HOOK(int16_t, w1c_demo_iff_close_file, (int16_t handle))
W1C_CALLEE_HOOK(int16_t, w1c_demo_iff_open_file, (const uint8_t *name, uint16_t mode))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_decode, (int16_t handle))

/* FORM, LIST or CAT through the client's callback; any other identifier is the result itself. */
static int32_t dispatch_group(int32_t id, uint8_t *context)
{
    if (id == W1_IFF_FORM) {
        return W1C_CALL(w1c_demo_iff_form_callback)(context);
    }
    if (id == W1_IFF_LIST) {
        return W1C_CALL(w1c_demo_iff_list_callback)(context);
    }
    if (id == W1_IFF_CAT) {
        return W1C_CALL(w1c_demo_iff_cat_callback)(context);
    }
    return id;
}

/* 2fac:31fc (185 bytes): opens the file-level context on its own stack, reads the first chunk and hands FORM,
   LIST or CAT to the client (`client` is a near pointer). A positive result becomes -4. */
int32_t w1_demo_read_iff_container(int16_t handle, uint16_t client)
{
    uint8_t context[W1_IFF_CONTEXT_BYTES] = {0};
    int32_t result = W1C_CALL(w1c_demo_iff_open_stream)(handle, context, client);

    w1_iff_put_word(context, W1_IFF_CLIENT, client);
    if (result == 0) {
        result = dispatch_group(W1C_CALL(w1c_demo_iff_next)(context), context);
    }
    W1C_CALL(w1c_demo_iff_close_context)(context);
    return result > 0 ? -4 : result;
}

/* 2fac:32b6 (331 bytes): reads the chunks of a LIST or CAT group (`parent`, a near pointer) through the
   callbacks of `client`; a LIST's children get `client` as theirs, a CAT's keep the parent's. PROP chunks are
   taken only before the first other chunk (else -9) and end the walk. A positive result becomes -9, the end of
   the group (-1) becomes 0. */
int32_t w1_demo_read_iff_group(uint16_t parent, uint16_t client)
{
    uint8_t child[W1_IFF_CONTEXT_BYTES] = {0};
    int16_t props = 1;
    int32_t result = W1C_CALL(w1c_demo_iff_open_child)(parent, child);

    if (result != 0) {
        return result;
    }
    if (w1_iff_long((const uint8_t *)w1_near_pointer(parent), W1_IFF_ID) == W1_IFF_CAT) {
        props = 0;
    } else {
        w1_iff_put_word(child, W1_IFF_CLIENT, client);
    }
    for (;;) {
        int32_t id = W1C_CALL(w1c_demo_iff_next)(child);

        if (id == W1_IFF_PROP) {
            result = props ? W1C_CALL(w1c_demo_iff_prop_callback)(child) : -9;
            break;
        }
        result = dispatch_group(id, child);
        if (w1_iff_long(child, W1_IFF_ID) != W1_IFF_PROP) {
            props = 0;
        }
        if (result != 0) {
            break;
        }
    }
    W1C_CALL(w1c_demo_iff_close_context)(child);
    if (result > 0) {
        result = -9;
    }
    return result == -1 ? 0 : result;
}

/* 2fac:3406 (18 bytes): the CAT callback: the group reader with no client of its own. */
int32_t w1_demo_read_iff_cat(uint16_t context)
{
    return W1C_CALL(w1c_demo_iff_group)(context, 0);
}

/* 2fac:3418 (62 bytes): the next chunk, refusing a PROP with -9 (stored as the identifier too). */
int32_t w1_demo_next_iff_chunk_refusing_prop(uint8_t *context)
{
    int32_t result = W1C_CALL(w1c_demo_iff_next)(context);

    if (result == W1_IFF_PROP) {
        result = -9;
        w1_iff_put_long(context, W1_IFF_ID, result);
    }
    return result;
}

/* 2fac:3456 (142 bytes): the next chunk handed to the context's client (PROP refused with -9); the result is
   stored as the identifier. */
int32_t w1_demo_dispatch_iff_chunk(uint8_t *context)
{
    int32_t result = W1C_CALL(w1c_demo_iff_next)(context);

    result = result == W1_IFF_PROP ? -9 : dispatch_group(result, context);
    w1_iff_put_long(context, W1_IFF_ID, result);
    return result;
}

/* 2fac:34e6 (104 bytes): the next chunk, which must be data: LIST, FORM, PROP or CAT give -9 (stored). */
int32_t w1_demo_next_iff_data_chunk(uint8_t *context)
{
    int32_t result = W1C_CALL(w1c_demo_iff_next)(context);

    if (result == W1_IFF_LIST || result == W1_IFF_FORM || result == W1_IFF_PROP || result == W1_IFF_CAT) {
        result = -9;
        w1_iff_put_long(context, W1_IFF_ID, result);
    }
    return result;
}

static void put_far_code(uint8_t *client, int at, uint16_t offset)
{
    w1_iff_put_word(client, at, offset);
    w1_iff_put_word(client, at + 2, 0x1facu); /* code segment 2fac in the load image */
}

/* 2fac:289e (107 bytes): the LBM client (4Ah bytes on the stack): LIST and PROP ignored (2fac:31f6 returns 0),
   FORM read as ILBM (2fac:2674), CAT through 2fac:3406; runs the container reader and closes the handle. */
int32_t w1_demo_decode_lbm_stream(int16_t handle)
{
    uint8_t client[0x4a] = {0};
    int32_t result;

    put_far_code(client, 0x0, 0x31f6u);
    put_far_code(client, 0x4, 0x31f6u);
    put_far_code(client, 0x8, 0x2674u);
    put_far_code(client, 0xc, 0x3406u);
    result = W1C_CALL(w1c_demo_iff_container)(handle, client);
    W1C_CALL(w1c_demo_iff_close_file)(handle);
    return result;
}

/* 2fac:290a (84 bytes): stores the picture (ds:9b66), opens `name` (O_BINARY), decodes it and closes the
   handle again. 0 when the ILBM reader finished (-2), FFF7h otherwise. */
int16_t w1_demo_load_lbm_picture(uint8_t *current_picture, uint16_t picture, const uint8_t *name)
{
    int16_t handle;
    int32_t result;

    w1_iff_put_word(current_picture, 0, picture);
    handle = W1C_CALL(w1c_demo_iff_open_file)(name, 0x8000u);
    if (handle == 0) {
        return (int16_t)0xfff7;
    }
    result = W1C_CALL(w1c_demo_iff_decode)(handle);
    W1C_CALL(w1c_demo_iff_close_file)(handle);
    return result == -2 ? 0 : (int16_t)0xfff7;
}
