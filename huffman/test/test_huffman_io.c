#include "huffman.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HUFFMAN_FIXED_HEADER_SIZE (8u * (1u + 256u) + 8u)  // 2.064 byte
#define HUFFMAN_DEFAULT_CHUNK_SIZE 65536u                  // 64 KiB
#define MULTI_CHUNK_TEST_SIZE 200000u                      // 4 khối (3×65536 + 3392)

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

static void put_u32_le(uint8_t *buf, uint32_t value) {
    for (size_t i = 0; i < 4; i++) {
        buf[i] = (uint8_t)(value >> (8 * i));
    }
}

static void put_u64_le(uint8_t *buf, uint64_t value) {
    for (size_t i = 0; i < 8; i++) {
        buf[i] = (uint8_t)(value >> (8 * i));
    }
}

static bool create_test_file(const char *path) {
    // Chế độ wbx ghi nhị phân và báo lỗi nếu file đã tồn tại.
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

static bool files_equal(const char *path_a, const char *path_b) {
    FILE *fa = fopen(path_a, "rb");
    FILE *fb = fopen(path_b, "rb");
    if (!fa || !fb) {
        if (fa) fclose(fa);
        if (fb) fclose(fb);
        return false;
    }

    bool ok = true;
    for (;;) {
        int ca = fgetc(fa);
        int cb = fgetc(fb);
        if (ca != cb) {
            ok = false;
            break;
        }
        if (ca == EOF) break;
    }

    if (ferror(fa) || ferror(fb)) ok = false;
    if (fclose(fa) != 0 || fclose(fb) != 0) ok = false;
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

static bool check_multi_chunk(const char *input, const char *arch_seq,
                              const char *arch_omp, const char *output) {
    uint8_t *buf = malloc(MULTI_CHUNK_TEST_SIZE);
    if (!buf) return false;

    // Sinh dữ liệu nhị phân pha văn bản lặp có phân bố lệch (4 khối).
    uint32_t state = 4364u;
    for (size_t i = 0; i < MULTI_CHUNK_TEST_SIZE; i++) {
        if ((i & 3u) == 0u) {
            buf[i] = (uint8_t)('a' + (i % 5u));
        }
        else {
            state = state * 1664525u + 1013904223u;
            buf[i] = (uint8_t)(state >> 24);
        }
    }

    bool ok = write_fixture(input, buf, MULTI_CHUNK_TEST_SIZE)
        && compress_file(input, arch_seq, "seq", 0);

    const int thread_counts[] = {1, 3, 8};
    for (size_t i = 0; ok && i < sizeof(thread_counts) / sizeof(thread_counts[0]); i++) {
        ok = compress_file(input, arch_omp, "omp", thread_counts[i])
            && files_equal(arch_seq, arch_omp);
    }

    if (ok) {
        ok = decompress_file(arch_seq, output)
            && file_matches(output, buf, MULTI_CHUNK_TEST_SIZE);
    }
    for (size_t i = 0; ok && i < sizeof(thread_counts) / sizeof(thread_counts[0]); i++) {
        ok = decompress_file_omp(arch_seq, output, thread_counts[i])
            && file_matches(output, buf, MULTI_CHUNK_TEST_SIZE);
    }

    free(buf);
    return ok;
}

static bool expect_reject_archive(const uint8_t *bad_data, size_t bad_size,
                                  const char *archive, const char *output) {
    const uint8_t previous_data[] = {0x42};
    return write_fixture(archive, bad_data, bad_size)
        && write_fixture(output, previous_data, sizeof(previous_data))
        && !decompress_file(archive, output)
        && !decompress_file_omp(archive, output, 4)
        && file_matches(output, previous_data, sizeof(previous_data));
}

static bool check_corrupt_cases(const char *archive, const char *output) {
    // 1. Bit đệm khác 0 ở khối đơn (1 byte 'A' -> mã '0', bit cuối bị bật 1).
    uint8_t bad_pad_single[HUFFMAN_FIXED_HEADER_SIZE + 8 + 1] = {0};
    put_u64_le(bad_pad_single + 0, 1);
    put_u64_le(bad_pad_single + 8 + 8 * 'A', 1);
    put_u32_le(bad_pad_single + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(bad_pad_single + 2060, 1);
    put_u64_le(bad_pad_single + 2064, 1);
    bad_pad_single[HUFFMAN_FIXED_HEADER_SIZE + 8] = 0x01;

    // 2. Bit đệm khác 0 ở khối đầu trong file 2 khối (block_raw_size = 4, 8 byte 'A').
    uint8_t bad_pad_mid[HUFFMAN_FIXED_HEADER_SIZE + 16 + 2] = {0};
    put_u64_le(bad_pad_mid + 0, 8);
    put_u64_le(bad_pad_mid + 8 + 8 * 'A', 8);
    put_u32_le(bad_pad_mid + 2056, 4);
    put_u32_le(bad_pad_mid + 2060, 2);
    put_u64_le(bad_pad_mid + 2064, 4);
    put_u64_le(bad_pad_mid + 2072, 4);
    bad_pad_mid[HUFFMAN_FIXED_HEADER_SIZE + 16] = 0x08;  // bit đệm sai ở khối 0
    bad_pad_mid[HUFFMAN_FIXED_HEADER_SIZE + 17] = 0x00;

    // 3. Dư 1 byte rác ở cuối file nén hợp lệ.
    uint8_t trailing[HUFFMAN_FIXED_HEADER_SIZE + 8 + 2] = {0};
    put_u64_le(trailing + 0, 1);
    put_u64_le(trailing + 8 + 8 * 'A', 1);
    put_u32_le(trailing + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(trailing + 2060, 1);
    put_u64_le(trailing + 2064, 1);
    trailing[HUFFMAN_FIXED_HEADER_SIZE + 8] = 0x00;
    trailing[HUFFMAN_FIXED_HEADER_SIZE + 9] = 0x00;

    // 4. Bị cắt cụt payload (thiếu 1 byte).
    uint8_t truncated[HUFFMAN_FIXED_HEADER_SIZE + 8] = {0};
    put_u64_le(truncated + 0, 1);
    put_u64_le(truncated + 8 + 8 * 'A', 1);
    put_u32_le(truncated + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(truncated + 2060, 1);
    put_u64_le(truncated + 2064, 1);

    // 5. Sai block_bit_length trong header (khai báo 2 bit cho 1 ký tự 'A' dài 1 bit).
    uint8_t bad_bitlen[HUFFMAN_FIXED_HEADER_SIZE + 8 + 1] = {0};
    put_u64_le(bad_bitlen + 0, 1);
    put_u64_le(bad_bitlen + 8 + 8 * 'A', 1);
    put_u32_le(bad_bitlen + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(bad_bitlen + 2060, 1);
    put_u64_le(bad_bitlen + 2064, 2);

    return expect_reject_archive(bad_pad_single, sizeof(bad_pad_single), archive, output)
        && expect_reject_archive(bad_pad_mid, sizeof(bad_pad_mid), archive, output)
        && expect_reject_archive(trailing, sizeof(trailing), archive, output)
        && expect_reject_archive(truncated, sizeof(truncated), archive, output)
        && expect_reject_archive(bad_bitlen, sizeof(bad_bitlen), archive, output);
}

int main(void) {
    const uint8_t single[] = {'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A'};
    const uint8_t alternating[] = {'A', 'B', 'A', 'B', 'A', 'B', 'A', 'B'};
    const uint8_t binary[] = {0x00, 0xff, 0x0a, 0x0d, 0x80, 0x00, 0x7f};
    const uint8_t empty_archive[HUFFMAN_FIXED_HEADER_SIZE] = {0};

    // 9 ký hiệu A có mã 0 (9 bit): header 2064B + bit_len[0]=9 (8B) + payload 00 00 (2B) = 2074B.
    uint8_t single_archive[HUFFMAN_FIXED_HEADER_SIZE + 8 + 2] = {0};
    put_u64_le(single_archive + 0, 9);
    put_u64_le(single_archive + 8 + 8 * 'A', 9);
    put_u32_le(single_archive + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(single_archive + 2060, 1);
    put_u64_le(single_archive + 2064, 9);

    // A và B đồng tần suất (8 bit): A=0, B=1 -> payload 0x55, tổng 2073B.
    uint8_t alternating_archive[HUFFMAN_FIXED_HEADER_SIZE + 8 + 1] = {0};
    put_u64_le(alternating_archive + 0, 8);
    put_u64_le(alternating_archive + 8 + 8 * 'A', 4);
    put_u64_le(alternating_archive + 8 + 8 * 'B', 4);
    put_u32_le(alternating_archive + 2056, HUFFMAN_DEFAULT_CHUNK_SIZE);
    put_u32_le(alternating_archive + 2060, 1);
    put_u64_le(alternating_archive + 2064, 8);
    alternating_archive[HUFFMAN_FIXED_HEADER_SIZE + 8] = 0x55;

    const TestCase tests[] = {
        {"file rong", NULL, 0, empty_archive, sizeof(empty_archive)},
        {"9 byte A", single, sizeof(single), single_archive, sizeof(single_archive)},
        {"dong tan suat va thu tu bit", alternating, sizeof(alternating),
         alternating_archive, sizeof(alternating_archive)},
        {"du lieu nhi phan", binary, sizeof(binary), NULL, 0}
    };
    const char *modes[] = {"seq", "omp"};
    const char *paths[] = {
        "huffman_test_input.bin",
        "huffman_test_archive_seq.huf",
        "huffman_test_archive_omp.huf",
        "huffman_test_output.bin"
    };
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
                                               paths[0], paths[1], paths[3]);
                printf("%s %s (%s)\n", passed ? "PASS" : "FAIL",
                       tests[i].name, modes[j]);
                if (!passed) success = false;
            }
        }

        bool mc_ok = check_multi_chunk(paths[0], paths[1], paths[2], paths[3]);
        printf("%s du lieu da khoi 200 KB (seq == omp 1/3/8 luong)\n",
               mc_ok ? "PASS" : "FAIL");
        if (!mc_ok) success = false;

        bool bad_ok = check_corrupt_cases(paths[1], paths[3]);
        printf("%s 5 ca loi file hong (bit dem don/giua, du byte, cat cut, sai bit_len)\n",
               bad_ok ? "PASS" : "FAIL");
        if (!bad_ok) success = false;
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
