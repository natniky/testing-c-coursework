#include "minitest.h"

#include "unishop/order.h"
#include <limits.h>

#include "unishop/auth.h"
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


static void test_product_stock(void) {
    us_product_t p;
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_init(&p, "A", "A", -1, 0));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "A", "A", 0, INT_MAX));
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_product_release(&p, 1));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_product_release(&p, -1));
    MT_ASSERT_INT_EQ(US_OK, us_product_reserve(&p, INT_MAX));
    MT_ASSERT_INT_EQ(0, p.stock);
}

static void test_cart_and_price_limits(void) {
    us_product_t p[US_CART_MAX];
    us_cart_t cart;
    us_price_t price;
    us_cart_init(&cart);
    for (int i = 0; i < US_CART_MAX; ++i) {
        char sku[US_SKU_MAX];
        snprintf(sku, sizeof(sku), "P%d", i);
        MT_ASSERT_INT_EQ(US_OK, us_product_init(&p[i], sku, "Item", 3000000000LL, 3));
        MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p[i], 1));
    }
    MT_ASSERT_INT_EQ(US_OK, us_cart_remove(&cart, p[US_CART_MAX - 1].sku));
    MT_ASSERT_INT_EQ((US_CART_MAX - 1) * 3000000000LL, us_cart_subtotal(&cart));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_cart_add(&cart, &p[0], 0));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_calculate_total(&cart, NULL, 0, -1, &price));
    us_cart_clear(&cart);
    p[0].price_cents = INT64_MAX;
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p[0], 1));
    MT_ASSERT_INT_EQ(US_ERR_RANGE, us_calculate_total(&cart, NULL, 0, 10000, &price));
}

static void test_discount_tax(void) {
    us_product_t p;
    us_cart_t cart;
    us_price_t price;
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "A", "Item", 600, 1));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &p, 1));
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "FIXED5", 0, 2000, &price));
    MT_ASSERT_INT_EQ(20, price.tax);
    MT_ASSERT_INT_EQ(619, price.total);
    p.price_cents = 100;
    MT_ASSERT_INT_EQ(US_OK, us_calculate_total(&cart, "FIXED5", 1, 2000, &price));
    MT_ASSERT_INT_EQ(499, price.total);
}

static void test_order_transaction_and_states(void) {
    us_product_t a, b;
    us_cart_t cart;
    us_order_t order = {0};
    us_cart_init(&cart);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&a, "A", "A", 100, 1));
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&b, "B", "B", 100, 0));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &a, 1));
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &b, 1));
    MT_ASSERT_INT_EQ(US_ERR_STOCK, us_order_create(&order, 1, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(1, a.stock);
    MT_ASSERT_INT_EQ(2, cart.count);
    MT_ASSERT_INT_EQ(0, order.id);
    MT_ASSERT_INT_EQ(US_OK, us_product_release(&b, 2));
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 1, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(0, cart.count);
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_ship(&order));
    MT_ASSERT_INT_EQ(US_OK, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_cancel(&order));
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_pay(&order));
    MT_ASSERT_INT_EQ(1, a.stock);
    MT_ASSERT_INT_EQ(US_OK, us_cart_add(&cart, &a, 1));
    MT_ASSERT_INT_EQ(US_OK, us_order_create(&order, 2, "student", &cart, NULL, 0, 0));
    MT_ASSERT_INT_EQ(US_OK, us_order_pay(&order));
    MT_ASSERT_INT_EQ(US_OK, us_order_ship(&order));
    MT_ASSERT_INT_EQ(US_ERR_STATE, us_order_cancel(&order));
}

static void test_repository_roundtrip(void) {
    const char *path = "unishop-test-repository.bin";
    us_repository_t repo, loaded;
    us_product_t p, result;
    us_repository_init(&repo);
    us_repository_init(&loaded);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "A", "Item", 100, 2));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &p));
    MT_ASSERT_INT_EQ(1, us_repository_search(&repo, "Item", &result, 1));
    MT_ASSERT_STR_EQ("A", result.sku);
    MT_ASSERT_INT_EQ(US_OK, us_repository_save(&repo, path));
    int rc = us_repository_load(&loaded, path);
    remove(path);
    MT_ASSERT_INT_EQ(US_OK, rc);
    MT_ASSERT_INT_EQ(1, loaded.count);
    FILE *file = fopen(path, "wb");
    MT_ASSERT_TRUE(file != NULL);
    MT_ASSERT_INT_EQ(0, fclose(file));
    rc = us_repository_load(&loaded, path);
    remove(path);
    MT_ASSERT_INT_EQ(US_ERR_FORMAT, rc);
    MT_ASSERT_INT_EQ(1, loaded.count);
    MT_ASSERT_INT_EQ(0, us_repository_search(&loaded, "Item", &result, 0));
}

