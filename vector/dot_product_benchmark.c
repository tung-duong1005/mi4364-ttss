#include "dot_product.h"
#include <omp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    size_t N;
  double init, compute, total;
  int is_parallel; // 0: tuần tự   1: song song
  double result;
  int num_threads;
} Sample;

int append_sample_to_csv(const char *filename, const Sample *s);

Sample run_once(const double *a, const double *b, const size_t N,
                int num_threads, double init);

int main() {
    const size_t N = 10000000;
    int num_threads = 1;

    double t0 = omp_get_wtime();
    double *a = (double *)malloc(N * sizeof(double));
    double *b = (double *)malloc(N * sizeof(double));
        if (a == NULL || b == NULL) {
            printf("Lỗi: Không đủ bộ nhớ RAM!");
            free(a);
            free(b);
            return 1;
        }
    for (size_t i = 0; i < N; i++) {
        a[i] = (i % 100) * 0.01;
        b[i] = (i % 37) * 0.02;
    }
    double t1 = omp_get_wtime();
    double init = t1 - t0;

    volatile double warmup = compute_dot_product_parallel(a, b, N, num_threads);
    (void)warmup;

    Sample s = run_once(a, b, N, num_threads, init);
    free(a);
    free(b);
    if(append_sample_to_csv("sample.csv", &s) != 0) {
        printf("Không thể mở file CSV!");
    }
    return 0;
}


Sample run_once(const double *a, const double *b, const size_t N,
                int num_threads, double init) {
  Sample s;
  s.N = N;
  s.init = init;

  if (num_threads <= 1) {
    printf("Chương trình chạy tuần tự.");
    s.is_parallel = 0;
    s.num_threads = 1;
    double t1 = omp_get_wtime();
    s.result = compute_dot_product_sequential(a, b, N);
    double t2 = omp_get_wtime();
    s.compute = t2 - t1;
  } else {
    printf("Chương trình chạy song song %d luồng.", num_threads);
    s.is_parallel = 1;
    s.num_threads = num_threads;
    double t1 = omp_get_wtime();
    s.result = compute_dot_product_parallel(a, b, N, num_threads);
    double t2 = omp_get_wtime();
    s.compute = t2 - t1;
  }
  s.total = s.init + s.compute;
  return s;
}

int append_sample_to_csv(const char *filename, const Sample *s) {
  FILE *fp = fopen(filename, "a");
  if (!fp) {
    return -1;
  }
  fseek(fp, 0, SEEK_END);
  if (ftell(fp) == 0) {
    fprintf(
        fp,
        "n,mode,threads,init_time,compute_time,total_time,result\n");
  }
  fprintf(fp, "%zu,%s,%d,%.9f,%.9f,%.9f,%.6f\n", s->N,
          s->is_parallel ? "par" : "seq", s->num_threads, s->init,
          s->compute, s->total, s->result);
  fclose(fp);
  return 0;
}
