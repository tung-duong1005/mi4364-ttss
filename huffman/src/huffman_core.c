#include "huffman.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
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

// ============================================================================
// 2. THỐNG KÊ TẦN SUẤT (TUẦN TỰ & SONG SONG OPENMP)
// ============================================================================

/**
 * @brief Thống kê tuần tự tần suất xuất hiện của từng giá trị byte (0..255) trong dữ liệu đầu vào.
 *
 * Hàm sẽ đặt lại toàn bộ mảng `freq` về 0 trước khi duyệt tuyến tính qua `size` byte
 * của mảng `data` để đếm số lần xuất hiện của mỗi ký tự. Nếu `data` là `NULL` hoặc
 * `size == 0`, mảng `freq` vẫn được khởi tạo toàn 0 và hàm thoát an toàn.
 *
 * @param[in]  data Con trỏ tới vùng đệm dữ liệu nhị phân đầu vào (chỉ đọc).
 * @param[in]  size Tổng số byte cần thống kê trong `data`.
 * @param[out] freq Mảng đầu ra gồm 256 phần tử (`ALPHABET_SIZE`) lưu tần suất tương ứng của từng byte.
 */
void count_freq_seq(const uint8_t *data, size_t size, uint64_t freq[ALPHABET_SIZE]) {
    memset(freq, 0, sizeof(uint64_t)*ALPHABET_SIZE);
    if (!data || size == 0) return;
    for (int i = 0; i < ALPHABET_SIZE; i++) {
        for (size_t j = 0; j < size; j++) {
            if (i == data[j]) {
                freq[i] += 1;
            }
        }
    }
}

/**
 * @brief Thống kê song song tần suất xuất hiện của từng giá trị byte (0..255) bằng OpenMP.
 *
 * Hàm xóa sạch mảng `freq` về 0, sau đó chia đều `size` byte của mảng `data` cho các luồng
 * OpenMP (`schedule(static)`). Mỗi luồng tự thống kê trên mảng cục bộ `local_freq[256]`
 * đặt trên stack để tránh xung đột ghi (race condition) và hiện tượng false sharing,
 * cuối cùng mới cộng gộp kết quả vào mảng `freq` chung bên trong vùng `#pragma omp critical`.
 *
 * @param[in]  data        Con trỏ tới vùng đệm dữ liệu nhị phân đầu vào (chỉ đọc).
 * @param[in]  size        Tổng số byte cần thống kê trong `data`.
 * @param[out] freq        Mảng đầu ra gồm 256 phần tử (`ALPHABET_SIZE`) lưu tần suất tương ứng của từng byte.
 * @param[in]  num_threads Số lượng luồng OpenMP sử dụng; nếu `<= 0`, hàm tự động dùng số luồng tối đa của hệ thống (`omp_get_max_threads()`).
 */
void count_freq_omp(const uint8_t *data, size_t size, uint64_t *freq, int num_threads) {
    if (!freq) return;
    memset(freq, 0, sizeof(uint64_t)*ALPHABET_SIZE);
    if (!data || size == 0) return;
    int threads = (num_threads > 0) ? num_threads : omp_get_max_threads();
    #pragma omp parallel num_threads(threads)
    {
        uint64_t local_freq[ALPHABET_SIZE] = {0};
        #pragma omp for schedule(static)
        for (size_t i = 0; i < size; i++) {
            local_freq[data[i]] += 1;
        }
        #pragma omp critical
        {
            for (int i = 0; i < ALPHABET_SIZE; i++) {
                freq[i] += local_freq[i];
            }
        }
    }
}
