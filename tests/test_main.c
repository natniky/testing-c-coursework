#include "minitest.h"

#include "unishop/order.h"
#include "unishop/storage.h"
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include "unishop/files.h"
#include "unishop/auth.h"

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

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_product_init(&product, "A-1", "Keyboard", -100, 5));
}

static void test_product_long_sku(void) {
    us_product_t product;

    int result = us_product_init(
        &product, "1234567890123456", "Keyboard", 2000, 5);

    MT_ASSERT_TRUE(result != US_OK);
}

static void test_product_long_name(void) {
    us_product_t product;
    char name[US_NAME_MAX + 1];

    memset(name, 'A', US_NAME_MAX);
    name[US_NAME_MAX] = '\0';

    MT_ASSERT_TRUE(
        us_product_init(&product, "A-1", name, 2000, 5) != US_OK);
}

static void test_product_sku_normalization(void) {
    us_product_t product;

    MT_ASSERT_INT_EQ(US_OK,
        us_product_init(&product, " a-1 ", "Keyboard", 2000, 5));

    MT_ASSERT_STR_EQ("A-1", product.sku);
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

static void test_product_empty_sku(void) {
    us_product_t product;

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_product_init(&product, "", "Keyboard", 2000, 5));

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_product_init(&product, "   ", "Keyboard", 2000, 5));
}

static void test_cart_add_repeated(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A-1", "Keyboard", 1000, 10);
    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 2));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &product, 3));

    MT_ASSERT_INT_EQ(1, cart.count);
    MT_ASSERT_INT_EQ(5, cart.lines[0].quantity);
}

static void test_cart_large_subtotal(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A-1", "Product",
                    3000000000LL, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(3000000000LL, us_cart_subtotal(&cart));
}

static void test_cart_clear(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A-1", "Keyboard", 1000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    us_cart_clear(&cart);

    MT_ASSERT_INT_EQ(0, cart.count);
    MT_ASSERT_INT_EQ(0, us_cart_subtotal(&cart));
}

static void test_cart_remove_missing(void) {
    us_cart_t cart;

    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_ERR_NOT_FOUND,
                     us_cart_remove(&cart, "UNKNOWN"));
    MT_ASSERT_INT_EQ(0, cart.count);
}

static void test_cart_remove_middle(void) {
    us_product_t a, b, c;
    us_cart_t cart;

    us_product_init(&a, "A", "A", 1000, 10);
    us_product_init(&b, "B", "B", 2000, 10);
    us_product_init(&c, "C", "C", 3000, 10);

    us_cart_init(&cart);

    us_cart_add(&cart, &a, 1);
    us_cart_add(&cart, &b, 1);
    us_cart_add(&cart, &c, 1);

    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&cart, "B"));
    MT_ASSERT_INT_EQ(2, cart.count);
    MT_ASSERT_STR_EQ("A", cart.lines[0].product->sku);
    MT_ASSERT_STR_EQ("C", cart.lines[1].product->sku);
    MT_ASSERT_INT_EQ(4000, us_cart_subtotal(&cart));
}

static void test_cart_quantity_overflow(void) {
    us_product_t product;
    us_cart_t cart;

    us_product_init(&product, "A", "A", 1000, INT_MAX);
    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_OK,
        us_cart_add(&cart, &product, INT_MAX));

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
        us_cart_add(&cart, &product, 1));

    MT_ASSERT_INT_EQ(INT_MAX, cart.lines[0].quantity);
}

static void test_pricing_negative_tax(void) {
    us_cart_t cart;
    us_price_t price;

    us_cart_init(&cart);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_calculate_total(&cart, NULL, 0, -1000, &price));
}

static void test_pricing_save10_boundary(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 10000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, "SAVE10", 0, 0, &price));

    MT_ASSERT_INT_EQ(1000, price.discount);
}

static void test_pricing_discount_limit(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 300, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, "FIXED5", 0, 0, &price));

    MT_ASSERT_INT_EQ(300, price.discount);
    MT_ASSERT_INT_EQ(499, price.total);
}

static void test_pricing_tax_after_discount(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 1000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 1, 2000, &price));

    MT_ASSERT_INT_EQ(190, price.tax);
    MT_ASSERT_INT_EQ(1639, price.total);
}

