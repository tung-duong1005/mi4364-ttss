/*
 * huffman_bench.c — Chuong trinh do benchmark C11 + OpenMP cho du an Huffman.
 *
 * Lien ket truc tiep voi src/huffman_core.c va src/huffman_io.c.
 * Ho tro do 3 tac vu va tach thoi gian thanh 3 thanh phan (io_ms, init_ms, compute_ms):
 *   - count_freq : do thoi gian tinh toan thuan tren RAM (io_ms=0, init_ms=0, compute_ms=total_ms)
 *   - compress   : do compress_file_timed (I/O doc+ghi, khoi tao cay/bo dem, tinh toan dem+ma hoa)
 *   - decompress : do decompress_file_timed (I/O doc+ghi, khoi tao cay/bo dem, tinh toan giai ma)
 */

#include "huffman.h"
#include "huffman_timing.h"
#include <errno.h>
#include <limits.h>
#include <omp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define IO_BUF_SIZE (1024u * 1024u)

static double now_seconds(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
#else
    return omp_get_wtime();
#endif
}

static bool read_all_file(const char *path, uint8_t **data_out, size_t *size_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long len = ftell(f);
    if (len < 0) {
        fclose(f);
        return false;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    size_t sz = (size_t)len;
    uint8_t *buf = sz > 0 ? (uint8_t *)malloc(sz) : NULL;
    if (sz > 0 && !buf) {
        fclose(f);
        return false;
    }

    size_t got = sz > 0 ? fread(buf, 1, sz, f) : 0;
    bool ok = (got == sz) && !ferror(f);
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        free(buf);
        return false;
    }

    *data_out = buf;
    *size_out = sz;
    return true;
}

static bool get_file_size(const char *path, uint64_t *size_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long len = ftell(f);
    fclose(f);
    if (len < 0) return false;
    *size_out = (uint64_t)len;
    return true;
}

static bool files_equal(const char *path_a, const char *path_b) {
    FILE *fa = fopen(path_a, "rb");
    FILE *fb = fopen(path_b, "rb");
    if (!fa || !fb) {
        if (fa) fclose(fa);
        if (fb) fclose(fb);
        return false;
    }

    uint8_t *ba = (uint8_t *)malloc(IO_BUF_SIZE);
    uint8_t *bb = (uint8_t *)malloc(IO_BUF_SIZE);
    if (!ba || !bb) {
        free(ba);
        free(bb);
        fclose(fa);
        fclose(fb);
        return false;
    }

    bool equal = true;
    for (;;) {
        size_t na = fread(ba, 1, IO_BUF_SIZE, fa);
        size_t nb = fread(bb, 1, IO_BUF_SIZE, fb);
        if (na != nb || (na > 0 && memcmp(ba, bb, na) != 0)) {
            equal = false;
            break;
        }
        if (na == 0) {
            if (ferror(fa) || ferror(fb)) equal = false;
            break;
        }
    }

    free(ba);
    free(bb);
    fclose(fa);
    fclose(fb);
    return equal;
}

static int measure_actual_threads(bool use_omp, int requested) {
    if (!use_omp) return 1;
    int t = requested > 0 ? requested : omp_get_max_threads();
    int actual = 1;
    #pragma omp parallel num_threads(t)
    {
        #pragma omp single
        {
            actual = omp_get_num_threads();
        }
    }
    return actual;
}

static bool parse_int_arg(const char *s, int *out, int min_val) {
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || errno == ERANGE || v < min_val || v > INT_MAX) {
        return false;
    }
    *out = (int)v;
    return true;
}

static void print_info_json(void) {
#if defined(__clang__)
    const char *compiler = "clang";
#elif defined(__GNUC__)
    const char *compiler = "gcc";
#elif defined(_MSC_VER)
    const char *compiler = "msvc";
#else
    const char *compiler = "unknown";
#endif

#ifdef _OPENMP
    int openmp_spec = _OPENMP;
#else
    int openmp_spec = 0;
#endif

    printf("{\"compiler\":\"%s\",\"openmp_spec\":%d,\"omp_num_procs\":%d,\"omp_max_threads\":%d}\n",
           compiler, openmp_spec, omp_get_num_procs(), omp_get_max_threads());
}

