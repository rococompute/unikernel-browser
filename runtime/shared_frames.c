/* Immutable fork images live in the existing guest frame pool. A table root
 * pins its image until exec/exit destroys that root, including failed forks.
 * Never lend a parent's writable physical frame directly to a child. */
#define SNAP_BUCKETS (1u << 17)
#define SNAP_BATCH 256

struct snap_slab {
    struct snap_slab *next;
    uintptr_t base;
    unsigned used;
    uint64_t occupied[8];
    struct snap_page *pages[512];
};
struct snap_page {
    struct snap_page *next;
    struct snap_slab *slab;
    uintptr_t disk_key;
    uint64_t hash;
    unsigned index, refs, bucket;
};
struct snap_batch {
    struct snap_batch *next;
    unsigned count;
    struct snap_page *pages[SNAP_BATCH];
};
/* The PIE loader defers at most one R and one RX load segment. */
struct deferred_segment {
    uintptr_t start, stop;
    int all_recorded;
};

struct snap_root {
    struct snap_root *next;
    uintptr_t root;
    struct snap_batch *holds;
    /* Sparse bands of 512 pages preserve the initial backing on CoW faults.
     * The holds above own the frames; the index has the same root lifetime. */
    uintptr_t **low;
    size_t low_count;
    struct deferred_segment deferred[2];
    unsigned deferred_count;
};
static struct snap_page *snap_table[SNAP_BUCKETS];
/* Crowded sample buckets fall back to full-page hashes. */
static struct snap_page *snap_full_table[SNAP_BUCKETS];
static unsigned char snap_full_bucket[SNAP_BUCKETS];
static struct snap_slab *snap_slabs;
static struct snap_slab **snap_by_chunk;
static struct snap_root *snap_roots, *snap_cache, *snap_previous;
static uintptr_t snap_zero;

/* Weak entries only. Releasing the last root hold also removes the entry. */
#define DISK_CACHE_SIZE (1u << 15)
static struct snap_page *disk_cache[DISK_CACHE_SIZE];

static size_t disk_bucket(uintptr_t key)
{
    return (key >> 12) % DISK_CACHE_SIZE;
}

static void forget_disk_page(struct snap_page *p)
{
    if (p->disk_key) {
        struct snap_page **slot = &disk_cache[disk_bucket(p->disk_key)];
        if (*slot == p) *slot = NULL;
        p->disk_key = 0;
    }
}

static uintptr_t snap_address(const struct snap_page *p)
{
    return p->slab->base + 4096UL * p->index;
}

/* Both inputs are aligned to a 64-bit word. Compare a cache line at a time so equal pages
 * do not pay a branch for every byte in the freestanding libc memcmp. */
static int snap_equal(const uint64_t *a, const uint64_t *b)
{
    for (size_t i = 0; i < 512; i += 8) {
        uint64_t different = 0;
        for (size_t j = 0; j < 8; ++j)
            different |= a[i + j] ^ b[i + j];
        if (different) return 0;
    }
    return 1;
}

static uint64_t snap_hash(const uint64_t *data);

static int snapshot_is_zero(const uint64_t *data)
{
    unsigned count = 4096 / 64, bits;
    __asm__ volatile (
        "movi v0.16b, #0\n movi v1.16b, #0\n"
        "movi v2.16b, #0\n movi v3.16b, #0\n"
        "1: ldp q4, q5, [%[data]], #32\n ldp q6, q7, [%[data]], #32\n"
        "orr v0.16b, v0.16b, v4.16b\n orr v1.16b, v1.16b, v5.16b\n"
        "orr v2.16b, v2.16b, v6.16b\n orr v3.16b, v3.16b, v7.16b\n"
        "subs %w[n], %w[n], #1\n b.ne 1b\n"
        "orr v0.16b, v0.16b, v1.16b\n orr v2.16b, v2.16b, v3.16b\n"
        "orr v0.16b, v0.16b, v2.16b\n umaxv b0, v0.16b\n umov %w[result], v0.b[0]"
        : [data]"+&r"(data), [n]"+&r"(count), [result]"=r"(bits)
        : : "v0","v1","v2","v3","v4","v5","v6","v7","cc","memory");
    return bits == 0;
}

static uint64_t snap_sample(const uint64_t *data)
{
    uint64_t hash = 0;
    /* Eight words, evenly spaced from the first to the last. */
    for (size_t i = 0; i < 512; i += 73)
        hash = (hash ^ data[i]) * UINT64_C(1099511628211);
    return hash ^ (hash >> 32);
}

/* Only EL0 executes snapshot frames. Consecutive copies can share the
 * cache barriers as long as all pending bytes are synchronized at entry. */
static uintptr_t pending_code_start, pending_code_end;

