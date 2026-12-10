#include "unishop/files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_csv_field(FILE *file, const char *text) {
    if (!strpbrk(text, ",\"\r\n")) {
        return fputs(text, file) == EOF ? -1 : 0;
    }

    if (fputc('"', file) == EOF) {
        return -1;
    }

    while (*text) {
        if (*text == '"' && fputc('"', file) == EOF) {
            return -1;
        }

        if (fputc(*text, file) == EOF) {
            return -1;
        }

        text++;
    }

    return fputc('"', file) == EOF ? -1 : 0;
}

int us_export_csv(const us_repository_t *repo,
                  const char *directory,
                  const char *filename) {
    char path[128];
    FILE *file;
    size_t i;
    int length;

    if (!repo || !directory || !filename) {
        return US_ERR_ARGUMENT;
    }

    length = snprintf(path, sizeof(path),
                      "%s/%s", directory, filename);

    if (length < 0 || (size_t)length >= sizeof(path)) {
        return US_ERR_RANGE;
    }

    file = fopen(path, "w");

    if (!file) {
        return US_ERR_IO;
    }

    if (fputs("sku,name,price_cents,stock\n", file) == EOF) {
        fclose(file);
        return US_ERR_IO;
    }

    for (i = 0; i < repo->count; ++i) {
        if (write_csv_field(file, repo->products[i].sku) != 0 ||
            fputc(',', file) == EOF ||
            write_csv_field(file, repo->products[i].name) != 0 ||
            fprintf(file, ",%lld,%d\n",
                (long long)repo->products[i].price_cents,
                repo->products[i].stock) < 0) {
            fclose(file);
            return US_ERR_IO;
        }
    }

    if (fclose(file) != 0) {
        return US_ERR_IO;
    }

    return US_OK;
}

int us_backup_file(const char *source, const char *destination) {
    FILE *input;
    FILE *output;
    char buffer[4096];
    size_t count;
    int result = US_OK;

    if (!source || !destination) {
        return US_ERR_ARGUMENT;
    }

    if (strcmp(source, destination) == 0) {
        return US_ERR_ARGUMENT;
    }

    input = fopen(source, "rb");

    if (!input) {
        return US_ERR_IO;
    }

    output = fopen(destination, "wb");

    if (!output) {
        fclose(input);
        return US_ERR_IO;
    }

    while ((count = fread(buffer, 1, sizeof(buffer), input)) > 0) {
        if (fwrite(buffer, 1, count, output) != count) {
            result = US_ERR_IO;
            break;
        }
    }

    if (ferror(input)) {
        result = US_ERR_IO;
    }

    fclose(input);

    if (fclose(output) != 0) {
        result = US_ERR_IO;
    }

    return result;
}

int us_parse_product_line(const uint8_t *data, size_t size, us_product_t *product) {
    char buffer[96];
    char sku[US_SKU_MAX];
    char name[US_NAME_MAX];
    long long price;
    int stock;
    if (!data || !product) {
        return US_ERR_ARGUMENT;
    }
    if (size >= sizeof(buffer)) {
        return US_ERR_FORMAT;
    }
    int parsed = 0;
    memcpy(buffer, data, size);
    buffer[size] = '\0';
    if (sscanf(buffer, "%15[^,],%63[^,],%lld,%d %n",
               sku, name, &price, &stock, &parsed) != 4 ||
        buffer[parsed] != '\0') {
        return US_ERR_FORMAT;
    }
    return us_product_init(product, sku, name, price, stock);
}