static void print_result_json(const char *op, const char *mode, int req_threads,
                              int actual_threads, uint64_t input_bytes,
                              uint64_t output_bytes, bool verified,
                              const HuffmanTiming *timings, int runs) {
    printf("{\"operation\":\"%s\",\"mode\":\"%s\",\"requested_threads\":%d,"
           "\"actual_threads\":%d,\"input_bytes\":%llu,\"output_bytes\":%llu,"
           "\"verified\":%s,\"timings\":[",
           op, mode, req_threads, actual_threads,
           (unsigned long long)input_bytes, (unsigned long long)output_bytes,
           verified ? "true" : "false");
    for (int i = 0; i < runs; i++) {
        printf("%s{\"io_ms\":%.6f,\"init_ms\":%.6f,\"compute_ms\":%.6f,\"total_ms\":%.6f}",
               i == 0 ? "" : ",",
               timings[i].io_ms, timings[i].init_ms,
               timings[i].compute_ms, timings[i].total_ms);
    }
    printf("]}\n");
}

int main(int argc, char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "--info") == 0) {
        print_info_json();
        return EXIT_SUCCESS;
    }

    const char *op = NULL;
    const char *input_path = NULL;
    const char *output_path = NULL;
    const char *ref_path = NULL;
    const char *mode = "seq";
    int req_threads = 1;
    int warmup = 1;
    int runs = 5;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--op") == 0 && i + 1 < argc) {
            op = argv[++i];
        } else if (strcmp(argv[i], "--input") == 0 && i + 1 < argc) {
            input_path = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output_path = argv[++i];
        } else if (strcmp(argv[i], "--reference") == 0 && i + 1 < argc) {
            ref_path = argv[++i];
        } else if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            mode = argv[++i];
        } else if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) {
            if (!parse_int_arg(argv[++i], &req_threads, 1)) {
                fprintf(stderr, "Invalid --threads value\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--warmup") == 0 && i + 1 < argc) {
            if (!parse_int_arg(argv[++i], &warmup, 0)) {
                fprintf(stderr, "Invalid --warmup value\n");
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--runs") == 0 && i + 1 < argc) {
            if (!parse_int_arg(argv[++i], &runs, 1)) {
                fprintf(stderr, "Invalid --runs value\n");
                return EXIT_FAILURE;
            }
        } else {
            fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[i]);
            return EXIT_FAILURE;
        }
    }

    if (!op || !input_path) {
        fprintf(stderr, "Usage: %s --op <count_freq|compress|decompress> --input <path> "
                        "[--output <path>] [--reference <path>] --mode <seq|omp> "
                        "--threads <N> --warmup <W> --runs <R>\n", argv[0]);
        return EXIT_FAILURE;
    }

    bool use_omp = strcmp(mode, "omp") == 0;
    if (!use_omp && strcmp(mode, "seq") != 0) {
        fprintf(stderr, "Mode must be 'seq' or 'omp'\n");
        return EXIT_FAILURE;
    }
    if (!use_omp) req_threads = 1;

    int actual_threads = measure_actual_threads(use_omp, req_threads);
    HuffmanTiming *timings = (HuffmanTiming *)calloc((size_t)runs, sizeof(HuffmanTiming));
    if (!timings) {
        fprintf(stderr, "Out of memory\n");
        return EXIT_FAILURE;
    }

    if (strcmp(op, "count_freq") == 0) {
        uint8_t *data = NULL;
        size_t size = 0;
        if (!read_all_file(input_path, &data, &size)) {
            fprintf(stderr, "Failed to read input file: %s\n", input_path);
            free(timings);
            return EXIT_FAILURE;
        }

        uint64_t ref_freq[256] = {0};
        count_freq_seq(data, size, ref_freq);

        uint64_t freq[256] = {0};
        for (int w = 0; w < warmup; w++) {
            if (use_omp) count_freq_omp(data, size, freq, req_threads);
            else count_freq_seq(data, size, freq);
        }

        bool verified = true;
        for (int r = 0; r < runs; r++) {
            double t0 = now_seconds();
            if (use_omp) count_freq_omp(data, size, freq, req_threads);
            else count_freq_seq(data, size, freq);
            double t1 = now_seconds();
            double elapsed_ms = (t1 - t0) * 1000.0;
            timings[r].io_ms = 0.0;
            timings[r].init_ms = 0.0;
            timings[r].compute_ms = elapsed_ms;
            timings[r].total_ms = elapsed_ms;
            if (memcmp(freq, ref_freq, sizeof(freq)) != 0) {
                verified = false;
            }
        }

        free(data);
        print_result_json(op, mode, req_threads, actual_threads,
                          (uint64_t)size, 0, verified, timings, runs);
        free(timings);
        return verified ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(op, "compress") == 0) {
        if (!output_path) {
            fprintf(stderr, "--output is required for compress\n");
            free(timings);
            return EXIT_FAILURE;
        }
        uint64_t in_bytes = 0;
        if (!get_file_size(input_path, &in_bytes)) {
            fprintf(stderr, "Failed to stat input file: %s\n", input_path);
            free(timings);
            return EXIT_FAILURE;
        }

        for (int w = 0; w < warmup; w++) {
            if (!compress_file_timed(input_path, output_path, mode, req_threads, NULL)) {
                fprintf(stderr, "compress_file warmup failed\n");
                free(timings);
                return EXIT_FAILURE;
            }
        }

        for (int r = 0; r < runs; r++) {
            if (!compress_file_timed(input_path, output_path, mode, req_threads, &timings[r])) {
                fprintf(stderr, "compress_file run %d failed\n", r);
                free(timings);
                return EXIT_FAILURE;
            }
        }

        uint64_t out_bytes = 0;
        if (!get_file_size(output_path, &out_bytes)) {
            fprintf(stderr, "Failed to stat output file: %s\n", output_path);
            free(timings);
            return EXIT_FAILURE;
        }

        bool verified = true;
        if (ref_path) {
            verified = files_equal(output_path, ref_path);
        }

        print_result_json(op, mode, req_threads, actual_threads,
                          in_bytes, out_bytes, verified, timings, runs);
        free(timings);
        return verified ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(op, "decompress") == 0) {
        if (!output_path) {
            fprintf(stderr, "--output is required for decompress\n");
            free(timings);
            return EXIT_FAILURE;
        }
        uint64_t in_bytes = 0;
        if (!get_file_size(input_path, &in_bytes)) {
            fprintf(stderr, "Failed to stat input file: %s\n", input_path);
            free(timings);
            return EXIT_FAILURE;
        }

        for (int w = 0; w < warmup; w++) {
            if (!decompress_file_timed(input_path, output_path, use_omp, req_threads, NULL)) {
                fprintf(stderr, "decompress warmup failed\n");
                free(timings);
                return EXIT_FAILURE;
            }
        }

        for (int r = 0; r < runs; r++) {
            if (!decompress_file_timed(input_path, output_path, use_omp, req_threads, &timings[r])) {
                fprintf(stderr, "decompress run %d failed\n", r);
                free(timings);
                return EXIT_FAILURE;
            }
        }

        uint64_t out_bytes = 0;
        if (!get_file_size(output_path, &out_bytes)) {
            fprintf(stderr, "Failed to stat output file: %s\n", output_path);
            free(timings);
            return EXIT_FAILURE;
        }

        bool verified = true;
        if (ref_path) {
            verified = files_equal(output_path, ref_path);
        }

        print_result_json(op, mode, req_threads, actual_threads,
                          in_bytes, out_bytes, verified, timings, runs);
        free(timings);
        return verified ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    fprintf(stderr, "Unknown --op: %s\n", op);
    free(timings);
    return EXIT_FAILURE;
}