static void sync_snapshot_code(void)
{
    uintptr_t start = pending_code_start, end = pending_code_end;
    if (!end) return;

    /* Only this vCPU can execute the new snapshots. For large contiguous
     * copies, invalidate its instruction cache once. Small ranges retain
     * the compiler's line-by-line synchronization. */
    if (end - start < 128 * 1024) {
        __builtin___clear_cache((char *)start, (char *)end);
    } else {
        uint64_t ctr;
        __asm__ volatile ("mrs %0, ctr_el0" : "=r"(ctr));
        /* CTR_EL0.IDC and DIC describe which cache operations the hardware
         * requires for data written as instructions. Keep the barrier between
         * cleaning data to the point of unification and invalidating code. */
        if (!(ctr & (UINT64_C(1) << 28))) {
            uintptr_t line = 4UL << ((ctr >> 16) & 15);
            for (uintptr_t p = start & ~(line - 1); p < end; p += line)
                __asm__ volatile ("dc cvau, %0" :: "r"(p) : "memory");
        }
        __asm__ volatile ("dsb ish" ::: "memory");
        if (!(ctr & (UINT64_C(1) << 29)))
            __asm__ volatile ("ic iallu\n dsb ish" ::: "memory");
        __asm__ volatile ("isb" ::: "memory");
    }
    pending_code_end = 0;
}

static void record_snapshot_code(uintptr_t frame)
{
    if (frame != pending_code_end) {
        sync_snapshot_code();
        pending_code_start = frame;
    }
    pending_code_end = frame + 4096;
}

static struct snap_page *snap_intern(const uint64_t *data, uint64_t sample)
{
    unsigned bucket = sample % SNAP_BUCKETS;
    uint64_t hash = sample;
    struct snap_page **head = &snap_table[bucket];
    unsigned probes = 0;
    if (snap_full_bucket[bucket]) {
        hash = snap_hash(data);
        head = &snap_full_table[hash % SNAP_BUCKETS];
    }
    for (struct snap_page *p = *head; p; p = p->next) {
        if (p->hash == hash && snap_equal((const uint64_t *)snap_address(p), data))
            return p;
        ++probes;
    }
    if (!snap_full_bucket[bucket] && probes >= 6) {
        snap_full_bucket[bucket] = 1;
        while (*head) {
            struct snap_page *p = *head;
            *head = p->next;
            p->hash = snap_hash((const uint64_t *)snap_address(p));
            struct snap_page **dest = &snap_full_table[p->hash % SNAP_BUCKETS];
            p->next = *dest;
            *dest = p;
        }
        hash = snap_hash(data);
        head = &snap_full_table[hash % SNAP_BUCKETS];
    }

    struct snap_page *p = malloc(sizeof(*p));
    if (!p) return NULL;
    struct snap_slab *s = snap_slabs;
    while (s && s->used == 512) s = s->next;
    if (!s) {
        if (!snap_by_chunk) {
            snap_by_chunk = calloc((frame_end - frame_begin) / FRAME_CHUNK, sizeof(*snap_by_chunk));
            if (!snap_by_chunk) { free(p); return NULL; }
        }
        s = calloc(1, sizeof(*s));
        if (!s) { free(p); return NULL; }
        s->base = claim_frame_chunk();
        if (!s->base) { free(s); free(p); return NULL; }
        snap_by_chunk[(s->base - frame_begin) / FRAME_CHUNK] = s;
        s->next = snap_slabs;
        snap_slabs = s;
    }
    unsigned word = 0;
    while (s->occupied[word] == UINT64_MAX) ++word;
    unsigned bit = __builtin_ctzll(~s->occupied[word]);
    s->occupied[word] |= UINT64_C(1) << bit;
    ++s->used;
    *p = (struct snap_page){.slab=s, .index=64*word+bit, .hash=hash, .bucket=bucket, .next=*head};
    s->pages[p->index] = p;
    memcpy((void *)snap_address(p), data, 4096);
    record_snapshot_code(snap_address(p));
    *head = p;
    return p;
}

static struct snap_root *snap_root_for(uintptr_t root, int create)
{
    if (snap_cache && snap_cache->root == root) return snap_cache;
    if (snap_previous && snap_previous->root == root) return snap_previous;
    struct snap_root *r = snap_roots;
    while (r && r->root != root) r = r->next;
    if (!r && create) {
        r = calloc(1, sizeof(*r));
        if (!r) return NULL;
        r->root = root;
        r->next = snap_roots;
        snap_roots = r;
    }
    if (r) { snap_previous = snap_cache; snap_cache = r; }
    return r;
}

static size_t low_bands(void)
{
    return (lx_hi - lx_lo + FRAME_CHUNK - 1) / FRAME_CHUNK;
}

static uintptr_t *low_slot(uintptr_t root, uintptr_t page, int create)
{
    if (page < lx_lo || page >= lx_hi) return NULL;
    struct snap_root *r = snap_root_for(root, create);
    if (!r) return NULL;
    if (!r->low && create) r->low = calloc(low_bands(), sizeof(*r->low));
    if (!r->low) return NULL;
    size_t n = (page - lx_lo) / 4096;
    uintptr_t **band = &r->low[n / 512];
    if (!*band && create) *band = calloc(512, sizeof(**band));
    return *band ? &(*band)[n % 512] : NULL;
}

static uintptr_t materialize_disk_page(uintptr_t root, uintptr_t page, uintptr_t *record);

