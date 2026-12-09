#include "unishop/product.h"

#include <string.h>
#include <limits.h>
#include <ctype.h>

int us_product_init(us_product_t *product, const char *sku,
                    const char *name, int64_t price_cents,
                    int stock) {
    if (!product || !sku || !name ||
        stock < 0 || price_cents < 0) {
        return US_ERR_ARGUMENT;
    }

    if (strlen(sku) >= US_SKU_MAX ||
        strlen(name) >= US_NAME_MAX) {
        return US_ERR_RANGE;
    }

    while (isspace((unsigned char)*sku)) {
        sku++;
    }

    size_t len = strlen(sku);

    while (len > 0 && isspace((unsigned char)sku[len - 1])) {
        len--;
    }

    if (len == 0) {
        return US_ERR_ARGUMENT;
    }

    for (size_t i = 0; i < len; i++) {
        product->sku[i] = (char)toupper((unsigned char)sku[i]);
    }

    product->sku[len] = '\0';

    strcpy(product->name, name);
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
    if (!product || quantity < 0) {
        return US_ERR_ARGUMENT;
    }

    if (product->stock > INT_MAX - quantity) {
        return US_ERR_RANGE;
    }

    product->stock += quantity;
 
   return US_OK;
}
