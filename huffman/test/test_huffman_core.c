#include "huffman.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <stdbool.h>

// 1. Test count_freq_seq và count_freq_omp
static void test_count_freq(void) {
    uint64_t f_seq[256], f_omp[256];

    // Edge cases: NULL và size = 0
    count_freq_seq(NULL, 10, f_seq);
    count_freq_omp(NULL, 10, f_omp, 4);
    assert(memcmp(f_seq, f_omp, sizeof(f_seq)) == 0);

    // Dữ liệu lớn 10 MB (có đủ 0x00 .. 0xFF)
    size_t size = 10 * 1024 * 1024;
    uint8_t *data = (uint8_t *)malloc(size);
    assert(data != NULL);
    for (size_t i = 0; i < size; i++) {
        data[i] = (uint8_t)((i * 37 + 13) & 0xFF);
    }

    count_freq_seq(data, size, f_seq);

    // Test với các mức thread khác nhau, bao gồm <= 0 (auto)
    int threads[] = {-1, 0, 1, 2, 4, 8};
    for (int t = 0; t < 6; t++) {
        count_freq_omp(data, size, f_omp, threads[t]);
        assert(memcmp(f_seq, f_omp, sizeof(f_seq)) == 0);
    }

    free(data);
    printf("[PASS] test_count_freq (seq vs omp)\n");
}

// 2. Test các trường hợp biên của cây và bảng mã
static void test_tree_edge_cases(void) {
    uint64_t freq[256] = {0};
    HuffmanCode codes[256];

    // Trường hợp rỗng
    HuffmanNode *root = build_huffman_tree(freq);
    assert(root == NULL);
    generate_codes(root, codes);
    for (int i = 0; i < 256; i++) {
        assert(codes[i].length == 0);
    }

    // Trường hợp chỉ có 1 ký tự duy nhất ('A' xuất hiện 100 lần)
    freq['A'] = 100;
    root = build_huffman_tree(freq);
    assert(root != NULL);
    assert(root->freq == 100);

    generate_codes(root, codes);
    assert(codes['A'].length == 1);
    assert(codes['A'].bits[0] == 0);
    assert(codes['B'].length == 0);

    free_huffman_tree(root);
    printf("[PASS] test_tree_edge_cases (empty & single symbol)\n");
}

// Hàm phụ trợ kiểm tra tính chất tiền tố (không mã nào là tiền tố của mã khác)
static void assert_prefix_free(const HuffmanCode codes[256]) {
    for (int i = 0; i < 256; i++) {
        if (codes[i].length == 0) continue;
        for (int j = i + 1; j < 256; j++) {
            if (codes[j].length == 0) continue;
            uint16_t min_len = (codes[i].length < codes[j].length)
                               ? codes[i].length : codes[j].length;
            assert(memcmp(codes[i].bits, codes[j].bits, min_len) != 0);
        }
    }
}

// 3. Test bộ dữ liệu chuẩn CLRS (biết trước chính xác độ dài mã)
static void test_clrs_example(void) {
    uint64_t freq[256] = {0};
    freq['a'] = 45;
    freq['b'] = 13;
    freq['c'] = 12;
    freq['d'] = 16;
    freq['e'] = 9;
    freq['f'] = 5;

    HuffmanNode *root = build_huffman_tree(freq);
    assert(root != NULL);
    assert(root->freq == 100);

    HuffmanCode codes[256];
    generate_codes(root, codes);

    // Kiểm tra độ dài bit tối ưu
    assert(codes['a'].length == 1);
    assert(codes['b'].length == 3);
    assert(codes['c'].length == 3);
    assert(codes['d'].length == 3);
    assert(codes['e'].length == 4);
    assert(codes['f'].length == 4);

    assert_prefix_free(codes);
    free_huffman_tree(root);
    printf("[PASS] test_clrs_example (optimal lengths & prefix-free)\n");
}

// 4. Test nén -> giải mã ngược lại (Round-trip) để kiểm tra khớp giữa tree và codes
static void test_roundtrip_encode_decode(void) {
    const char *msg = "huffman coding with openmp parallel frequency counting!";
    size_t len = strlen(msg);

    uint64_t freq[256];
    count_freq_omp((const uint8_t *)msg, len, freq, 4);

    HuffmanNode *root = build_huffman_tree(freq);
    assert(root != NULL);

    HuffmanCode codes[256];
    generate_codes(root, codes);
    assert_prefix_free(codes);

    // Nén chuỗi ra mảng bit tạm (mỗi phần tử lưu 0 hoặc 1)
    uint8_t bitstream[4096];
    size_t bit_count = 0;
    for (size_t i = 0; i < len; i++) {
        HuffmanCode c = codes[(uint8_t)msg[i]];
        assert(c.length > 0);
        for (uint16_t b = 0; b < c.length; b++) {
            bitstream[bit_count++] = c.bits[b];
        }
    }

    // Giải mã bằng cách đi từ root theo từng bit
    char decoded[256] = {0};
    size_t dec_len = 0;
    const HuffmanNode *curr = root;
    for (size_t i = 0; i < bit_count; i++) {
        curr = (bitstream[i] == 0) ? curr->left : curr->right;
        assert(curr != NULL);
        if (!curr->left && !curr->right) {
            decoded[dec_len++] = (char)curr->symbol;
            curr = root;
        }
    }

    assert(curr == root); // Phải dừng đúng ở gốc sau khi đọc hết bit
    assert(dec_len == len);
    assert(memcmp(msg, decoded, len) == 0);

    free_huffman_tree(root);
    printf("[PASS] test_roundtrip_encode_decode (%zu bytes -> %zu bits)\n", len, bit_count);
}

int main(void) {
    test_count_freq();
    test_tree_edge_cases();
    test_clrs_example();
    test_roundtrip_encode_decode();
    printf("\n==> TAT CA TEST DEU PASS!\n");
    return 0;
}