value browser_low_snapshot(value root, value address)
{
    uintptr_t *slot = low_slot(Long_val(root), Long_val(address), 0);
    if (slot && (*slot & 1)) {
        uintptr_t frame = materialize_disk_page(Long_val(root), Long_val(address), slot);
        if (!frame) caml_raise_constant(*caml_named_value("lx_fault"));
        return Val_long(frame);
    }
    return Val_long(slot ? *slot : 0);
}

value browser_low_count(value root)
{
    struct snap_root *r = snap_root_for(Long_val(root), 0);
    return Val_long(r ? r->low_count : 0);
}

/* A populated low slot keeps nonzero backing metadata until its root is
 * released. The mutable PTE can still change independently. */
static uintptr_t recorded_stop(const struct snap_root *root, uintptr_t page)
{
    if (!root) return page;
    for (unsigned i = 0; i < root->deferred_count; ++i) {
        const struct deferred_segment *s = &root->deferred[i];
        if (s->all_recorded && page >= s->start && page < s->stop)
            return s->stop;
    }
    return page;
}

/* Enumerate populated runs without constructing one managed object per page. */
value browser_low_run(value root, value cursor)
{
    struct snap_root *r = snap_root_for(Long_val(root), 0);
    uintptr_t start = Long_val(cursor);
    if (!r || !r->low || start < lx_lo) return Val_int(0);
    while (start < lx_hi) {
        size_t n = (start - lx_lo) / 4096;
        uintptr_t *band = r->low[n / 512];
        if (!band) { start += (512 - n % 512) * 4096; continue; }
        if (!band[n % 512]) { start += 4096; continue; }
        uintptr_t stop = recorded_stop(r, start);
        if (stop == start) {
            size_t i = n % 512 + 1;
            while (i < 512 && band[i]) ++i;
            stop = start + (i - n % 512) * 4096;
        }
        value pair = caml_alloc_tuple(2);
        Store_field(pair, 0, Val_long(start));
        Store_field(pair, 1, Val_long(stop - start));
        return caml_alloc_some(pair);
    }
    return Val_int(0);
}

static struct snap_batch *snap_hold_space(uintptr_t root)
{
    struct snap_root *r = snap_root_for(root, 1);
    if (!r) return NULL;
    if (!r->holds || r->holds->count == SNAP_BATCH) {
        struct snap_batch *b = calloc(1, sizeof(*b));
        if (!b) return NULL;
        b->next = r->holds;
        r->holds = b;
    }
    return r->holds;
}

static void browser_drop_snapshot(uintptr_t root)
{
    struct snap_root **entry = &snap_roots;
    while (*entry && (*entry)->root != root) entry = &(*entry)->next;
    if (!*entry) return;
    struct snap_root *r = *entry;
    *entry = r->next;
    while (r->holds) {
        struct snap_batch *b = r->holds;
        r->holds = b->next;
        for (unsigned i = 0; i < b->count; ++i) {
            struct snap_page *p = b->pages[i];
            if (--p->refs) continue;
            struct snap_page **link = snap_full_bucket[p->bucket] ?
                &snap_full_table[p->hash % SNAP_BUCKETS] : &snap_table[p->bucket];
            while (*link != p) link = &(*link)->next;
            *link = p->next;
            p->slab->occupied[p->index / 64] &= ~(UINT64_C(1) << (p->index % 64));
            p->slab->pages[p->index] = NULL;
            --p->slab->used;
            forget_disk_page(p);
            free(p);
        }
        free(b);
    }
    if (r->low) {
        for (size_t i = 0; i < low_bands(); ++i) free(r->low[i]);
        free(r->low);
    }
    if (snap_cache == r) snap_cache = NULL;
    if (snap_previous == r) snap_previous = NULL;
    free(r);
    struct snap_slab **link = &snap_slabs;
    while (*link) {
        struct snap_slab *s = *link;
        if (s->used) { link = &s->next; continue; }
        *link = s->next;
        snap_by_chunk[(s->base - frame_begin) / FRAME_CHUNK] = NULL;
        browser_frame_release(Val_long(s->base), Val_long(FRAME_CHUNK));
        free(s);
    }
}

static uint64_t snap_hash(const uint64_t *data)
{
    /* Independent lanes let the CPU overlap the four multiply chains.
     * The hash selects candidates only; snap_equal verifies the contents. */
    uint64_t lanes[4] = {0};
    for (size_t i = 0; i < 512; i += 4) {
        for (size_t j = 0; j < 4; ++j) {
            lanes[j] = (lanes[j] ^ data[i + j]) * UINT64_C(1099511628211);
        }
    }
    uint64_t hash = lanes[0];
    for (size_t j = 1; j < 4; ++j)
        hash = (hash ^ lanes[j]) * UINT64_C(1099511628211);
    return hash ^ (hash >> 32);
}

#include "hvt_abi.h"
#define FILE_PAGE (UINT64_C(1) << 56)
/* The root archive stays immutable while the guest runs. An odd snapshot
 * entry encodes a byte offset into that archive until the page is touched. */
static struct solo5_block_info disk_info;
static solo5_handle_t disk_handle;
static uint8_t *disk_buffer;
static size_t disk_window;

