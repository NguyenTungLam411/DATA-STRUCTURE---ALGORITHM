// heap_malloc.cpp - custom malloc built on a MIN-HEAP of free blocks,
// plus a linked list that runs entirely on top of it.
//
// Build: g++ -std=c++17 -O2 -Wall -Wextra -o heap_malloc heap_malloc.cpp
//
// Design
//  - Memory comes from a static 1 MiB arena (no libc malloc / sbrk).
//  - Every block (used or free) has a header; blocks tile the arena, so
//    neighbours are found by pointer arithmetic.
//  - All FREE blocks live in a binary min-heap ordered by size. Each free
//    block stores its heap index, so any block can be removed in O(log n)
//    (needed for coalescing).
//  - malloc = best-fit: in a min-heap, if a node fits, its whole subtree
//    fits and the node is the smallest of it, so we never descend below it.
//  - free = merge with free physical neighbours, then push back on the heap.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mm {

constexpr std::size_t ARENA_SIZE = 1u << 20;   // 1 MiB
constexpr std::size_t ALIGN      = 16;
constexpr std::size_t MAX_FREE   = 32768;      // heap capacity

struct alignas(16) Block {
    std::size_t size;        // payload bytes (multiple of ALIGN)
    std::size_t prev_size;   // payload bytes of physically previous block
    std::uint32_t is_free;
    std::uint32_t heap_idx;  // index in heap while free
};
constexpr std::size_t HDR = sizeof(Block);     // 32

alignas(16) static std::uint8_t arena[ARENA_SIZE];
static Block*      heap[MAX_FREE];
static std::size_t heap_n = 0;
static bool        inited = false;

// ---------- physical neighbours ----------
static Block* next_blk(Block* b) {
    std::uint8_t* n = reinterpret_cast<std::uint8_t*>(b) + HDR + b->size;
    return (n < arena + ARENA_SIZE) ? reinterpret_cast<Block*>(n) : nullptr;
}
static Block* prev_blk(Block* b) {
    if (reinterpret_cast<std::uint8_t*>(b) == arena) return nullptr;
    return reinterpret_cast<Block*>(reinterpret_cast<std::uint8_t*>(b) - HDR - b->prev_size);
}

// ---------- min-heap keyed by block->size ----------
static void heap_set(std::size_t i, Block* b) {
    heap[i] = b;
    b->heap_idx = static_cast<std::uint32_t>(i);
}
static void sift_up(std::size_t i) {
    Block* b = heap[i];
    while (i > 0) {
        std::size_t p = (i - 1) / 2;
        if (heap[p]->size <= b->size) break;
        heap_set(i, heap[p]);
        i = p;
    }
    heap_set(i, b);
}
static void sift_down(std::size_t i) {
    Block* b = heap[i];
    for (;;) {
        std::size_t l = 2 * i + 1, r = l + 1, m = l;
        if (l >= heap_n) break;
        if (r < heap_n && heap[r]->size < heap[l]->size) m = r;
        if (heap[m]->size >= b->size) break;
        heap_set(i, heap[m]);
        i = m;
    }
    heap_set(i, b);
}
static void heap_push(Block* b) {
    std::size_t i = heap_n++;
    heap_set(i, b);
    sift_up(i);
}
static void heap_remove(Block* b) {
    std::size_t i = b->heap_idx;
    Block* last = heap[--heap_n];
    if (last == b) return;
    heap_set(i, last);
    if (i > 0 && heap[(i - 1) / 2]->size > last->size) sift_up(i);
    else                                                sift_down(i);
}
// smallest block with size >= n
static void find_best(std::size_t i, std::size_t n, Block** best) {
    if (i >= heap_n) return;
    Block* b = heap[i];
    if (b->size >= n) {
        if (!*best || b->size < (*best)->size) *best = b;
        return;
    }
    find_best(2 * i + 1, n, best);
    find_best(2 * i + 2, n, best);
}

// ---------- allocator ----------
static void init() {
    Block* b = reinterpret_cast<Block*>(arena);
    b->size = ARENA_SIZE - HDR;
    b->prev_size = 0;
    b->is_free = 1;
    heap_n = 0;
    heap_push(b);
    inited = true;
}

