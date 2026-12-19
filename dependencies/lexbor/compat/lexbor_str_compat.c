/*
 * Hokka compatibility layer for the vendored Lexbor encoding module.
 *
 * The label lookup in lexbor/core/shs.c calls three string helpers from
 * lexbor/core/str.c. Vendoring str.c pulls in mraw, mem, bst and the rest of
 * the core allocator, none of which the encoding module uses. These are the
 * three helpers shs.c needs, copied verbatim in behaviour from upstream
 * str.c (Apache-2.0, Copyright 2018-2020 Alexander Borisov), plus the ASCII
 * case tables from str_res.h. Nothing else from core is vendored.
 *
 * Leaf code only: no callbacks, no allocation [M:Y8].
 */
#include <stdbool.h>
#include <string.h>

#include "lexbor/core/base.h"
#include "lexbor/core/str_res.h"

bool
lexbor_str_data_nlocmp_right(const lxb_char_t *first, const lxb_char_t *sec,
                             size_t size)
{
    for (size_t i = 0; i < size; i++) {
        if (first[i] != lexbor_str_res_map_lowercase[sec[i]]) {
            return false;
        }
    }

    return true;
}

bool
lexbor_str_data_nupcmp_right(const lxb_char_t *first, const lxb_char_t *sec,
                             size_t size)
{
    for (size_t i = 0; i < size; i++) {
        if (first[i] != lexbor_str_res_map_uppercase[sec[i]]) {
            return false;
        }
    }

    return true;
}

bool
lexbor_str_data_ncmp(const lxb_char_t *first, const lxb_char_t *sec,
                     size_t size)
{
    return memcmp(first, sec, sizeof(lxb_char_t) * size) == 0;
}