static int open_snapshot_disk(void)
{
    if (disk_buffer) return 1;
    if (solo5_block_acquire("rootfs", &disk_handle, &disk_info) != SOLO5_R_OK)
        return 0;
    size_t sector = disk_info.block_size;
    if (!sector || sector > (2UL << 20) || sector % sizeof(uint64_t)) return 0;
    /* The archive can place an executable page across a sector boundary. */
    disk_window = ((4096 + sector - 1) / sector + 1) * sector;
    disk_buffer = malloc(disk_window);
    return disk_buffer != NULL;
}

/* HVT v2 extensions are append-only. Support building with older Solo5
 * headers, and inspect the extension only when the tender advertises it. */
#ifndef HVT_FEATURE_BLOCK_VIEW
#define HVT_FEATURE_BLOCK_VIEW (1U << 4)
struct browser_boot_view {
    struct hvt_boot_info boot;
    uint64_t block_view_handle, block_view_gpa, block_view_size;
};
#else
#define browser_boot_view hvt_boot_info
#endif

/* Standalone browser builds can still use the v2 headers installed before
 * extent support. Never issue the hypercall to a tender missing the feature. */
#ifndef HVT_FEATURE_BLOCK_EXTENTS
#define HVT_FEATURE_BLOCK_EXTENTS (1U << 5)
#define HVT_HYPERCALL_BLOCK_EXTENT 11
#define HVT_BLOCK_EXTENT_SIZE 65536u
struct hvt_hc_block_extent { uint64_t handle, offset, gpa; };
#endif

static int has_archive_extents(void)
{
    const struct hvt_boot_info *boot = (const void *)HVT_AARCH64_BOOT_INFO;
    const struct browser_boot_view *view = (const void *)boot;
    return (boot->host_features & HVT_FEATURE_BLOCK_EXTENTS) &&
        disk_buffer && disk_handle == view->block_view_handle;
}

value browser_root_has_extents(value unit)
{
    (void)unit;
    return Val_bool(open_snapshot_disk() && has_archive_extents());
}

/* Direct slots are immutable. A cache collision just repeats the lookup. */
static const uint8_t *file_extent(uintptr_t offset)
{
    if (!has_archive_extents() || offset % 4096 ||
        offset > disk_info.capacity || disk_info.capacity - offset < 4096)
        return NULL;
    static struct { uintptr_t offset, gpa; } cache[1024];
    uintptr_t base = offset & ~(uintptr_t)(HVT_BLOCK_EXTENT_SIZE - 1);
    size_t i = (base / HVT_BLOCK_EXTENT_SIZE) % 1024;
    if (cache[i].offset != base || !cache[i].gpa) {
        volatile struct hvt_hc_block_extent req = { .handle = disk_handle, .offset = base };
        hvt_do_hypercall(HVT_HYPERCALL_BLOCK_EXTENT, &req);
        if (!req.gpa) return NULL;
        cache[i].offset = base;
        cache[i].gpa = req.gpa;
    }
    return (const uint8_t *)(cache[i].gpa + offset - base);
}

static const uint8_t *archive_bytes(uint64_t handle, uint64_t offset, size_t size)
{
    const struct hvt_boot_info *boot = (const void *)HVT_AARCH64_BOOT_INFO;
    if (!(boot->host_features & HVT_FEATURE_BLOCK_VIEW)) return NULL;
    const struct browser_boot_view *view = (const void *)boot;
    if (handle != view->block_view_handle || offset > view->block_view_size ||
        size > view->block_view_size - offset) return NULL;
    return (const uint8_t *)(uintptr_t)view->block_view_gpa + offset;
}

/* A recorded file offset is a hint. Address reuse and guest writes require
 * comparing the current bytes with the archive before lending a page. Each
 * 2 MiB band is allocated on first read and uses zero for an unknown origin. */
#define ORIGIN_BAND_PAGES 512
static uintptr_t **origin_bands;

static uintptr_t *origin_slot(uintptr_t page, int create)
{
    size_t index = (page - lx_lo) / 4096;
    if (!origin_bands && create) {
        size_t pages = (lx_hi - lx_lo) / 4096;
        size_t bands = (pages + ORIGIN_BAND_PAGES - 1) / ORIGIN_BAND_PAGES;
        origin_bands = calloc(bands, sizeof(*origin_bands));
    }
    if (!origin_bands) return NULL;
    uintptr_t **band = &origin_bands[index / ORIGIN_BAND_PAGES];
    if (!*band && create)
        *band = calloc(ORIGIN_BAND_PAGES, sizeof(**band));
    return *band ? &(*band)[index % ORIGIN_BAND_PAGES] : NULL;
}

value browser_remember_read(value address, value file_offset, value length)
{
    uintptr_t start = Long_val(address), size = Long_val(length);
    uintptr_t offset = Long_val(file_offset);
    if (start < lx_lo || start >= lx_hi || size > lx_hi - start ||
        ((offset - start) & 7)) return Val_unit;
    for (uintptr_t page = (start + 4095) & ~(uintptr_t)4095;
         page + 4096 <= start + size; page += 4096) {
        uintptr_t *slot = origin_slot(page, 1);
        if (!slot) break;
        *slot = offset + (page - start) + 1;
    }
    return Val_unit;
}