static void test_pricing_shipping_boundary(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 5000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 0, &price));

    MT_ASSERT_INT_EQ(0, price.shipping);
}

static void test_pricing_vip_after_coupon(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 20000, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, "SAVE10", 1, 0, &price));

    MT_ASSERT_INT_EQ(2900, price.discount);
    MT_ASSERT_INT_EQ(17100, price.total);
}

static void test_pricing_rounding(void) {
    us_product_t product;
    us_cart_t cart;
    us_price_t price;

    us_product_init(&product, "A", "A", 105, 10);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_calculate_total(&cart, NULL, 0, 1000, &price));

    MT_ASSERT_INT_EQ(11, price.tax);
}

static void test_order_reserve_rollback(void) {
    us_product_t a, b;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&a, "A", "A", 1000, 5);
    us_product_init(&b, "B", "B", 1000, 0);

    us_cart_init(&cart);
    us_cart_add(&cart, &a, 2);
    us_cart_add(&cart, &b, 1);

    MT_ASSERT_INT_EQ(US_ERR_STOCK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 0));

    MT_ASSERT_INT_EQ(5, a.stock);
    MT_ASSERT_INT_EQ(0, b.stock);
}

static void test_order_pricing_rollback(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, -100));

    MT_ASSERT_INT_EQ(5, product.stock);
}

static void test_order_ship_new_rejected(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 0));

    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_ship(&order));
    MT_ASSERT_INT_EQ(US_ORDER_NEW, order.status);
}

static void test_order_pay_cancelled_rejected(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 1);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 0));

    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_pay(&order));
    MT_ASSERT_INT_EQ(US_ORDER_CANCELLED, order.status);
}

static void test_order_snapshot(void) {
    us_product_t product;
    us_cart_t cart;
    us_order_t order;

    us_product_init(&product, "A", "A", 1000, 5);
    us_cart_init(&cart);
    us_cart_add(&cart, &product, 2);

    MT_ASSERT_INT_EQ(US_OK,
        us_order_create(&order, 1, "student",
                        &cart, NULL, 0, 0));

    MT_ASSERT_INT_EQ(0, cart.count);
    MT_ASSERT_INT_EQ(1, order.cart.count);
    MT_ASSERT_INT_EQ(2, order.cart.lines[0].quantity);
}

static void test_storage_capacity(void) {
    us_repository_t repo;
    us_product_t product;

    us_repository_init(&repo);

    for (int i = 0; i < US_PRODUCTS_MAX; i++) {
        char sku[US_SKU_MAX];
        snprintf(sku, sizeof(sku), "P%d", i);
        us_product_init(&product, sku, "Product", 1000, 10);
        MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &product));
    }

    us_product_init(&product, "EXTRA", "Extra", 1000, 10);

    MT_ASSERT_TRUE(us_repository_put(&repo, &product) != US_OK);
    MT_ASSERT_INT_EQ(US_PRODUCTS_MAX, repo.count);
}

static void test_storage_search_capacity(void) {
    us_repository_t repo;
    us_product_t product;
    us_product_t results[2];

    us_repository_init(&repo);

    us_product_init(&product, "A", "Keyboard", 1000, 10);
    us_repository_put(&repo, &product);

    us_product_init(&product, "B", "Keyboard Pro", 2000, 10);
    us_repository_put(&repo, &product);

    MT_ASSERT_INT_EQ(1,
        us_repository_search(&repo, "Keyboard", results, 1));
}

static void test_storage_save_failure(void) {
    us_repository_t repo;

    us_repository_init(&repo);

    MT_ASSERT_INT_EQ(US_ERR_IO,
        us_repository_save(&repo, "/dev/full"));
}

static void test_storage_load_preserve(void) {
    us_repository_t repo;
    us_product_t product;
    FILE *file;

    us_repository_init(&repo);
    us_product_init(&product, "A-1", "Keyboard", 1000, 10);
    us_repository_put(&repo, &product);

    file = fopen("test_partial_repo.bin", "wb");
    MT_ASSERT_TRUE(file != NULL);

    fputc('X', file);
    fclose(file);

    int rc = us_repository_load(&repo, "test_partial_repo.bin");
    remove("test_partial_repo.bin");

    MT_ASSERT_INT_EQ(US_ERR_IO, rc);
    MT_ASSERT_INT_EQ(1, repo.count);
    MT_ASSERT_STR_EQ("A-1", repo.products[0].sku);
}

