#include "unishop/order.h"

#include <limits.h>
#include <string.h>

int us_order_create(us_order_t *order, unsigned id, const char *username,
                    us_cart_t *cart, const char *coupon, int vip, int tax_basis_points) {
    size_t i;
    int rc;
    us_order_t pending = {0};
    if (!order || !username || !*username || strlen(username) >= US_USER_MAX || !cart || !cart->count) {
        return US_ERR_ARGUMENT;
    }
    rc = us_calculate_total(cart, coupon, vip, tax_basis_points, &pending.price);
    if (rc != US_OK) {
        return rc;
    }
    for (i = 0; i < cart->count; ++i) {
        rc = us_product_reserve(cart->lines[i].product, cart->lines[i].quantity);
        if (rc != US_OK) {
            while (i > 0) {
                --i;
                us_product_release(cart->lines[i].product, cart->lines[i].quantity);
            }
            return rc;
        }
    }
    pending.id = id;
    strcpy(pending.username, username);
    pending.cart = *cart;
    pending.status = US_ORDER_NEW;
    us_cart_clear(cart);
    *order = pending;
    return US_OK;
}

int us_order_pay(us_order_t *order) {
    if (!order) {
        return US_ERR_ARGUMENT;
    }
    if (order->status != US_ORDER_NEW) {
        return US_ERR_STATE;
    }
    order->status = US_ORDER_PAID;
    return US_OK;
}

int us_order_ship(us_order_t *order) {
    if (!order || order->status != US_ORDER_PAID) {
        return US_ERR_STATE;
    }
    order->status = US_ORDER_SHIPPED;
    return US_OK;
}

int us_order_cancel(us_order_t *order) {
    size_t i;
    if (!order || order->status != US_ORDER_NEW) {
        return US_ERR_STATE;
    }
    for (i = 0; i < order->cart.count; ++i) {
        const us_cart_line_t *line = &order->cart.lines[i];
        int64_t stock = line->product->stock;
        for (size_t j = 0; j <= i; ++j) {
            if (order->cart.lines[j].product == line->product) {
                stock += order->cart.lines[j].quantity;
            }
        }
        if (stock > INT_MAX) {
            return US_ERR_RANGE;
        }
    }
    for (i = 0; i < order->cart.count; ++i) {
        us_product_release(order->cart.lines[i].product, order->cart.lines[i].quantity);
    }
    order->status = US_ORDER_CANCELLED;
    return US_OK;
}
