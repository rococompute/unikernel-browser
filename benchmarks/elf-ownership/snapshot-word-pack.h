#include <arm_neon.h>
#include <stdint.h>
#include <string.h>

enum { page_words = 512, page_bytes = 4096 };
/* Keep the low 30 bits literally and use the remaining two bits as an
 * index into the page's dictionary of 34-bit prefixes. */
struct prefixes {
    uint64_t tag[4];
};

static unsigned collect(const uint64_t *words, struct prefixes *dict) {
    unsigned used = 0;
    for (unsigned i = 0; i < 32; i++) {
        uint64_t tag = words[i * 16] >> 30;
        unsigned j = 0;
        while (j < used && dict->tag[j] != tag) j++;
        if (j == used) {
            if (used == 4) return 0;
            dict->tag[used++] = tag;
        }
    }
    uint64_t last = dict->tag[used-1];
    while (used < 4) dict->tag[used++] = last;
    return 1;
}

static size_t pack(const uint64_t *words, uint8_t *dest) {
    struct prefixes dict;
    if (collect(words, &dict)) {
        uint64x2_t all = vdupq_n_u64(UINT64_MAX);
        for (unsigned i = 0; i < page_words; i += 2) {
            uint64x2_t pair = vld1q_u64(words+i);
            uint64x2_t top = vshrq_n_u64(pair, 30);
            uint64x2_t a = vceqq_u64(top, vdupq_n_u64(dict.tag[0]));
            uint64x2_t b = vceqq_u64(top, vdupq_n_u64(dict.tag[1]));
            uint64x2_t c = vceqq_u64(top, vdupq_n_u64(dict.tag[2]));
            uint64x2_t d = vceqq_u64(top, vdupq_n_u64(dict.tag[3]));
            all = vandq_u64(all, vorrq_u64(vorrq_u64(a,b), vorrq_u64(c,d)));
            uint64x2_t bits = vorrq_u64(vandq_u64(vorrq_u64(b,d),vdupq_n_u64(1ULL<<30)),
                                        vandq_u64(vorrq_u64(c,d),vdupq_n_u64(1ULL<<31)));
            uint32x2_t codes = vmovn_u64(vorrq_u64(bits, vandq_u64(pair,vdupq_n_u64(0x3fffffff))));
            memcpy(dest + sizeof(dict) + i*sizeof(uint32_t), &codes, sizeof(codes));
        }
        if (vgetq_lane_u64(all,0) && vgetq_lane_u64(all,1)) {
            memcpy(dest,&dict,sizeof(dict));
            return sizeof(dict)+page_words*sizeof(uint32_t);
        }
    }
    memcpy(dest,words,page_bytes);
    return page_bytes;
}

static void unpack(uint64_t *words, const uint8_t *src, size_t size) {
    if (size == page_bytes) {
        memcpy(words,src,page_bytes);
        return;
    }
    struct prefixes dict;
    memcpy(&dict,src,sizeof(dict));
    for (unsigned i = 0; i < page_words; i++) {
        uint32_t code;
        memcpy(&code, src+sizeof(dict)+i*sizeof(code),sizeof(code));
        words[i] = dict.tag[code >> 30] << 30 | (code & 0x3fffffff);
    }
}