static void test_files_export_failure(void) {
    us_repository_t repo = {0};

    us_repository_init(&repo);

    MT_ASSERT_INT_EQ(US_ERR_IO,
        us_export_csv(&repo, "/dev", "full"));
}

static void test_files_parse_valid(void) {
    us_product_t product;
    const char *line = "A-1,Keyboard,1000,10";

    MT_ASSERT_INT_EQ(US_OK,
        us_parse_product_line(
            (const uint8_t *)line,
            strlen(line), &product));

    MT_ASSERT_STR_EQ("A-1", product.sku);
    MT_ASSERT_INT_EQ(1000, product.price_cents);
    MT_ASSERT_INT_EQ(10, product.stock);
}

static void test_files_export_comma(void) {
    us_repository_t repo = {0};
    us_product_t product;
    char line[256];
    FILE *file;
    int read_ok;

    us_repository_init(&repo);
    us_product_init(&product, "A-1",
                    "Keyboard, black", 1000, 10);

    us_repository_put(&repo, &product);

    MT_ASSERT_INT_EQ(US_OK,
        us_export_csv(&repo, ".", "ai_test.csv"));

    file = fopen("ai_test.csv", "r");
    MT_ASSERT_TRUE(file != NULL);

    read_ok = fgets(line, sizeof(line), file) != NULL
           && fgets(line, sizeof(line), file) != NULL;

    fclose(file);
    remove("ai_test.csv");

    MT_ASSERT_TRUE(read_ok);

    MT_ASSERT_STR_EQ(
        "A-1,\"Keyboard, black\",1000,10\n", line);
}

static void test_files_backup_regular(void) {
    FILE *file;
    char buffer[32] = {0};

    file = fopen("test_source.txt", "w");
    MT_ASSERT_TRUE(file != NULL);

    fputs("Backup test", file);
    fclose(file);

    MT_ASSERT_INT_EQ(US_OK,
        us_backup_file("test_source.txt", "test_backup.txt"));

    file = fopen("test_backup.txt", "r");
    MT_ASSERT_TRUE(file != NULL);

    fgets(buffer, sizeof(buffer), file);
    fclose(file);

    remove("test_source.txt");
    remove("test_backup.txt");

    MT_ASSERT_STR_EQ("Backup test", buffer);
}

static void test_files_parse_long_input(void) {
    us_product_t product;
    uint8_t data[100];

    memset(data, 'A', sizeof(data));

    MT_ASSERT_INT_EQ(US_ERR_FORMAT,
        us_parse_product_line(data, sizeof(data), &product));
}

static void test_files_parse_invalid(void) {
    us_product_t product;
    const char *line = "A-1,Keyboard,1000,10abc";

    MT_ASSERT_INT_EQ(US_ERR_FORMAT,
        us_parse_product_line(
            (const uint8_t *)line,
            strlen(line), &product));
}

static void test_auth_register_regular(void) {
    us_auth_t auth;

    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_register(&auth, "student",
                         "Password123", "student@example.com"));

    MT_ASSERT_INT_EQ(1, auth.count);
    MT_ASSERT_STR_EQ("student", auth.users[0].username);
}

static void test_auth_duplicate_user(void) {
    us_auth_t auth;

    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_register(&auth, "student",
                         "Password123", "student@example.com"));

    MT_ASSERT_INT_EQ(US_ERR_STATE,
        us_auth_register(&auth, "student",
                         "Password123", "student@example.com"));

    MT_ASSERT_INT_EQ(1, auth.count);
}

static void test_auth_login_regular(void) {
    us_auth_t auth;

    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_register(&auth, "student",
                         "Password123", "student@example.com"));

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_login(&auth, "student", "Password123", 1000));
}

static void test_auth_long_username(void) {
    us_auth_t auth;
    char username[US_USER_MAX + 1];

    us_auth_init(&auth);

    memset(username, 'A', US_USER_MAX);
    username[US_USER_MAX] = '\0';

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
        us_auth_register(&auth, username,
                         "Password123", "test@example.com"));

    MT_ASSERT_INT_EQ(0, auth.count);
}

