#ifndef HUFFMAN_TIMING_H
#define HUFFMAN_TIMING_H

#include <stdbool.h>

typedef struct {
    double io_ms;       // Đọc file đầu vào + ghi file đầu ra
    double init_ms;     // Khởi tạo: dựng cây Huffman, sinh bảng mã, cấp phát/giải phóng bộ đệm
    double compute_ms;  // Tính toán chính: đếm tần suất, đo bit + Prefix-Sum + mã hóa / giải mã
    double total_ms;    // Tổng thời gian (io_ms + init_ms + compute_ms)
} HuffmanTiming;

bool compress_file_timed(const char *input_path, const char *output_path,
                         const char *mode, int num_threads,
                         HuffmanTiming *timing);

bool decompress_file_timed(const char *input_path, const char *output_path,
                           bool use_omp, int num_threads,
                           HuffmanTiming *timing);

#endif // HUFFMAN_TIMING_H
