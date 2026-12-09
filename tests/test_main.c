#include "minitest.h"

#include "unishop/order.h"
#include "unishop/storage.h"
#include <limits.h>
#include "unishop/files.h"

static void test_product_regular_initialization(void) {
    us_product_t product;
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&product, "A-1", "Keyboard", 2000, 5));
    MT_ASSERT_STR_EQ("A-1", product.sku);
    MT_ASSERT_INT_EQ(2000, product.price_cents);
}

static void test_regular_cart_subtotal(void) {
    us_product_t a;
    us_product_t b;
    us_cart_t cart;
    us_product_init(&a, "A", "A", 1000, 5);
    us_product_init(&b, "B", "B", 500, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &a, 2);
    us_cart_add(&cart, &b, 1);
    MT_ASSERT_INT_EQ(2500, us_cart_subtotal(&cart));
}

static void test_regular_total(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;
    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, NULL, 0, 2000, &price));
    MT_ASSERT_INT_EQ(1699, price.total);
}

static void test_product_negative_price(void) {
    us_product_t product;

    int result = us_product_init(&product, "A-1",
                                 "Keyboard", -100, 5);

    MT_ASSERT_TRUE(result != US_OK);
}

static void test_product_reserve_all_stock(void) {
    us_product_t product;

    us_product_init(&product, "A-1", "Keyboard", 2000, 5);

    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&product, 5));
    MT_ASSERT_INT_EQ(0, product.stock);
}

static void test_product_release_negative_quantity(void) {
    us_product_t product;

    us_product_init(&product, "A-1", "Keyboard", 2000, 5);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
                     us_product_release(&product, -3));
    MT_ASSERT_INT_EQ(5, product.stock);
}

static void test_product_release_overflow(void) {
    us_product_t product;

    us_product_init(&product, "A-1", "Keyboard", 2000, INT_MAX);

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
                     us_product_release(&product, 1));
    MT_ASSERT_INT_EQ(INT_MAX, product.stock);
}

static void test_product_long_sku(void) {
    us_product_t product;

    int result = us_product_init(&product,
                                 "1234567890123456",
                                 "Keyboard", 2000, 5);

    MT_ASSERT_TRUE(result != US_OK);
}

static void test_product_long_name(void) {
    us_product_t product;
    char name[US_NAME_MAX + 1];

    memset(name, 'A', US_NAME_MAX);
    name[US_NAME_MAX] = '\0';

    int result = us_product_init(&product, "A-1",
                                 name, 2000, 5);

    MT_ASSERT_TRUE(result != US_OK);
}

static void test_cart_add_same_product(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 2));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 3));

    MT_ASSERT_INT_EQ(1, cart.count);
    MT_ASSERT_INT_EQ(5, cart.lines[0].quantity);
}

static void test_cart_capacity(void) {
    us_cart_t cart;
    us_product_t products[US_CART_MAX + 1];

    us_cart_init(&cart);

    for (int i = 0; i < US_CART_MAX + 1; i++) {
        char sku[US_SKU_MAX];
        snprintf(sku, sizeof(sku), "P%d", i);

        us_product_init(&products[i], sku, "Product", 1000, 10);
    }

    for (int i = 0; i < US_CART_MAX; i++) {
        MT_ASSERT_INT_EQ(US_OK,
                         us_cart_add(&cart, &products[i], 1));
    }

    MT_ASSERT_TRUE(
        us_cart_add(&cart, &products[US_CART_MAX], 1) != US_OK);

    MT_ASSERT_INT_EQ(US_CART_MAX, cart.count);
}

static void test_cart_quantity_overflow(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A-1", "Keyboard", 2000, INT_MAX);
    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_OK,
                     us_cart_add(&cart, &product, INT_MAX));

    MT_ASSERT_TRUE(
        us_cart_add(&cart, &product, 1) != US_OK);

    MT_ASSERT_INT_EQ(INT_MAX, cart.lines[0].quantity);
}

static void test_order_ship_unpaid(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 2000));

    MT_ASSERT_INT_EQ(US_ORDER_NEW, order.status);

    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_ship(&order));
    MT_ASSERT_INT_EQ(US_ORDER_NEW, order.status);
}

static void test_order_pay_cancelled(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 2000));

    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(US_ORDER_CANCELLED, order.status);

    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_pay(&order));
    MT_ASSERT_INT_EQ(US_ORDER_CANCELLED, order.status);
}

static void test_order_cancel_twice(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 2000));

    MT_ASSERT_INT_EQ(8, product.stock);

    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(10, product.stock);

    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(10, product.stock);
    MT_ASSERT_INT_EQ(US_ORDER_CANCELLED, order.status);
}

