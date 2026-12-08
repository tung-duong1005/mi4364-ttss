#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct HuffmanNode {
    uint8_t symbol;              // Giá trị byte (0..255), chỉ có nghĩa ở nút lá
    uint64_t freq;               // Tần suất xuất hiện
    struct HuffmanNode *left;
    struct HuffmanNode *right;
    uint32_t order;              // Thứ tự tạo nút để tie-breaking nhất quán
} HuffmanNode;

typedef struct {
    uint8_t bits[256];           // Mỗi phần tử là 0 hoặc 1, tránh tràn 64-bit khi cây sâu > 64 mức
    uint16_t length;             // Độ dài mã bit thực tế (0..255)
} HuffmanCode;

// ===== Các hàm đếm tần suất, dựng cây & sinh mã (src/huffman_core.c) =====
void count_freq_seq(const uint8_t *data, size_t size, uint64_t freq[256]);
void count_freq_omp(const uint8_t *data, size_t size, uint64_t freq[256], int num_threads);

HuffmanNode *build_huffman_tree(const uint64_t freq[256]);
void generate_codes(const HuffmanNode *root, HuffmanCode codes[256]);
void free_huffman_tree(HuffmanNode *root);

// ===== Các hàm nén/giải nén file & xử lý bit (src/huffman_io.c) =====
bool compress_file(const char *input_path, const char *output_path,
                   const char *mode, int num_threads);
bool decompress_file(const char *input_path, const char *output_path);
bool decompress_file_omp(const char *input_path, const char *output_path, int num_threads);

#endif // HUFFMAN_H
