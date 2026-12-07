#include <assert.h>
#include <math.h>
#include <stdio.h>

double compute_dot_product_sequential(
    const double a[], const double b[], size_t n);

double compute_dot_product_parallel(
    const double a[], const double b[], size_t n, int p);

static void check_dot_product(
    const double a[], const double b[], size_t n, double expected)
{
    const double epsilon = 1e-9;
    double sequential = compute_dot_product_sequential(a, b, n);
    assert(fabs(sequential - expected) < epsilon);

    for (int p = 1; p <= 4; p *= 2) {
        double parallel = compute_dot_product_parallel(a, b, n, p);
        assert(fabs(parallel - expected) < epsilon);
    }
}

int main(void)
{
    const double a[] = {1, 2, 3};
    const double b[] = {4, 5, 6};
    check_dot_product(a, b, sizeof a / sizeof a[0], 32.0);

    const double negative_a[] = {-2, 3, -4};
    const double negative_b[] = {5, 2, 1};
    check_dot_product(negative_a, negative_b, 3, -8.0);

    const double zero_a[] = {0, 0, 0};
    const double zero_b[] = {4, 5, 6};
    check_dot_product(zero_a, zero_b, 3, 0.0);

    const double single_a[] = {-7};
    const double single_b[] = {3};
    check_dot_product(single_a, single_b, 1, -21.0);

    const double decimal_a[] = {0.1, -0.3, 0.5};
    const double decimal_b[] = {0.2, 0.4, 0.6};
    check_dot_product(decimal_a, decimal_b, 3, 0.2);

    puts("PASS: cac ca test tich vo huong deu dat");
    return 0;
}
