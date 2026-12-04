#include <stddef.h>
#include <stdio.h>
#include <omp.h>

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