/* The caller retains the view only as a source of reads. */
value browser_root_view(value size)
{
    solo5_handle_t handle;
    struct solo5_block_info info;
    if (Long_val(size) <= 0 ||
        solo5_block_acquire("rootfs", &handle, &info) != SOLO5_R_OK ||
        info.capacity != (uint64_t)Long_val(size)) return Val_int(0);
    const uint8_t *view = archive_bytes(handle, 0, info.capacity);
    if (!view) return Val_int(0);
    return caml_alloc_some(caml_ba_alloc_dims(CAML_BA_UINT8 | CAML_BA_C_LAYOUT | CAML_BA_EXTERNAL,
                                              1, (void *)view, (intnat)info.capacity));
}

int browser_read_archive(uint64_t handle, uint64_t offset, void *dest, size_t len)
{
    const uint8_t *src = archive_bytes(handle, offset, len);
    if (!src) return 0;
    memcpy(dest, src, len);
    return 1;
}

static const uint64_t *disk_page_bytes(uintptr_t offset)
{
    const uint8_t *view = archive_bytes(disk_handle, offset, 4096);
    if (view) return (const uint64_t *)view;
    static uintptr_t cached;
    static size_t valid;
    if (offset > disk_info.capacity || disk_info.capacity - offset < 4096)
        return NULL;
    if (offset < cached || offset - cached > valid || valid - (offset - cached) < 4096) {
        cached = offset - offset % disk_info.block_size;
        valid = 0;
        size_t length = disk_window;
        if (length > disk_info.capacity - cached) length = disk_info.capacity - cached;
        /* The final window can be shorter at the end of the archive. */
        if (length < offset - cached + 4096) return NULL;
        volatile struct hvt_hc_block_read rd = {
            .handle = disk_handle, .offset = cached, .len = length, .data = disk_buffer
        };
        hvt_do_hypercall(HVT_HYPERCALL_BLOCK_READ, &rd);
        if (rd.ret != SOLO5_R_OK || rd.len != length) return NULL;
        valid = length;
    }
    return (const uint64_t *)(disk_buffer + (offset - cached));
}

/* A stable scratch buffer for synchronous VFS reads. Snapshot faults use
 * their own buffer and cannot invalidate this slice during guest translation. */
#define ROOT_CHUNK 65536u
static uint8_t *root_chunk;
static uint64_t root_chunk_start;
static size_t root_chunk_length;

value browser_root_chunk(value offset_value)
{
    uintptr_t offset = Long_val(offset_value);
    if (!has_archive_extents() ||
        disk_info.block_size > ROOT_CHUNK || ROOT_CHUNK % disk_info.block_size ||
        offset >= disk_info.capacity)
        return Val_int(0);
    uint64_t start = offset & ~(uint64_t)(ROOT_CHUNK - 1);
    if (!root_chunk) root_chunk = malloc(ROOT_CHUNK);
    if (!root_chunk) return Val_int(0);
    if (!root_chunk_length || start != root_chunk_start) {
        size_t n = disk_info.capacity - start;
        if (n > ROOT_CHUNK) n = ROOT_CHUNK;
        root_chunk_length = 0;
        volatile struct hvt_hc_block_read rd = {
            .handle = disk_handle, .offset = start, .len = n, .data = root_chunk
        };
        hvt_do_hypercall(HVT_HYPERCALL_BLOCK_READ, &rd);
        if (rd.ret != SOLO5_R_OK || rd.len != n) return Val_int(0);
        root_chunk_start = start;
        root_chunk_length = n;
    }
    size_t skip = offset - start;
    return caml_alloc_some(caml_ba_alloc_dims(CAML_BA_UINT8 | CAML_BA_C_LAYOUT |
        CAML_BA_EXTERNAL, 1, root_chunk + skip, (intnat)(root_chunk_length - skip)));
}

static uintptr_t materialize_disk_page(uintptr_t root, uintptr_t page, uintptr_t *record)
{
    uintptr_t offset = *record >> 1;
    uintptr_t key = offset | 1;
    struct snap_batch *holds = snap_hold_space(root);
    if (!holds) return 0;
    struct snap_page **cached = &disk_cache[disk_bucket(key)];
    struct snap_page *p = *cached;
    if (!p || p->disk_key != key) {
        const uint64_t *bytes = disk_page_bytes(offset);
        if (!bytes) return 0;
        p = snap_intern(bytes, snap_sample(bytes));
        if (!p) return 0;
        forget_disk_page(p);
        *cached = p;
        p->disk_key = key;
    }
    ++p->refs;
    holds->pages[holds->count++] = p;
    uintptr_t frame = snap_address(p);
    *record = frame;
    uint64_t *slot = pgt_slot((uint64_t *)root, page, 0);
    if (slot && (*slot & FILE_PAGE))
        *slot = (*slot & ~(PG_ADDR_MASK | FILE_PAGE)) | frame | PG_PAGE;
    return frame;
}

