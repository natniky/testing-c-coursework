#include "unishop/product.h"

#include <limits.h>
#include <string.h>

int us_product_init(us_product_t *product, const char *sku, const char *name,
                    int64_t price_cents, int stock) {
    if (!product || !sku || !name || stock < 0 || price_cents < 0 || !*sku || !*name ||
        strlen(sku) >= US_SKU_MAX || strlen(name) >= US_NAME_MAX) {
        return US_ERR_ARGUMENT;
    }
    us_product_t value = {0};
    strcpy(value.sku, sku);
    strcpy(value.name, name);
    *product = value;
    product->price_cents = price_cents;
    product->stock = stock;
    return US_OK;
}

int us_product_reserve(us_product_t *product, int quantity) {
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > product->stock) {
        return US_ERR_STOCK;
    }
    product->stock -= quantity;
    return US_OK;
}

int us_product_release(us_product_t *product, int quantity) {
    if (!product || quantity < 0 || product->stock < 0) {
        return US_ERR_ARGUMENT;
    }
    if (quantity > INT_MAX - product->stock) {
        return US_ERR_RANGE;
    }
    product->stock += quantity;
    return US_OK;
}