static void test_csv_backup_roundtrip(void) {
    const char * csv = "unishop test.csv";
    const char * backup = "unishop test copy.csv";
    us_repository_t repo;
    us_product_t p;
    char line[256];
    us_repository_init(&repo);
    MT_ASSERT_INT_EQ(US_OK, us_product_init(&p, "ID", "Pen, \"blue\"", 199, 10));
    MT_ASSERT_INT_EQ(US_OK, us_repository_put(&repo, &p));
    MT_ASSERT_INT_EQ(US_OK, us_export_csv(&repo, ".", csv));
    int rc = us_backup_file(csv, backup);
    remove(csv);
    MT_ASSERT_INT_EQ(US_OK, rc);
    FILE *file = fopen(backup, "r");
    MT_ASSERT_TRUE(file != NULL);
    int read_ok = fgets(line, sizeof(line), file) && fgets(line, sizeof(line), file);
    fclose(file);
    remove(backup);
    MT_ASSERT_TRUE(read_ok);
    MT_ASSERT_INT_EQ(US_OK, us_parse_product_line((const uint8_t *)line, strlen(line), &p));
    MT_ASSERT_STR_EQ("Pen, \"blue\"", p.name);
    MT_ASSERT_INT_EQ(199, p.price_cents);
    const char incomplete[] = "ID,Pen,199,";
    MT_ASSERT_INT_EQ(US_ERR_FORMAT,
                     us_parse_product_line((const uint8_t *)incomplete, sizeof(incomplete) - 1, &p));
}

static void test_auth_lifecycle(void) {
    us_auth_t auth;
    char token[US_TOKEN_MAX];
    us_auth_init(&auth);
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "user", "old-password", "user@example.test"));
    MT_ASSERT_INT_EQ(US_OK, us_auth_register(&auth, "other", "old-password", "other@example.test"));
    MT_ASSERT_TRUE(strcmp(auth.users[0].password_hash, auth.users[1].password_hash) != 0);
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "user", "incorrect", 10));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "user", "old-password", 11));
    MT_ASSERT_INT_EQ(0, auth.users[0].failed_attempts);
    for (int i = 0; i < 5; ++i) {
        MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "user", "incorrect", 20));
    }
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_login(&auth, "user", "old-password", 619));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "user", "old-password", 620));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "user", 700, token, sizeof(token)));
    MT_ASSERT_INT_EQ(30, strlen(token));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&auth, "user", token, "new-password", 1600));
    MT_ASSERT_INT_EQ(US_OK, us_auth_issue_reset(&auth, "user", 1601, token, sizeof(token)));
    MT_ASSERT_INT_EQ(US_ERR_ARGUMENT, us_auth_reset_password(&auth, "user", token, "short", 1602));
    MT_ASSERT_INT_EQ(US_OK, us_auth_reset_password(&auth, "user", token, "new-password", 1602));
    MT_ASSERT_INT_EQ(US_ERR_AUTH, us_auth_reset_password(&auth, "user", token, "new-password", 1603));
    MT_ASSERT_INT_EQ(US_OK, us_auth_login(&auth, "user", "new-password", 1604));
}

int main(void) {
    MT_RUN(test_product_stock);
    MT_RUN(test_cart_and_price_limits);
    MT_RUN(test_discount_tax);
    MT_RUN(test_order_transaction_and_states);
    MT_RUN(test_repository_roundtrip);
    MT_RUN(test_csv_backup_roundtrip);
    MT_RUN(test_auth_lifecycle);
    MT_RUN(test_product_regular_initialization);
    MT_RUN(test_regular_cart_subtotal);
    MT_RUN(test_regular_total);
    return MT_RESULT();
}