/* PTE leaves and the low snapshot index have independent 512-page bands. */
static size_t leaf_run(uintptr_t page, uintptr_t stop)
{
    size_t count = (stop - page) / 4096;
    size_t leaves = 512 - ((page >> 12) & 511);
    size_t records = 512 - (((page - lx_lo) >> 12) & 511);
    if (count > leaves) count = leaves;
    return count < records ? count : records;
}

/* Register the full pages of an executable's disk-backed PT_LOAD. */
value browser_exec_disk(value vroot, value vstart, value vstop, value voffset, value deferred)
{
    uintptr_t root = Long_val(vroot), first = Long_val(vstart), stop = Long_val(vstop);
    uintptr_t offset = Long_val(voffset);
    if (!root || first < lx_lo || stop > lx_hi || first >= stop ||
        ((first | stop) & 4095) || (offset & 7) || offset > UINTPTR_MAX / 2 ||
        stop - first > UINTPTR_MAX / 2 - offset || !open_snapshot_disk() ||
        offset > disk_info.capacity || stop - first > disk_info.capacity - offset)
        return Val_false;

    /* Reserve everything before changing any leaf. A failed registration
     * lets the loader use the ordinary eager read. */
    struct snap_root *r = snap_root_for(root, 1);
    if (!r || (Bool_val(deferred) && r->deferred_count == 2)) return Val_false;
    uint64_t mask = PG_ADDR_MASK | PG_EL0 | PG_RO | PG_UXN | BROWSER_READONLY | 3;

    const uint8_t *view = archive_bytes(disk_handle, offset, stop - first);
    if ((uintptr_t)view & 4095) view = NULL;
    for (int publish = 0; publish <= 1; ++publish) {
        for (uintptr_t page = first; page < stop;) {
            size_t count = leaf_run(page, stop);
            uintptr_t *record = low_slot(root, page, !publish);
            uint64_t *slot = pgt_slot((uint64_t *)root, page, !publish);
            if (!record || !slot) return Val_false;
            for (size_t i = 0; i < count; ++i, page += 4096) {
                if (!publish) {
                    if (record[i] || (slot[i] & mask) != (page | PG_EL0 | PG_PAGE))
                        return Val_false;
                } else {
                    record[i] = ((offset + (page - first)) << 1) | 1;
                    uint64_t attrs = (slot[i] & ~(PG_ADDR_MASK | 3)) | PG_RO | FILE_PAGE;
                    slot[i] = view ? attrs | (uintptr_t)(view + (page - first)) | PG_PAGE : attrs;
                }
            }
        }
    }
    r->low_count += (stop - first) / 4096;
    if (Bool_val(deferred))
        r->deferred[r->deferred_count++] = (struct deferred_segment){first, stop, 1};
    return Val_true;
}

/* A translation fault on an invalid file-backed leaf makes only that leaf
 * present. A write must still take the regular copy-on-write fault. */
static int browser_disk_fault(uintptr_t root, struct lx_ctx *ctx)
{
    unsigned ec = ctx->esr >> 26;
    if ((ec != 0x20 && ec != 0x24) || (ctx->esr & 63) != 7) return 0;
    uintptr_t page = ctx->far & ~(uintptr_t)4095;
    uintptr_t *record = low_slot(root, page, 0);
    if (!record || !(*record & 1)) return 0;
    uint64_t *slot = pgt_slot((uint64_t *)root, page, 0);
    if (!slot || !(*slot & FILE_PAGE) || (*slot & 3)) return 0;
    const uint8_t *extent = file_extent(*record >> 1);
    if (extent) {
        *slot = (*slot & ~PG_ADDR_MASK) | (uintptr_t)extent | PG_PAGE;
        return 1;
    }
    return materialize_disk_page(root, page, record) != 0;
}

/* prior is the immutable backing recorded by the parent. A read-only PTE
 * qualifies for copy-on-write only if that backing still matches it. */