static void test_order_reserve_rollback(void) {
    us_product_t first;
    us_product_t second;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&first, "A-1", "Keyboard", 2000, 10);
    us_product_init(&second, "B-1", "Mouse", 1000, 3);

    us_cart_init(&cart);
    us_cart_add(&cart, &first, 2);
    us_cart_add(&cart, &second, 5);

    MT_ASSERT_INT_EQ(US_ERR_STOCK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 2000));

    MT_ASSERT_INT_EQ(10, first.stock);
    MT_ASSERT_INT_EQ(3, second.stock);
}

static void test_order_price_rollback(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_TRUE(
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 10001) != US_OK);

    MT_ASSERT_INT_EQ(10, product.stock);
}

static void test_pricing_negative_tax(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A-1", "Keyboard", 2000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_TRUE(
        us_calculate_total(&cart, NULL, 0, -1,
                           &price) != US_OK);
}

static void test_pricing_tax_after_discount(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A-1", "Keyboard", 10000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, "SAVE10", 0, 2000,
                           &price));

    MT_ASSERT_INT_EQ(20000, price.subtotal);
    MT_ASSERT_INT_EQ(2000, price.discount);
    MT_ASSERT_INT_EQ(3600, price.tax);
    MT_ASSERT_INT_EQ(21600, price.total);
}

static void test_pricing_discount_limit(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A-1", "Product", 200, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, "FIXED5", 0, 0,
                           &price));

    MT_ASSERT_INT_EQ(200, price.discount);
    MT_ASSERT_INT_EQ(499, price.total);
}

static void test_pricing_shipping_boundary(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A-1", "Keyboard", 5000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 0,
                           &price));

    MT_ASSERT_INT_EQ(0, price.shipping);
    MT_ASSERT_INT_EQ(5000, price.total);
}

static void test_repository_capacity(void) {
    us_repository_t repo;
    us_product_t product;

    us_repository_init(&repo);

    for (int i = 0; i < US_PRODUCTS_MAX; i++) {
        char sku[US_SKU_MAX];
        snprintf(sku, sizeof(sku), "P%d", i);

        us_product_init(&product, sku, "Product", 1000, 10);

        MT_ASSERT_INT_EQ(US_OK,
            us_repository_put(&repo, &product));
    }

    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, repo.count);

    us_product_init(&product, "EXTRA", "Product", 1000, 10);

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
        us_repository_put(&repo, &product));

    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, repo.count);
}

static void test_repository_search_capacity(void) {
    us_repository_t repo;
    us_product_t first;
    us_product_t second;
    us_product_t results[2];

    us_repository_init(&repo);

    us_product_init(&first, "A-1", "Keyboard", 1000, 10);
    us_product_init(&second, "A-2", "Keyboard", 2000, 10);

    us_repository_put(&repo, &first);
    us_repository_put(&repo, &second);

    MT_ASSERT_INT_EQ(1,
        us_repository_search(&repo, "Keyboard", results, 1));

    MT_ASSERT_STR_EQ("A-1", results[0].sku);
}

static void test_repository_load_empty(void) {
    us_repository_t repo;
    const char *path = "test_empty_repo.bin";
    FILE *file;
    int rc;

    us_repository_init(&repo);

    file = fopen(path, "wb");
    MT_ASSERT_TRUE(file != NULL);
    fclose(file);

    rc = us_repository_load(&repo, path);
    remove(path);

    MT_ASSERT_INT_EQ(US_ERR_IO, rc);
}

static void test_repository_save_failure(void) {
    us_repository_t repo = {0};

    us_repository_init(&repo);

    MT_ASSERT_INT_EQ(US_ERR_IO,
        us_repository_save(&repo, "/dev/full"));
}

static void test_export_csv_failure(void) {
    us_repository_t repo;
    us_product_t product;

    us_repository_init(&repo);

    us_product_init(&product, "A-1", "Keyboard", 1000, 10);
    us_repository_put(&repo, &product);

    MT_ASSERT_INT_EQ(US_ERR_IO,
        us_export_csv(&repo, "/dev", "full"));
}

static void test_export_csv_comma(void) {
    us_repository_t repo;
    us_product_t product;
    char line[256];
    FILE *file;

    us_repository_init(&repo);

    us_product_init(&product, "A-1",
                    "Keyboard, black", 1000, 10);

    us_repository_put(&repo, &product);

    MT_ASSERT_INT_EQ(US_OK,
        us_export_csv(&repo, ".", "test_export.csv"));

    file = fopen("test_export.csv", "r");
    MT_ASSERT_TRUE(file != NULL);

    fgets(line, sizeof(line), file);
    fgets(line, sizeof(line), file);

    fclose(file);
    remove("test_export.csv");

    MT_ASSERT_STR_EQ(
        "A-1,\"Keyboard, black\",1000,10\n", line);
}

