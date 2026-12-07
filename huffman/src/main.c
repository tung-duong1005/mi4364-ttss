#include "huffman.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// 1. ĐỌC THAM SỐ DÒNG LỆNH
// ============================================================================

static void print_usage(FILE *stream, const char *program) {
    fprintf(stream, "Cach dung\n"
                    "  %s compress <input> <output.huf> seq\n"
                    "  %s compress <input> <output.huf> omp [so_luong]\n"
                    "  %s decompress <input.huf> <output> [seq|omp [so_luong]]\n",
            program, program, program);
}

static bool parse_num_threads(const char *text, int *num_threads) {
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE
        || value < 1 || value > INT_MAX) {
        return false;
    }

    *num_threads = (int)value;
    return true;
}

// ============================================================================
// 2. CHẠY NÉN HOẶC GIẢI NÉN
// ============================================================================

int main(int argc, char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_usage(stdout, argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc < 4 || argc > 6) {
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    bool compressing = strcmp(argv[1], "compress") == 0;
    bool decompressing = strcmp(argv[1], "decompress") == 0;
    const char *mode = argc >= 5 ? argv[4] : "seq";
    bool use_omp = strcmp(mode, "omp") == 0;
    int num_threads = 0;

    if ((!compressing && !decompressing) || (compressing && argc < 5)
        || (!use_omp && strcmp(mode, "seq") != 0)
        || (argc == 6 && (!use_omp || !parse_num_threads(argv[5], &num_threads)))) {
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    bool ok;
    if (compressing) {
        ok = compress_file(argv[2], argv[3], mode, num_threads);
    }
    else if (use_omp) {
        ok = decompress_file_omp(argv[2], argv[3], num_threads);
    }
    else {
        ok = decompress_file(argv[2], argv[3]);
    }

    if (!ok) {
        fprintf(stderr, "Khong %s duoc %s sang %s\n",
                compressing ? "nen" : "giai nen", argv[2], argv[3]);
    }
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