void* malloc(std::size_t n) {
    if (!inited) init();
    if (n == 0 || n > ARENA_SIZE) return nullptr;
    n = (n + ALIGN - 1) & ~(ALIGN - 1);

    Block* best = nullptr;
    find_best(0, n, &best);
    if (!best) return nullptr;                    // out of memory
    heap_remove(best);

    if (best->size >= n + HDR + ALIGN) {          // split off remainder
        Block* rest = reinterpret_cast<Block*>(reinterpret_cast<std::uint8_t*>(best) + HDR + n);
        rest->size      = best->size - n - HDR;
        rest->prev_size = n;
        rest->is_free   = 1;
        best->size      = n;
        if (Block* nx = next_blk(rest)) nx->prev_size = rest->size;
        heap_push(rest);
    }
    best->is_free = 0;
    return reinterpret_cast<std::uint8_t*>(best) + HDR;
}

void* calloc(std::size_t count, std::size_t size) {
    if (size && count > SIZE_MAX / size) return nullptr;
    std::size_t total = count * size;
    void* p = mm::malloc(total);
    if (p) std::memset(p, 0, total);
    return p;
}

void free(void* p) {
    if (!p) return;
    Block* b = reinterpret_cast<Block*>(static_cast<std::uint8_t*>(p) - HDR);
    if (reinterpret_cast<std::uint8_t*>(b) < arena ||
        static_cast<std::uint8_t*>(p) >= arena + ARENA_SIZE) {
        std::fprintf(stderr, "mm::free: pointer %p not from this allocator\n", p);
        return;
    }
    if (b->is_free) {
        std::fprintf(stderr, "mm::free: double free of %p\n", p);
        return;
    }
    b->is_free = 1;

    Block* nx = next_blk(b);
    if (nx && nx->is_free) {                      // merge with next
        heap_remove(nx);
        b->size += HDR + nx->size;
    }
    Block* pv = prev_blk(b);
    if (pv && pv->is_free) {                      // merge with prev
        heap_remove(pv);
        pv->size += HDR + b->size;
        b = pv;
    }
    if ((nx = next_blk(b))) nx->prev_size = b->size;
    heap_push(b);
}

// ---------- diagnostics ----------
std::size_t free_block_count() { return heap_n; }

bool check() {
    if (!inited) return true;
    std::size_t free_seen = 0, covered = 0;
    Block* prev = nullptr;
    for (Block* b = reinterpret_cast<Block*>(arena); b; b = next_blk(b)) {
        if (prev && b->prev_size != prev->size) return false;
        if (prev && prev->is_free && b->is_free) return false;   // uncoalesced
        if (b->is_free) {
            ++free_seen;
            if (b->heap_idx >= heap_n || heap[b->heap_idx] != b) return false;
        }
        covered += HDR + b->size;
        prev = b;
    }
    if (covered != ARENA_SIZE || free_seen != heap_n) return false;
    for (std::size_t i = 1; i < heap_n; ++i)
        if (heap[(i - 1) / 2]->size > heap[i]->size) return false;
    return true;
}

void stats(const char* label) {
    if (!inited) init();
    std::size_t used = 0, nused = 0, freeb = 0, largest = 0;
    for (Block* b = reinterpret_cast<Block*>(arena); b; b = next_blk(b)) {
        if (b->is_free) { freeb += b->size; if (b->size > largest) largest = b->size; }
        else            { used += b->size; ++nused; }
    }
    std::printf("[%s] used: %zu B/%zu blocks | free: %zu B/%zu blocks (largest %zu) "
                "| heap root: %zu B | check=%s\n",
                label, used, nused, freeb, heap_n, largest,
                heap_n ? heap[0]->size : std::size_t(0), check() ? "OK" : "FAIL");
}

}  // namespace mm

// =====================  Linked list on top of mm::malloc  =====================

struct Node {
    int   value;
    Node* next;
};

struct List {
    Node*       head = nullptr;
    std::size_t size = 0;