static void test_auth_long_email(void) {
    us_auth_t auth;
    char email[US_EMAIL_MAX + 1];

    us_auth_init(&auth);

    memset(email, 'A', US_EMAIL_MAX);
    email[US_EMAIL_MAX] = '\0';

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
        us_auth_register(&auth, "student",
                         "Password123", email));

    MT_ASSERT_INT_EQ(0, auth.count);
}

static void test_auth_capacity(void) {
    us_auth_t auth;

    us_auth_init(&auth);

    for (int i = 0; i < US_USERS_MAX; i++) {
        char username[US_USER_MAX];

        snprintf(username, sizeof(username), "user%d", i);

        MT_ASSERT_INT_EQ(US_OK,
            us_auth_register(&auth, username,
                             "Password123", "test@example.com"));
    }

    MT_ASSERT_INT_EQ(US_ERR_RANGE,
        us_auth_register(&auth, "extra",
                         "Password123", "test@example.com"));

    MT_ASSERT_INT_EQ(US_USERS_MAX, auth.count);
}

static void test_auth_login_counter_reset(void) {
    us_auth_t auth;

    us_auth_init(&auth);

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_register(&auth, "student",
                         "Password123", "test@example.com"));

    MT_ASSERT_INT_EQ(US_ERR_AUTH,
        us_auth_login(&auth, "student", "wrong", 1000));

    MT_ASSERT_INT_EQ(1, auth.users[0].failed_attempts);

    MT_ASSERT_INT_EQ(US_OK,
        us_auth_login(&auth, "student", "Password123", 1001));

    MT_ASSERT_INT_EQ(0, auth.users[0].failed_attempts);
}

int main(void) {
    MT_RUN(test_product_regular_initialization);
    MT_RUN(test_regular_cart_subtotal);
    MT_RUN(test_regular_total);
    MT_RUN(test_product_negative_price);
    MT_RUN(test_product_long_sku);
    MT_RUN(test_product_long_name);
    MT_RUN(test_product_sku_normalization);
    MT_RUN(test_product_reserve_all_stock);
    MT_RUN(test_product_release_negative_quantity);
    MT_RUN(test_product_release_overflow);
    MT_RUN(test_product_empty_sku);
    MT_RUN(test_cart_add_repeated);
    MT_RUN(test_cart_large_subtotal);
    MT_RUN(test_cart_clear);
    MT_RUN(test_cart_remove_missing);
    MT_RUN(test_cart_remove_middle);
    MT_RUN(test_cart_quantity_overflow);
    MT_RUN(test_pricing_negative_tax);
    MT_RUN(test_pricing_save10_boundary);
    MT_RUN(test_pricing_discount_limit);
    MT_RUN(test_pricing_tax_after_discount);
    MT_RUN(test_pricing_shipping_boundary);
    MT_RUN(test_pricing_vip_after_coupon);
    MT_RUN(test_pricing_rounding);
    MT_RUN(test_order_reserve_rollback);
    MT_RUN(test_order_pricing_rollback);
    MT_RUN(test_order_ship_new_rejected);
    MT_RUN(test_order_pay_cancelled_rejected);
    MT_RUN(test_order_snapshot);
    MT_RUN(test_storage_capacity);
    MT_RUN(test_storage_search_capacity);
    MT_RUN(test_storage_save_failure);
    MT_RUN(test_storage_load_preserve);
    MT_RUN(test_files_export_failure);
    MT_RUN(test_files_parse_valid);
    MT_RUN(test_files_export_comma);
    MT_RUN(test_files_backup_regular);
    MT_RUN(test_files_parse_long_input);
    MT_RUN(test_files_parse_invalid);
    MT_RUN(test_auth_register_regular);
    MT_RUN(test_auth_duplicate_user);
    MT_RUN(test_auth_login_regular);
    MT_RUN(test_auth_long_username);
    MT_RUN(test_auth_long_email);
    MT_RUN(test_auth_capacity);
    MT_RUN(test_auth_login_counter_reset);
    return MT_RESULT();
}
