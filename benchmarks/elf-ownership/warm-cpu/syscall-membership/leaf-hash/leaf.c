#include <caml/mlvalues.h>
#include <caml/hash.h>
#include <stdint.h>

extern value __real_caml_hash(value, value, value, value);
extern value caml_string_hash(value, value);

/* Leaf values finish on the first iteration of OCaml's breadth-first hash.
 * Keep the runtime's tagged integer mixing and seeded string implementation. */
value __wrap_caml_hash(value count, value limit, value seed, value obj)
{
    if (Long_val(count) > 0) {
        if (Is_long(obj)) {
            uint32_t h = caml_hash_mix_intnat((uint32_t)Long_val(seed), obj);
            h ^= h >> 16;
            h *= UINT32_C(0x85ebca6b);
            h ^= h >> 13;
            h *= UINT32_C(0xc2b2ae35);
            h ^= h >> 16;
            return Val_long(h & UINT32_C(0x3fffffff));
        }
        if (Tag_val(obj) == String_tag)
            return caml_string_hash(seed, obj);
    }
    return __real_caml_hash(count, limit, seed, obj);
}
