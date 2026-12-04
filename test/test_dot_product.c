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

    puts("PASS: cac ca test tich vo huong deu dat");
    return 0;
}