static value snapshot_page(value parent, value child, value address, value prior, int deferred)
{
    uintptr_t page = Long_val(address);
    uintptr_t *record = NULL;
    if (page >= lx_lo && page < lx_hi) {
        record = low_slot(Long_val(child), page, 1);
        if (!record) return Val_long(-1);
        if (*record) return Val_long((*record & 1) ? 1 : *record);
    }
    uint64_t *src = pgt_slot((uint64_t *)Long_val(parent), page, 1);
    if (record && src && (*src & FILE_PAGE)) {
        uintptr_t *old = low_slot(Long_val(parent), page, 0);
        uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 1);
        if (!dst || !old || !(*old & 1)) return Val_long(-1);
        *record = *old;
        *dst = *src;
        ++snap_root_for(Long_val(child), 0)->low_count;
        return Val_long(1);
    }
    if (!src) return Val_long(deferred ? -1 : 0);
    if ((*src & 3) != PG_PAGE || !(*src & PG_EL0)) {
        if (!deferred) return Val_long(0);
        /* Preserve an unmapped or inaccessible leaf after a mapping change. */
        uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 1);
        if (!dst) return Val_long(-1);
        *dst = *src;
        return Val_long(1);
    }
    uintptr_t phys = *src & PG_ADDR_MASK;
    if (!deferred && record && (*src & PG_RO)) prior = browser_low_snapshot(parent, address);
    else if (record && (*src & PG_RO)) {
        uintptr_t *old = low_slot(Long_val(parent), page, 0);
        prior = Val_long(old && !(*old & 1) ? *old : 0);
    }
    if (deferred && (phys < lx_lo || phys >= frame_end || (*src & (7UL << 2)) != PG_NORMAL))
        return Val_long(-1);
    if (!deferred && ((*src & PG_UXN) || ((*src & PG_RO) && phys != (uintptr_t)Long_val(prior))))
        return Val_long(0);
    uint64_t *dst = pgt_slot((uint64_t *)Long_val(child), page, 1);
    if (!dst) return Val_long(-1);
    if (record && !deferred && !(*src & PG_RO) && phys >= lx_lo && phys < lx_hi) {
        uintptr_t *origin = origin_slot(phys, 0);
        if (origin && *origin && open_snapshot_disk()) {
            uintptr_t file_offset = *origin - 1;
            const uint8_t *view = archive_bytes(disk_handle, file_offset, 4096);
            const uint64_t *bytes = view ? (const uint64_t *)view :
                (has_archive_extents() ? disk_page_bytes(file_offset) : NULL);
            if (bytes && snap_equal(bytes, (const uint64_t *)phys)) {
                uint64_t attrs = (*src & ~(PG_ADDR_MASK | 3)) | PG_RO | FILE_PAGE;
                /* Preserve permissions. An unaligned file page goes through
                 * the existing pager when the child first accesses it. */
                *dst = !view || ((uintptr_t)view & 4095) ? attrs : attrs | (uintptr_t)view | PG_PAGE;
                *record = (file_offset << 1) | 1;
                ++snap_root_for(Long_val(child), 0)->low_count;
                return Val_long(1);
            }
            /* A later full-page archive read can establish the hint again. */
            if (bytes) *origin = 0;
        }
    }
    struct snap_page *p = NULL;
    uint64_t hash = 0;
    int is_zero;
    /* A matching read-only parent PTE names an already interned frame.
     * Acquire a hold for the child before it can outlive the parent. */
    if ((*src & PG_RO) && phys == (uintptr_t)Long_val(prior)) {
        is_zero = phys == snap_zero;
        if (!is_zero) {
            if (!snap_by_chunk || phys < frame_begin || phys >= frame_end) return Val_long(-1);
            struct snap_slab *slab = snap_by_chunk[(phys - frame_begin) / FRAME_CHUNK];
            if (!slab) return Val_long(-1);
            p = slab->pages[(phys - slab->base) / 4096];
            if (!p) return Val_long(-1);
        }
    } else {
        const uint64_t *data = (const uint64_t *)phys;
        hash = snap_sample(data);
        is_zero = 0;
        if (!hash) {
            is_zero = snapshot_is_zero(data);
        }
    }
    uintptr_t frame;
    if (is_zero) {
        if (!snap_zero) {
            snap_zero = claim_frame_chunk();
            if (!snap_zero) return Val_long(-1);
            memset((void *)snap_zero, 0, 4096);
            record_snapshot_code(snap_zero);
        }
        frame = snap_zero;
    } else {
        struct snap_batch *batch = snap_hold_space(Long_val(child));
        if (!batch) return Val_long(-1);
        if (!p) p = snap_intern((const uint64_t *)phys, hash);
        if (!p) return Val_long(-1);
        ++p->refs;
        batch->pages[batch->count++] = p;
        frame = snap_address(p);
    }
    if (record) {
        *record = frame;
        ++snap_root_for(Long_val(child), 0)->low_count;
    }
    *dst = frame | (*src & ~PG_ADDR_MASK) | PG_RO;
    return Val_long(frame);
}

value browser_snapshot_page(value parent, value child, value address, value prior)
{
    return snapshot_page(parent, child, address, prior, 0);
}

/* Unchanged file leaves borrow immutable archive storage. They have no
 * frame holds to acquire. Both the page table and low-slot index must
 * remain in the same leaf array throughout each copy. */
static size_t inherit_file_pages(uintptr_t parent, uintptr_t child, uintptr_t page,
                                 uintptr_t stop, struct snap_root *dest)
{
    uint64_t *src = pgt_walk((uint64_t *)parent, page, 0);
    uintptr_t *old = low_slot(parent, page, 0);
    if (!src || !old || !(*src & FILE_PAGE) || !(*old & 1)) return 0;
    size_t count = leaf_run(page, stop);
    uint64_t *dst = pgt_slot((uint64_t *)child, page, 1);
    uintptr_t *out = low_slot(child, page, 1);
    if (!dst || !out) return 0;
    size_t n = 0;
    while (n < count && (src[n] & FILE_PAGE) && (old[n] & 1) && !out[n]) ++n;
    memcpy(dst, src, n * sizeof(*dst));
    memcpy(out, old, n * sizeof(*out));
    dest->low_count += n;
    return n;
}

