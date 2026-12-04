#ifndef DOT_PRODUCT_H
#define DOT_PRODUCT_H

#include <stddef.h>

double compute_dot_product_sequential(const double a[], const double b[], size_t n);
double compute_dot_product_parallel(
    const double a[], const double b[], size_t n, int p);

#endif
