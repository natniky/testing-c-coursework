#define _POSIX_C_SOURCE 200809L
#include "unishop/files.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int write_csv_field(FILE *file, const char *value) {
    if (!strpbrk(value, ",\"\r\n")) {
        return fputs(value, file) == EOF ? US_ERR_IO : US_OK;
    }
    if (fputc('"', file) == EOF) {
        return US_ERR_IO;
    }
    for (; *value; ++value) {
        if ((*value == '"' && fputc('"', file) == EOF) || fputc(*value, file) == EOF) {
            return US_ERR_IO;
        }
    }
    return fputc('"', file) == EOF ? US_ERR_IO : US_OK;
}

int us_export_csv(const us_repository_t *repo, const char *directory, const char *filename) {
    char path[128];
    char temporary[sizeof(path) + sizeof(".XXXXXX")];
    if (!repo || !directory || !*directory || !filename || !*filename ||
        strpbrk(filename, "/\\") || strcmp(filename, ".") == 0 ||
        strcmp(filename, "..") == 0 || repo->count > US_PRODUCTS_MAX) {
        return US_ERR_ARGUMENT;
    }
    int length = snprintf(path, sizeof(path), "%s/%s", directory, filename);
    if (length < 0 || (size_t)length >= sizeof(path)) {
        return US_ERR_RANGE;
    }
    snprintf(temporary, sizeof(temporary), "%s.XXXXXX", path);
    int descriptor = mkstemp(temporary);
    if (descriptor < 0) {
        return US_ERR_IO;
    }
    FILE *file = fdopen(descriptor, "w");
    if (!file) {
        close(descriptor);
        unlink(temporary);
        return US_ERR_IO;
    }
    int rc = fputs("sku,name,price_cents,stock\n", file) == EOF ? US_ERR_IO : US_OK;
    for (size_t i = 0; rc == US_OK && i < repo->count; ++i) {
        const us_product_t *p = &repo->products[i];
        if (write_csv_field(file, p->sku) != US_OK || fputc(',', file) == EOF ||
            write_csv_field(file, p->name) != US_OK ||
            fprintf(file, ",%lld,%d\n", (long long)p->price_cents, p->stock) < 0) {
            rc = US_ERR_IO;
        }
    }
    if (fclose(file) != 0) {
        rc = US_ERR_IO;
    }
    if (rc == US_OK && rename(temporary, path) == 0) {
        return US_OK;
    }
    unlink(temporary);
    return US_ERR_IO;
}

int us_backup_file(const char *source, const char *destination) {
    if (!source || !*source || !destination || !*destination) {
        return US_ERR_ARGUMENT;
    }
    FILE *input = fopen(source, "rb");
    if (!input) {
        return US_ERR_IO;
    }
    size_t length = strlen(destination);
    const char suffix[] = ".XXXXXX";
    if (length > SIZE_MAX - sizeof(suffix)) {
        fclose(input);
        return US_ERR_RANGE;
    }
    char *temporary = malloc(length + sizeof(suffix));
    if (!temporary) {
        fclose(input);
        return US_ERR_MEMORY;
    }
    memcpy(temporary, destination, length);
    memcpy(temporary + length, suffix, sizeof(suffix));
    int descriptor = mkstemp(temporary);
    int rc = US_ERR_IO;
    if (descriptor >= 0) {
        FILE *output = fdopen(descriptor, "wb");
        if (output) {
            unsigned char buffer[8192];
            size_t count;
            rc = US_OK;
            while ((count = fread(buffer, 1, sizeof(buffer), input)) != 0) {
                if (fwrite(buffer, 1, count, output) != count) {
                    rc = US_ERR_IO;
                    break;
                }
            }
            if (ferror(input)) {
                rc = US_ERR_IO;
            }
            if (fclose(output) != 0) {
                rc = US_ERR_IO;
            }
        } else {
            close(descriptor);
        }
        if (rc != US_OK || rename(temporary, destination) != 0) {
            unlink(temporary);
            rc = US_ERR_IO;
        }
    }
    fclose(input);
    free(temporary);
    return rc;
}

static int read_csv_field(const uint8_t **cursor, const uint8_t *end,
                          char *value, size_t capacity) {
    const uint8_t *p = *cursor;
    size_t length = 0;
    int quoted = p < end && *p == '"';
    if (quoted) {
        ++p;
    }
    while (p < end && (quoted || *p != ',')) {
        uint8_t ch = *p++;
        if (ch == '"') {
            if (!quoted) {
                return US_ERR_FORMAT;
            }
            if (p == end || *p != '"') {
                quoted = 0;
                break;
            }
            ++p;
        } else if (!quoted && (ch == '\r' || ch == '\n')) {
            return US_ERR_FORMAT;
        }
        if (!ch || length == capacity - 1) {
            return US_ERR_FORMAT;
        }
        value[length++] = (char)ch;
    }
    if (quoted || p == end || *p != ',' || length == 0) {
        return US_ERR_FORMAT;
    }
    value[length] = '\0';
    *cursor = p + 1;
    return US_OK;
}

static int read_decimal(const uint8_t **cursor, const uint8_t *end,
                        int64_t limit, int64_t *value) {
    const uint8_t *p = *cursor;
    int64_t number = 0;
    if (p == end || *p < '0' || *p > '9') {
        return US_ERR_FORMAT;
    }
    do {
        int digit = *p++ - '0';
        if (number > (limit - digit) / 10) {
            return US_ERR_FORMAT;
        }
        number = number * 10 + digit;
    } while (p < end && *p >= '0' && *p <= '9');
    *value = number;
    *cursor = p;
    return US_OK;
}

int us_parse_product_line(const uint8_t *data, size_t size, us_product_t *product) {
    char sku[US_SKU_MAX];
    char name[US_NAME_MAX];
    int64_t price;
    int64_t stock;
    if (!data || !product) {
        return US_ERR_ARGUMENT;
    }
    const uint8_t *end = data + size;
    if (end > data && end[-1] == '\n') {
        --end;
        if (end > data && end[-1] == '\r') {
            --end;
        }
    }
    if (read_csv_field(&data, end, sku, sizeof(sku)) != US_OK ||
        read_csv_field(&data, end, name, sizeof(name)) != US_OK ||
        read_decimal(&data, end, INT64_MAX, &price) != US_OK ||
        data == end || *data++ != ',' ||
        read_decimal(&data, end, INT_MAX, &stock) != US_OK || data != end) {
        return US_ERR_FORMAT;
    }
    return us_product_init(product, sku, name, price, (int)stock);
}