/* Ordinary forks construct a new identity map. Deferred text has no eager
 * identity copy, so transfer the parent's current leaves before scheduling
 * the child. A changed private page gets its current bytes and permissions. */
value browser_inherit_text(value parent, value child)
{
    struct snap_root *source = snap_root_for(Long_val(parent), 0);
    if (!source || !source->deferred_count) return Val_true;
    struct snap_root *dest = snap_root_for(Long_val(child), 1);
    if (!dest) return Val_false;
    for (unsigned i = 0; i < source->deferred_count; ++i) {
        struct deferred_segment segment = source->deferred[i];
        segment.all_recorded = 1;
        for (uintptr_t page = segment.start; page < segment.stop;) {
            size_t n = inherit_file_pages(Long_val(parent), Long_val(child), page, segment.stop, dest);
            if (n) {
                page += 4096 * n;
                continue;
            }
            if (Long_val(snapshot_page(parent, child, Val_long(page), Val_long(0), 1)) <= 0)
                return Val_false;
            uintptr_t *record = low_slot(Long_val(child), page, 0);
            if (!record || !*record) segment.all_recorded = 0;
            page += 4096;
        }
        dest->deferred[i] = segment;
    }
    dest->deferred_count = source->deferred_count;
    return Val_true;
}

/* A low identity-mapped run can share equal immutable archive pages without
 * repeating page-table and origin-band lookups for every leaf. */
static size_t snapshot_archive_band(uintptr_t parent, uintptr_t child,
                                    uintptr_t page, uintptr_t stop)
{
    if (page < lx_lo || stop > lx_hi || stop - page < 8 * 4096) return 0;
    uintptr_t *origin = origin_slot(page, 0);
    if (!origin || !*origin) return 0;
    size_t count = leaf_run(page, stop);
    if (count < 8 || !open_snapshot_disk()) return 0;
    uintptr_t offset = *origin - 1;
    const uint8_t *file = archive_bytes(disk_handle, offset, count * 4096);
    if (!file) return 0;
    const uint64_t *src = pgt_slot((uint64_t *)parent, page, 1);
    if (!src) return 0;
    uint64_t mask = PG_ADDR_MASK | PG_EL0 | PG_RO | PG_UXN | FILE_PAGE | 3;
    uintptr_t *record = low_slot(child, page, 1);
    uint64_t *dst = pgt_slot((uint64_t *)child, page, 1);
    if (!record || !dst) return 0;
    size_t i = 0;
    while (i < count) {
        uintptr_t va = page + i * 4096;
        const uint8_t *bytes = file + i * 4096;
        if (origin[i] != offset + i * 4096 + 1 || record[i] ||
            (src[i] & mask) != (va | PG_EL0 | PG_PAGE)) break;
        if (!snap_equal((const uint64_t *)bytes, (const uint64_t *)va)) {
            origin[i] = 0;
            break;
        }
        uint64_t attrs = (src[i] & ~(PG_ADDR_MASK | 3)) | PG_RO | FILE_PAGE;
        dst[i] = ((uintptr_t)bytes & 4095) ? attrs : attrs | (uintptr_t)bytes | PG_PAGE;
        record[i] = ((offset + i * 4096) << 1) | 1;
        ++i;
    }
    snap_root_for(child, 0)->low_count += i;
    return i;
}

/* Stop at the first exceptional page so the ordinary private-copy path
 * can handle it. A failed allocation aborts the entire fork. */
value browser_snapshot_run(value parent, value child, value first, value end)
{
    uintptr_t page = Long_val(first), stop = Long_val(end);
    struct snap_root *dest = snap_root_for(Long_val(child), 0);
    while (page < stop) {
        uintptr_t recorded = recorded_stop(dest, page);
        if (recorded == page) break;
        page = recorded < stop ? recorded : stop;
    }
    while (page < stop) {
        /* Overlapping fork ranges can revisit leaves already recorded for
         * this child. Each such leaf already owns its backing and permissions. */
        uintptr_t *records = low_slot(Long_val(child), page, 0);
        if (records && *records) {
            size_t limit = leaf_run(page, stop);
            size_t count = 1;
            while (count < limit && records[count]) ++count;
            page += 4096 * count;
            continue;
        }
        size_t borrowed = snapshot_archive_band(Long_val(parent), Long_val(child), page, stop);
        if (borrowed) {
            page += borrowed * 4096;
            continue;
        }
        long result = Long_val(browser_snapshot_page(parent, child, Val_long(page), Val_long(0)));
        if (result < 0) return Val_long(-1);
        if (!result) break;
        page += 4096;
    }
    return Val_long(page);
}

value browser_matches_snapshot(value root, value address, value frame)
{
    uint64_t *slot = pgt_walk((uint64_t *)Long_val(root), Long_val(address), 0);
    return Val_bool(slot && (*slot & (PG_ADDR_MASK | PG_EL0 | PG_RO | 3)) ==
        ((uintptr_t)Long_val(frame) | PG_EL0 | PG_RO | PG_PAGE));
}
