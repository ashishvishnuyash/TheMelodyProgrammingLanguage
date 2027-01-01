#include "env.h"

/* One heap per interpreter thread. Every allocation starts in the current
   evaluation frame. An expression hands just its result back to its caller.
   Collections happen at eval boundaries, never halfway through construction. */
typedef struct {
    HeapNode *objects, *work, **roots;
    size_t count, capacity, live, threshold;
    Value** caches[64];
    int cache_count;
} Heap;
static _Thread_local Heap heap;

void heap_keep(void* p) {
    HeapNode* obj = p;
    if (!obj || !obj->kind) return;
    if (heap.count == heap.capacity) {
        heap.capacity = heap.capacity ? heap.capacity * 2 : 256;
        heap.roots = realloc(heap.roots, heap.capacity * sizeof(*heap.roots));
        if (!heap.roots) abort();
    }
    heap.roots[heap.count++] = obj;
}

void* heap_new(size_t size, int kind) {
    HeapNode* h = calloc(1, size);
    if (!h) abort();
    h->next = heap.objects;
    h->kind = kind;
    heap.objects = h;
    heap.live++;
    heap_keep(h);
    return h;
}

size_t heap_frame(void) { return heap.count; }
void heap_restore(size_t n) { heap.count = n; }
void heap_cache(Value** slot, Value* v) {
    if (heap.cache_count == 64) abort();
    heap.caches[heap.cache_count++] = slot;
    *slot = v;
}
static void mark(void* p) {
    HeapNode* h = p;
    if (!h || !h->kind || h->marked) return;
    h->marked = 1;
    h->work = heap.work;
    heap.work = h;
}

static void trace(HeapNode* h) {
    if (h->kind == HEAP_ENV) {
        Env* e = (Env*)h;
        mark(e->parent);
        for (int i = 0; i < e->capacity; i++)
            if (e->entries[i].occupied) mark(e->entries[i].value);
        return;
    }
    if (h->kind != HEAP_VALUE) return;
    Value* v = (Value*)h;
    switch (v->type) {
        case VAL_LIST:
            for (int i = 0; i < v->as.list.count; i++) mark(v->as.list.items[i]);
            break;
        case VAL_DICT:
            for (int i = 0; i < v->as.dict.count; i++) {
                mark(v->as.dict.keys[i]);
                mark(v->as.dict.values[i]);
            }
            break;
        case VAL_FUNCTION: mark(v->as.func.closure); break;
        case VAL_CLASS: mark(v->as.klass.superclass); mark(v->as.klass.methods); break;
        case VAL_OBJECT: mark(v->as.object.klass); mark(v->as.object.fields); break;
        default: break;
    }
}

void cli_roots(void (*visit)(void*));
void heap_reset(void) {
    for (int i = 0; i < heap.cache_count; i++) *heap.caches[i] = NULL;
    cli_roots(NULL);
    heap.count = heap.cache_count = 0;
    heap_collect(1);
    free(heap.roots);
    heap = (Heap){0};
}
size_t heap_collect(int force) {
    if (!force && heap.live < heap.threshold) return heap.live;
    for (size_t i = 0; i < heap.count; i++) mark(heap.roots[i]);
    for (int i = 0; i < heap.cache_count; i++) mark(*heap.caches[i]);
    cli_roots(mark);
    while (heap.work) {
        HeapNode* h = heap.work;
        heap.work = h->work;
        trace(h);
    }
    HeapNode** slot = &heap.objects;
    while (*slot) {
        HeapNode* h = *slot;
        if (h->marked) {
            h->marked = 0;
            slot = &h->next;
        } else {
            *slot = h->next;
            if (h->kind == HEAP_ENV) env_destroy((Env*)h);
            else if (h->kind == HEAP_VALUE) value_destroy((Value*)h);
            else free(h);
            heap.live--;
        }
    }
    heap.threshold = heap.live * 2 + 4096;
    return heap.live;
}
