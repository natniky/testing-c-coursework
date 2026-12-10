#include "unishop/pricing.h"

#include <string.h>

int us_calculate_total(const us_cart_t *cart, const char *coupon, int vip,
                       int tax_basis_points, us_price_t *out) {
    int64_t discounted;
    us_price_t price = {0};
    if (!cart || !out || tax_basis_points < 0 || tax_basis_points > 10000) {
        return US_ERR_ARGUMENT;
    }
    price.subtotal = us_cart_subtotal(cart);
    if (price.subtotal < 0) {
        return US_ERR_RANGE;
    }
    if (coupon && strcmp(coupon, "SAVE10") == 0 && price.subtotal > 10000) {
        price.discount += price.subtotal / 10;
    } else if (coupon && strcmp(coupon, "FIXED5") == 0) {
        price.discount += 500;
    }
    if (vip) {
        price.discount += price.subtotal / 20;
    }
    if (price.discount > price.subtotal) {
        price.discount = price.subtotal;
    }
    discounted = price.subtotal - price.discount;
    price.tax = (discounted / 10000) * tax_basis_points +
                (discounted % 10000) * tax_basis_points / 10000;
    price.shipping = discounted > 5000 ? 0 : 499;
    if (price.tax > INT64_MAX - discounted - price.shipping) {
        return US_ERR_RANGE;
    }
    price.total = discounted + price.tax + price.shipping;
    *out = price;
    return US_OK;
}
