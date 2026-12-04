#include <stdio.h>
#include <omp.h>

double compute_dot_product_sequential(
    const double a[], const double b[], size_t n);

double compute_dot_product_parallel(
    const double a[], const double b[], size_t n, int p);

#ifndef DOT_PRODUCT_NO_MAIN
int main() {
    double a[] = {1.0, 2.0, 3.0};
    double b[] = {4.0, 5.0, 6.0};
    size_t n = sizeof(a) / sizeof(a[0]);
    double result_seq = compute_dot_product_sequential(a, b, n);
    double result_par = compute_dot_product_parallel(a, b, n, 3);
    printf("Tich vo huong tuan tu: %.2f\n", result_seq);
    printf("Tich vo huong song song: %.2f", result_par);
    return 0;
}
#endif

/**
 * @brief Tính tích vô hướng của hai vector bằng phương pháp tuần tự.
 *
 * @param a Mảng vector thứ nhất, có n phần tử.
 * @param b Mảng vector thứ hai, có n phần tử.
 * @param n Kích thước của mảng vector
 * @return Tổng a[i] * b[i], với i từ 0 đến n - 1.
 */
double compute_dot_product_sequential(const double a[], const double b[], size_t n)
{
    double result = 0.0;
    for (size_t i = 0; i < n; i++) {
        result += a[i] * b[i];
    }
    return result;
}

/**
 * @brief Tính tích vô hướng của hai vector bằng phương pháp song song.
 *
 * @param a Mảng vector thứ nhất, có n phần tử.
 * @param b Mảng vector thứ hai, có n phần tử.
 * @param n Kích thước của mảng vector
 * @param p Số luồng thực thi
 * @return Tổng a[i] * b[i], với i từ 0 đến n - 1.
 */
double compute_dot_product_parallel(
    const double a[], const double b[], size_t n, int p)
{
    double result = 0.0;
    #pragma omp parallel for num_threads(p) shared(a, b) reduction(+:result)
    for (size_t i = 0; i < n; i++) {
        result += a[i] * b[i];
    }
    return result;
}