    Node* make(int v) {
        Node* n = static_cast<Node*>(mm::malloc(sizeof(Node)));
        if (!n) { std::fprintf(stderr, "out of memory\n"); std::exit(1); }
        n->value = v;
        n->next  = nullptr;
        return n;
    }
    void push_front(int v) { Node* n = make(v); n->next = head; head = n; ++size; }
    void push_back(int v) {
        Node* n = make(v);
        Node** pp = &head;
        while (*pp) pp = &(*pp)->next;
        *pp = n;
        ++size;
    }
    bool remove(int v) {
        for (Node** pp = &head; *pp; pp = &(*pp)->next)
            if ((*pp)->value == v) {
                Node* dead = *pp;
                *pp = dead->next;
                mm::free(dead);
                --size;
                return true;
            }
        return false;
    }
    void reverse() {
        Node *prev = nullptr, *cur = head;
        while (cur) { Node* nx = cur->next; cur->next = prev; prev = cur; cur = nx; }
        head = prev;
    }
    void clear() {
        while (head) { Node* nx = head->next; mm::free(head); head = nx; }
        size = 0;
    }
    void print(const char* name) const {
        std::printf("%s (%zu): ", name, size);
        for (Node* n = head; n; n = n->next)
            std::printf("%d%s", n->value, n->next ? " -> " : "");
        std::printf("\n");
    }
    ~List() { clear(); }
};

static int fails = 0;
#define EXPECT(cond) do { if (!(cond)) { \
    std::printf("  FAILED: %s (line %d)\n", #cond, __LINE__); ++fails; } } while (0)

int main() {
    // ---- 1. basic list operations ----
    std::printf("== Test 1: linked list operations ==\n");
    mm::stats("start");
    {
        List l;
        for (int i = 1; i <= 5; ++i) l.push_back(i);
        l.push_front(0);
        l.print("list");
        l.reverse();
        l.print("reversed");
        EXPECT(l.remove(3));
        EXPECT(!l.remove(99));
        l.print("after remove 3");
        EXPECT(l.size == 5);
        mm::stats("list alive");
    }
    mm::stats("list freed");
    EXPECT(mm::free_block_count() == 1);

    // ---- 2. best-fit behaviour ----
    std::printf("\n== Test 2: best-fit via min-heap ==\n");
    void *a = mm::malloc(100), *b = mm::malloc(300), *c = mm::malloc(100);
    void *d = mm::malloc(200), *e = mm::malloc(100);
    mm::free(b);                                   // hole of 304 B
    mm::free(d);                                   // hole of 208 B
    mm::stats("two holes");
    void* x = mm::malloc(180);                     // should pick the 208 B hole
    std::printf("  180-byte request landed in the %s hole\n",
                x == d ? "208 B (best fit, correct)" : "other");
    EXPECT(x == d);
    mm::free(x); mm::free(a); mm::free(c); mm::free(e);
    mm::stats("cleaned up");
    EXPECT(mm::free_block_count() == 1);

    // ---- 3. stress ----
    std::printf("\n== Test 3: stress ==\n");
    {
        List big;
        for (int i = 0; i < 20000; ++i) big.push_front(i);
        mm::stats("20000 nodes");
        std::srand(42);
        int removed = 0;
        for (int i = 0; i < 5000; ++i) removed += big.remove(std::rand() % 20000);
        std::printf("  removed %d random nodes, list size now %zu\n", removed, big.size);
        EXPECT(big.size == 20000 - static_cast<std::size_t>(removed));
        mm::stats("fragmented");
        for (int i = 0; i < 3000; ++i) big.push_back(-i);   // reuse holes
        EXPECT(mm::check());
    }
    mm::stats("all freed");
    EXPECT(mm::free_block_count() == 1);
    EXPECT(mm::check());

    // ---- 4. edge cases ----
    std::printf("\n== Test 4: edge cases ==\n");
    EXPECT(mm::malloc(0) == nullptr);
    EXPECT(mm::malloc(std::size_t(1) << 30) == nullptr);
    int* z = static_cast<int*>(mm::calloc(16, sizeof(int)));
    bool allzero = true;
    for (int i = 0; i < 16; ++i) if (z[i]) allzero = false;
    EXPECT(allzero);
    mm::free(z);
    mm::free(z);                                   // double free is detected
    mm::free(nullptr);

    std::printf("\n%s (%d failure%s)\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED",
                fails, fails == 1 ? "" : "s");
    return fails != 0;
}
