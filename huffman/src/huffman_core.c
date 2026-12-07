#include "huffman.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <omp.h>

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

static HuffmanNode *create_node(uint8_t symbol, uint64_t freq,
                                HuffmanNode *left, HuffmanNode *right,
                                uint32_t order) {
    HuffmanNode *node = (HuffmanNode *)malloc(sizeof(HuffmanNode));
    if (!node) return NULL;
    node->symbol = symbol;
    node->freq = freq;
    node->left = left;
    node->right = right;
    node->order = order;
    return node;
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
 * @param[out] freq Mảng đầu ra gồm 256 phần tử
 * lưu tần suất tương ứng của từng byte.
 */
void count_freq_seq(const uint8_t *data, size_t size, uint64_t freq[256]) {
    memset(freq, 0, sizeof(uint64_t)*256);
    if (!data || size == 0) return;
    for (int i = 0; i < 256; i++) {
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
 * @param[out] freq        Mảng đầu ra gồm 256 phần tử  lưu tần suất tương ứng của từng byte.
 * @param[in]  num_threads Số lượng luồng OpenMP sử dụng; nếu `<= 0`,
 * hàm tự động dùng số luồng tối đa của hệ thống (`omp_get_max_threads()`).
 */
void count_freq_omp(const uint8_t *data, size_t size, uint64_t freq[256], int num_threads) {
    if (!freq) return;
    memset(freq, 0, sizeof(uint64_t)*256);
    if (!data || size == 0) return;
    int threads = (num_threads > 0) ? num_threads : omp_get_max_threads();
    #pragma omp parallel num_threads(threads)
    {
        uint64_t local_freq[256] = {0};
        #pragma omp for schedule(static)
        for (size_t i = 0; i < size; i++) {
            local_freq[data[i]] += 1;
        }
        #pragma omp critical
        {
            for (int i = 0; i < 256; i++) {
                freq[i] += local_freq[i];
            }
        }
    }
}

/**
 * @brief Xây dựng cây mã hóa Huffman từ bảng tần suất 256 ký tự.
 *
 * Hàm khởi tạo các nút lá cho mọi ký tự có tần suất > 0, đưa vào hàng đợi ưu tiên
 * `MinHeap` (ưu tiên tần suất nhỏ hơn, phá vỡ thế hòa đồng qua thứ tự tạo nút `order`
 * tăng dần để đảm bảo tính tất định giữa nén và giải nén). Sau đó hàm lần lượt hợp nhất
 * hai nút có độ ưu tiên cao nhất cho đến khi chỉ còn lại duy nhất nút gốc.
 *
 * Trường hợp biên:
 * - Nếu toàn bộ tần suất bằng 0 (file rỗng) hoặc `freq == NULL`, hàm trả về `NULL`.
 * - Nếu chỉ có duy nhất 1 loại ký tự xuất hiện, hàm tạo một nút cha giả (`dummy_parent`)
 *   nhận nút lá duy nhất làm con trái để đảm bảo ký tự đó có từ mã dài 1 bit (`0`).
 * - Nếu thiếu bộ nhớ (`malloc` thất bại) giữa chừng, hàm tự động giải phóng các nút đã tạo
 *   và trả về `NULL`.
 *
 * @param[in] freq Mảng đầu vào gồm 256 phần tử chứa tần suất của từng byte.
 * @return Con trỏ tới nút gốc của cây Huffman vừa dựng, hoặc `NULL` nếu rỗng/lỗi cấp phát.
 * @note Người gọi có trách nhiệm giải phóng cây sau khi dùng xong bằng `free_huffman_tree()`.
 */
HuffmanNode *build_huffman_tree(const uint64_t freq[256]) {
    if (!freq) return NULL;
    MinHeap pq = {.size=0};
    uint32_t next_order = 0;
    for (int i = 0; i < 256; i++) {
        if (freq[i] != 0) {
            HuffmanNode *leaf = create_node((uint8_t)i, freq[i], NULL, NULL, next_order++);
            if (!leaf) {
                while (pq.size > 0) {
                    free_huffman_tree(heap_pop(&pq));
                }
                return NULL;
            }
            heap_push(&pq, leaf);
        }
    }
    if (pq.size == 0) return NULL;
    if (pq.size == 1) {
        HuffmanNode *only_leaf = heap_pop(&pq);
        HuffmanNode *dummy_parent = create_node(0, only_leaf->freq, only_leaf, NULL, next_order++);
        if (!dummy_parent) {free(only_leaf); return NULL;}
        return dummy_parent;
    }
    while (pq.size > 1) {
        HuffmanNode *left = heap_pop(&pq);
        HuffmanNode *right = heap_pop(&pq);
        HuffmanNode *parent = create_node(0, left->freq + right->freq, left, right, next_order++);
        if (!parent) {
            free_huffman_tree(left);
            free_huffman_tree(right);
            while (pq.size > 0) {
                free_huffman_tree(heap_pop(&pq));
            }
            return NULL;
        }
        heap_push(&pq, parent);
    }
    return heap_pop(&pq);
}

/**
 * @brief Giải phóng đệ quy toàn bộ các nút trong cây Huffman.
 *
 * Sử dụng phép duyệt sau (post-order) để giải phóng an toàn cây con trái
 * và cây con phải trước khi giải phóng nút hiện tại.
 *
 * @param root Con trỏ tới nút gốc của cây Huffman cần giải phóng.
 */
void free_huffman_tree(HuffmanNode *root) {
    if (!root) return;
    free_huffman_tree(root->left);
    free_huffman_tree(root->right);
    free(root);
}

/**
 * @brief Hàm đệ quy duyệt cây Huffman theo chiều sâu (DFS) để sinh mã bit.
 *
 * @param node   Nút hiện tại đang duyệt.
 * @param codes  Mảng lưu bảng mã đầu ra cho 256 giá trị byte.
 * @param buffer Mảng đệm lưu chuỗi bit từ gốc tới nút hiện tại.
 * @param depth  Độ sâu hiện tại (tương ứng độ dài mã bit đang xây dựng).
 */
static void generate_codes_dfs(const HuffmanNode *node,
                               HuffmanCode codes[256],
                               uint8_t buffer[256],
                               uint16_t depth) {
    if (!node) return;

    if (!node->left && !node->right) {
        HuffmanCode *entry = &codes[node->symbol];
        memcpy(entry->bits, buffer, depth);
        entry->length = depth;
        return;
    }

    if (depth >= 256) return;

    if (node->left) {
        buffer[depth] = 0;
        generate_codes_dfs(node->left, codes, buffer, depth + 1);
    }
    if (node->right) {
        buffer[depth] = 1;
        generate_codes_dfs(node->right, codes, buffer, depth + 1);
    }
}

/**
 * @brief Sinh bảng mã Huffman từ cây Huffman đã xây dựng.
 *
 * Khởi tạo toàn bộ bảng mã về 0 (các ký tự không xuất hiện sẽ có length = 0),
 * sau đó duyệt cây gán nhánh trái là 0 và nhánh phải là 1.
 *
 * @param root  Con trỏ tới nút gốc của cây Huffman.
 * @param codes Mảng đầu ra chứa mã Huffman cho 256 ký tự (0..255).
 */
void generate_codes(const HuffmanNode *root, HuffmanCode codes[256]) {
    if (!codes) return;

    memset(codes, 0, 256 * sizeof(HuffmanCode));

    if (!root) return;

    uint8_t buffer[256];
    generate_codes_dfs(root, codes, buffer, 0);
}