static void test_parse_product_invalid_stock(void) {
    us_product_t product;
    const char *line = "A-1,Keyboard,1000,10abc";

    MT_ASSERT_INT_EQ(US_ERR_FORMAT,
        us_parse_product_line(
            (const uint8_t *)line,
            strlen(line),
            &product));
}

static void test_repository_load_preserve(void) {
    us_repository_t repo = {0};
    us_product_t product;
    FILE *file;
    int rc;

    us_repository_init(&repo);

    us_product_init(&product, "A-1", "Keyboard", 1000, 10);
    us_repository_put(&repo, &product);

    file = fopen("test_partial_repo.bin", "wb");
    MT_ASSERT_TRUE(file != NULL);

    fputc('X', file);
    fclose(file);

    rc = us_repository_load(&repo, "test_partial_repo.bin");
    remove("test_partial_repo.bin");

    MT_ASSERT_INT_EQ(US_ERR_IO, rc);
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_STR_EQ("A-1", repo.products[0].sku);
}

static void test_cart_remove_middle(void) {
    us_product_t a, b, c;
    us_cart_t cart;

    us_product_init(&a, "A", "A", 1000, 5);
    us_product_init(&b, "B", "B", 1000, 5);
    us_product_init(&c, "C", "C", 1000, 5);

    us_cart_init(&cart);

    us_cart_add(&cart, &a, 1);
    us_cart_add(&cart, &b, 1);
    us_cart_add(&cart, &c, 1);

    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&cart, "B"));
    MT_ASSERT_INT_EQ(2, cart.count);
    MT_ASSERT_STR_EQ("A", cart.lines[0].product->sku);
    MT_ASSERT_STR_EQ("C", cart.lines[1].product->sku);
}

static void test_product_zero_stock(void) {
    us_product_t product;

    MT_ASSERT_INT_EQ(US_OK,
        us_product_init(&product, "A", "Keyboard", 1000, 0));

    MT_ASSERT_INT_EQ(0, product.stock);
}

static void test_product_release_int_max_boundary(void) {
    us_product_t product;

    us_product_init(&product, "A", "Keyboard", 1000, INT_MAX - 1);

    MT_ASSERT_INT_EQ(US_OK, us_product_release(&product, 1));
    MT_ASSERT_INT_EQ(INT_MAX, product.stock);
}

static void test_parse_product_valid_line(void) {
    us_product_t product;
    const char *line = "A-1,Keyboard,1000,10";

    MT_ASSERT_INT_EQ(US_OK,
        us_parse_product_line(
            (const uint8_t *)line,
            strlen(line),
            &product));

    MT_ASSERT_STR_EQ("A-1", product.sku);
    MT_ASSERT_STR_EQ("Keyboard", product.name);
    MT_ASSERT_INT_EQ(1000, product.price_cents);
    MT_ASSERT_INT_EQ(10, product.stock);
}

static void test_pricing_max_tax(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "Keyboard", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 10000, &price));

    MT_ASSERT_INT_EQ(1000, price.tax);
    MT_ASSERT_INT_EQ(2499, price.total);
}

int main(void) {
    MT_RUN(test_product_regular_initialization);
    MT_RUN(test_regular_cart_subtotal);
    MT_RUN(test_regular_total);
    MT_RUN(test_product_negative_price);
    MT_RUN(test_product_reserve_all_stock);
    MT_RUN(test_product_release_negative_quantity);
    MT_RUN(test_product_release_overflow);
    MT_RUN(test_product_long_sku);
    MT_RUN(test_product_long_name);
    MT_RUN(test_cart_add_same_product);
    MT_RUN(test_cart_capacity);
    MT_RUN(test_cart_quantity_overflow);
    MT_RUN(test_order_ship_unpaid);
    MT_RUN(test_order_pay_cancelled);
    MT_RUN(test_order_cancel_twice);
    MT_RUN(test_order_reserve_rollback);
    MT_RUN(test_order_price_rollback);
    MT_RUN(test_pricing_negative_tax);
    MT_RUN(test_pricing_tax_after_discount);
    MT_RUN(test_pricing_discount_limit);
    MT_RUN(test_pricing_shipping_boundary);
    MT_RUN(test_repository_capacity);
    MT_RUN(test_repository_search_capacity);
    MT_RUN(test_repository_load_empty);
    MT_RUN(test_repository_save_failure);
    MT_RUN(test_export_csv_failure);
    MT_RUN(test_export_csv_comma);
    MT_RUN(test_parse_product_invalid_stock);
    MT_RUN(test_repository_load_preserve);
    MT_RUN(test_cart_remove_middle);
    MT_RUN(test_product_zero_stock);
    MT_RUN(test_product_release_int_max_boundary);
    MT_RUN(test_parse_product_valid_line);
    MT_RUN(test_pricing_max_tax);
    return MT_RESULT();
}
