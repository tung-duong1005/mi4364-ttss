#include "huffman.h"
#include <stdio.h>
#include <stdlib.h>

#define HUFFMAN_HEADER_SIZE (8u * (1u + 256u))

typedef struct {
    const char *name;
    const uint8_t *input;
    size_t input_size;
    const uint8_t *archive;
    size_t archive_size;
} TestCase;

// ============================================================================
// 1. TẠO FILE TEST VÀ SO SÁNH NỘI DUNG
// ============================================================================

static bool create_test_file(const char *path) {
    // Chế độ wb x ghi nhị phân và báo lỗi nếu file đã tồn tại.
    FILE *file = fopen(path, "wbx");
    if (!file) return false;
    if (fclose(file) == 0) return true;

    remove(path);
    return false;
}

static bool write_fixture(const char *path, const uint8_t *data, size_t size) {
    FILE *file = fopen(path, "wb");
    if (!file) return false;

    bool ok = size == 0 || fwrite(data, 1, size, file) == size;
    if (fclose(file) != 0) ok = false;
    return ok;
}

static bool file_matches(const char *path, const uint8_t *expected, size_t size) {
    FILE *file = fopen(path, "rb");
    if (!file) return false;

    bool ok = true;
    for (size_t i = 0; i < size; i++) {
        if (fgetc(file) != expected[i]) {
            ok = false;
            break;
        }
    }

    if (ok) ok = fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0) ok = false;
    return ok;
}

// ============================================================================
// 2. CHẠY NÉN VÀ GIẢI NÉN CHO CẢ HAI CHẾ ĐỘ
// ============================================================================

static bool check_round_trip(const TestCase *test, const char *mode,
                             const char *input, const char *archive,
                             const char *output) {
    if (!compress_file(input, archive, mode, 4)) return false;
    if (test->archive && !file_matches(archive, test->archive, test->archive_size)) {
        return false;
    }
    if (!decompress_file(archive, output)) return false;
    if (!file_matches(output, test->input, test->input_size)) return false;

    const int thread_counts[] = {1, 3, 8};
    for (size_t i = 0; i < sizeof(thread_counts) / sizeof(thread_counts[0]); i++) {
        if (!decompress_file_omp(archive, output, thread_counts[i])) return false;
        if (!file_matches(output, test->input, test->input_size)) return false;
    }
    return true;
}

static bool check_bad_padding(const char *archive, const char *output) {
    const uint8_t bad_archive[HUFFMAN_HEADER_SIZE + 1] = {
        [0] = 1, [8 + 8 * 'A'] = 1, [HUFFMAN_HEADER_SIZE] = 0x01
    };
    const uint8_t previous_data[] = {0x42};

    return write_fixture(archive, bad_archive, sizeof(bad_archive))
        && write_fixture(output, previous_data, sizeof(previous_data))
        && !decompress_file(archive, output)
        && !decompress_file_omp(archive, output, 4)
        && file_matches(output, previous_data, sizeof(previous_data));
}

int main(void) {
    const uint8_t single[] = {'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A'};
    const uint8_t alternating[] = {'A', 'B', 'A', 'B', 'A', 'B', 'A', 'B'};
    const uint8_t binary[] = {0x00, 0xff, 0x0a, 0x0d, 0x80, 0x00, 0x7f};
    const uint8_t empty_archive[HUFFMAN_HEADER_SIZE] = {0};

    // 9 ký hiệu A có mã 0, ghi thành hai byte 0 sau header.
    const uint8_t single_archive[HUFFMAN_HEADER_SIZE + 2] = {
        [0] = 9, [8 + 8 * 'A'] = 9
    };

    // A và B đồng tần suất. Theo thứ tự byte, A lấy mã 0 và B lấy mã 1.
    const uint8_t alternating_archive[HUFFMAN_HEADER_SIZE + 1] = {
        [0] = 8, [8 + 8 * 'A'] = 4, [8 + 8 * 'B'] = 4,
        [HUFFMAN_HEADER_SIZE] = 0x55
    };

    const TestCase tests[] = {
        {"file rong", NULL, 0, empty_archive, sizeof(empty_archive)},
        {"9 byte A", single, sizeof(single), single_archive, sizeof(single_archive)},
        {"dong tan suat va thu tu bit", alternating, sizeof(alternating),
         alternating_archive, sizeof(alternating_archive)},
        {"du lieu nhi phan", binary, sizeof(binary), NULL, 0}
    };
    const char *modes[] = {"seq", "omp"};
    const char *paths[] = {"huffman_test_input.bin", "huffman_test_archive.huf",
                           "huffman_test_output.bin"};
    size_t created = 0;

    while (created < sizeof(paths) / sizeof(paths[0])) {
        if (!create_test_file(paths[created])) break;
        created++;
    }

    bool success = created == sizeof(paths) / sizeof(paths[0]);
    if (success) {
        for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
            if (!write_fixture(paths[0], tests[i].input, tests[i].input_size)) {
                fprintf(stderr, "FAIL %s (ghi dau vao)\n", tests[i].name);
                success = false;
                continue;
            }

            for (size_t j = 0; j < sizeof(modes) / sizeof(modes[0]); j++) {
                bool passed = check_round_trip(&tests[i], modes[j],
                                               paths[0], paths[1], paths[2]);
                printf("%s %s (%s)\n", passed ? "PASS" : "FAIL",
                       tests[i].name, modes[j]);
                if (!passed) success = false;
            }
        }
        bool passed = check_bad_padding(paths[1], paths[2]);
        printf("%s bit dem sai (seq va omp)\n", passed ? "PASS" : "FAIL");
        if (!passed) success = false;
    }
    else {
        fprintf(stderr, "Khong tao duoc file test %s\n", paths[created]);
    }

    while (created > 0) {
        created--;
        if (remove(paths[created]) != 0) success = false;
    }
    return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
