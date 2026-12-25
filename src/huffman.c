#include "huffman.h"
#include <string.h>

/* Node ID breaks ties so both ends reconstruct exactly the same tree. */
static int less(const Tree *t, int a, int b) {
    unsigned x = t->nodes[a].weight, y = t->nodes[b].weight;
    return x == y ? a < b : x < y;
}

static void push(Tree *t, int id) {
    int i = t->size++;
    while (i && less(t, id, t->heap[(i-1)/2])) {
        t->heap[i] = t->heap[(i-1)/2];
        i = (i-1)/2;
    }
    t->heap[i] = id;
}

static int pop(Tree *t) {
    int result = t->heap[0], last = t->heap[--t->size], i = 0;
    while (2*i+1 < t->size) {
        int j = 2*i+1;
        if (j+1 < t->size && less(t, t->heap[j+1], t->heap[j])) ++j;
        if (!less(t, t->heap[j], last)) break;
        t->heap[i] = t->heap[j];
        i = j;
    }
    t->heap[i] = last;
    return result;
}

static void visit(Tree *t, int id, uint8_t *path, unsigned depth) {
    if (id < SYMBOLS) {
        t->length[id] = (uint8_t)depth;
        memcpy(t->code[id], path, depth);
        return;
    }
    for (int bit = 0; bit < 2; ++bit) {
        path[depth] = (uint8_t)bit;
        visit(t, t->nodes[id].child[bit], path, depth+1);
    }
}

/* A one-symbol tree needs zero payload bits. Its count is in the header. */
void build(Tree *t, const unsigned freq[256]) {
    uint8_t path[255];
    t->size = 0;
    memset(t->length, 0, sizeof t->length);
    for (int i = 0; i < SYMBOLS; ++i) {
        t->nodes[i].weight = freq[i];
        if (freq[i]) push(t, i);
    }
    int next = SYMBOLS;
    while (t->size > 1) {
        int a = pop(t);
        int b = pop(t);
        t->nodes[next] = (Node){t->nodes[a].weight + t->nodes[b].weight, {a,b}};
        push(t, next++);
    }
    t->root = pop(t);
    visit(t, t->root, path, 0);
}

unsigned bit_cost(const Tree *t, const unsigned freq[256]) {
    unsigned bits = 0;
    for (int i = 0; i < SYMBOLS; ++i) bits += freq[i]*t->length[i];
    return bits;
}

void encode(const Tree *t, const uint8_t *src, unsigned n, uint8_t *out) {
    unsigned p = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned s = src[i];
        for (unsigned j = 0; j < t->length[s]; ++j, ++p) {
            if (!(p%8)) out[p/8] = 0;
            out[p/8] |= (uint8_t)(t->code[s][j] << (7-p%8));
        }
    }
}

int decode(const Tree *t, const uint8_t *src, unsigned bits, uint8_t *out, unsigned n) {
    unsigned p = 0;
    for (unsigned i = 0; i < n; ++i) {
        int id = t->root;
        while (id >= SYMBOLS) {
            if (p >= bits) return 0;
            unsigned bit = (src[p/8] >> (7-p%8)) & 1u;
            ++p;
            id = t->nodes[id].child[bit];
        }
        out[i] = (uint8_t)id;
    }
    if (bits%8 && (src[bits/8] & ((1u << (8-bits%8))-1))) return 0;
    return p == bits;
}
