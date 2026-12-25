#ifndef HUFFMAN_H
#define HUFFMAN_H
#include <stdint.h>

enum { BLOCK = 32768, SYMBOLS = 256 };
typedef struct {
    unsigned weight;
    int child[2];
} Node;
typedef struct {
    Node nodes[511];
    int heap[256], size, root;
    uint8_t length[256], code[256][255];
} Tree;

void build(Tree *t, const unsigned freq[256]);
unsigned bit_cost(const Tree *t, const unsigned freq[256]);
void encode(const Tree *t, const uint8_t *src, unsigned n, uint8_t *out);
int decode(const Tree *t, const uint8_t *src, unsigned bits, uint8_t *out, unsigned n);
#endif
