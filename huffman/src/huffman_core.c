#include "huffman.h"
#include <stdlib.h>
#include <stdbool.h>
#include <omp.h>

#define ALPHABET_SIZE 256
#define MAX_TREE_NODES 512

typedef struct {
    HuffmanNode *data[MAX_TREE_NODES];
    int size;
} MinHeap;

static inline void swap_nodes(HuffmanNode **a, HuffmanNode **b) {
    HuffmanNode *temp = *a;
    *a = *b;
    *b = temp;
}

static inline bool is_higher_priority(const HuffmanNode *a, const HuffmanNode *b) {
    if (a->freq != b->freq) {
        return a->freq < b->freq;
    }
    else {
        return a->order < b->order;
    }
}

static void heap_push(MinHeap *h, HuffmanNode *node) {
    int i = h->size;
    h->data[i] = node;
    h->size++;
    while (i > 0) {
        int parent = (i-1)/2;
        if (is_higher_priority(h->data[i], h->data[parent])) {
            swap_nodes(&h->data[i], &h->data[parent]);
            i = parent;
        }
        else {
            break;
        }
    }
}

static HuffmanNode *heap_pop(MinHeap *h) {
    if (h->size == 0) return NULL;

    HuffmanNode *min_node = h->data[0];
    h->size--;
    h->data[0] = h->data[h->size];

    int i = 0;
    while (true) {
        int left = 2 * i + 1;
        int right = 2 * i + 2;
        int smallest = i;

        if (left < h->size && is_higher_priority(h->data[left], h->data[smallest])) {
            smallest = left;
        }

        if (right < h->size && is_higher_priority(h->data[right], h->data[smallest])) {
            smallest = right;
        }

        if (smallest != i) {
            swap_nodes(&h->data[i], &h->data[smallest]);
            i = smallest;
        } else {
            break;
        }
    }
    return min_node;
}
