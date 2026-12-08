#include "dot_product.h"
#include <errno.h>
#include <limits.h>
#include <omp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    size_t N;
    double init, compute, total;
    int is_parallel; // 0: tuần tự, 1: song song
    double result;
    int num_threads;
} Sample;

int append_sample_to_csv(const char *filename, const Sample *s);

Sample run_once(const double *a, const double *b, const size_t N,
                int num_threads, double init);

static int parse_number(const char *text, unsigned long long max,
                        unsigned long long *value)
{
    if (text[0] < '0' || text[0] > '9') {
        return 0;
    }
    char *end;
    errno = 0;
    unsigned long long number = strtoull(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || number > max) {
        return 0;
    }
    *value = number;
    return 1;
}

int main(int argc, char *argv[])
{
    unsigned long long size = 10000000;
    unsigned long long threads = 0;
    if (argc > 3 ||
        (argc >= 2 && (!parse_number(argv[1], SIZE_MAX / sizeof(double), &size)
                      || size == 0)) ||
        (argc == 3 && !parse_number(argv[2], INT_MAX, &threads))) {
        fprintf(stderr, "Cach dung: %s [so_phan_tu [so_luong]] (0 = tuan tu)\n",
                argv[0]);
        return EXIT_FAILURE;
    }
    const size_t N = (size_t)size;
    const int num_threads = (int)threads;

    double t0 = omp_get_wtime();
    double *a = malloc(N * sizeof *a);
    double *b = malloc(N * sizeof *b);
    if (a == NULL || b == NULL) {
        fprintf(stderr, "Lỗi: Không đủ bộ nhớ RAM!\n");
        free(a);
        free(b);
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < N; i++) {
        a[i] = (i % 100) * 0.01;
        b[i] = (i % 37) * 0.02;
    }
    double t1 = omp_get_wtime();
    double init = t1 - t0;

    volatile double warmup = num_threads == 0
        ? compute_dot_product_sequential(a, b, N)
        : compute_dot_product_parallel(a, b, N, num_threads);
    (void)warmup;

    Sample s = run_once(a, b, N, num_threads, init);
    free(a);
    free(b);
    if (append_sample_to_csv("sample.csv", &s) != 0) {
        fprintf(stderr, "Không thể ghi file CSV!\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

Sample run_once(const double *a, const double *b, const size_t N,
                int num_threads, double init)
{
    Sample s;
    s.N = N;
    s.init = init;

    if (num_threads == 0) {
        printf("Chương trình chạy tuần tự.\n");
        s.is_parallel = 0;
        s.num_threads = 1;
        double t1 = omp_get_wtime();
        s.result = compute_dot_product_sequential(a, b, N);
        s.compute = omp_get_wtime() - t1;
    } else {
        printf("Chương trình chạy song song %d luồng.\n", num_threads);
        s.is_parallel = 1;
        s.num_threads = num_threads;
        double t1 = omp_get_wtime();
        s.result = compute_dot_product_parallel(a, b, N, num_threads);
        s.compute = omp_get_wtime() - t1;
    }
    s.total = s.init + s.compute;
    return s;
}

int append_sample_to_csv(const char *filename, const Sample *s)
{
    FILE *fp = fopen(filename, "a");
    if (!fp) {
        return -1;
    }
    long position;
    int ok = fseek(fp, 0, SEEK_END) == 0 && (position = ftell(fp)) >= 0;
    if (ok && position == 0) {
        ok = fputs("n,mode,threads,init_time,compute_time,total_time,result\n",
                   fp) != EOF;
    }
    if (ok) {
        ok = fprintf(fp, "%zu,%s,%d,%.9f,%.9f,%.9f,%.6f\n", s->N,
                     s->is_parallel ? "par" : "seq", s->num_threads, s->init,
                     s->compute, s->total, s->result) >= 0;
    }
    return fclose(fp) == 0 && ok ? 0 : -1;
}
