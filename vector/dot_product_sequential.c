#include <stdio.h>

double compute_dot_product_sequential(
    const double a[], const double b[], size_t n);

int main() {
    double a[] = {1.0, 2.0, 3.0};
    double b[] = {4.0, 5.0, 6.0};
    size_t n = sizeof(a) / sizeof(a[0]);
    double result = compute_dot_product_sequential(a, b, n);
    printf("Tich vo huong: %.2f", result);
    return 0;
}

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
    for (int i = 0; i < n; i++) {
        result += a[i] * b[i];
    }
    return result;
}