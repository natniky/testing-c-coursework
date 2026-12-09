#include "unishop/pricing.h"

#include <string.h>

static int64_t round_percent(int64_t value, int rate) {
    return (value / 10000) * rate +
           ((value % 10000) * rate + 5000) / 10000;
}

int us_calculate_total(const us_cart_t *cart,
                       const char *coupon, int vip,
                       int tax_basis_points,
                       us_price_t *out) {
    int64_t discounted;

    if (!cart || !out || tax_basis_points < 0 ||
        tax_basis_points > 10000) {
        return US_ERR_ARGUMENT;
    }

    out->subtotal = us_cart_subtotal(cart);
    out->discount = 0;

    if (coupon && strcmp(coupon, "SAVE10") == 0 &&
        out->subtotal >= 10000) {
        out->discount = round_percent(out->subtotal, 1000);
    } else if (coupon && strcmp(coupon, "FIXED5") == 0) {
        out->discount = 500;
    }

    if (out->discount > out->subtotal) {
        out->discount = out->subtotal;
    }

    discounted = out->subtotal - out->discount;

    if (vip) {
        out->discount += round_percent(discounted, 500);
    }

    discounted = out->subtotal - out->discount;

    out->tax = round_percent(discounted, tax_basis_points);
    out->shipping = discounted >= 5000 ? 0 : 499;

    if (discounted > INT64_MAX - out->tax ||
        discounted + out->tax > INT64_MAX - out->shipping) {
        return US_ERR_RANGE;
    }

    out->total = discounted + out->tax + out->shipping;

    return US_OK;
}
