#include "unishop/storage.h"

#include <stdio.h>
#include <string.h>

void us_repository_init(us_repository_t *repo) {
    if (repo) {
        memset(repo, 0, sizeof(*repo));
    }
}

int us_repository_put(us_repository_t *repo, const us_product_t *product) {
    us_product_t *existing;
    if (!repo || !product) {
        return US_ERR_ARGUMENT;
    }
    existing = us_repository_find(repo, product->sku);
    if (existing) {
        *existing = *product;
        return US_OK;
    }
    if (repo->count >= US_PRODUCTS_MAX) {
        return US_ERR_RANGE;
    }
    repo->products[repo->count++] = *product;
    return US_OK;
}

us_product_t *us_repository_find(us_repository_t *repo, const char *sku) {
    size_t i;
    if (!repo || !sku) {
        return NULL;
    }
    for (i = 0; i < repo->count; ++i) {
        if (strcmp(repo->products[i].sku, sku) == 0) {
            return &repo->products[i];
        }
    }
    return NULL;
}

size_t us_repository_search(const us_repository_t *repo, const char *text,
                            us_product_t *results, size_t capacity) {
    size_t i;
    size_t found = 0;
    if (!repo || !text || !results) {
        return 0;
    }
    for (i = 0; i < repo->count; ++i) {
        if (found == capacity) {
            break;
        }
        if (strstr(repo->products[i].name, text)) {
            results[found++] = repo->products[i];
        }
    }
    return found;
}

int us_repository_save(const us_repository_t *repo, const char *path) {
    FILE *file;
    if (!repo || !path) {
        return US_ERR_ARGUMENT;
    }
    file = fopen(path, "wb");
    if (!file) {
        return US_ERR_IO;
    }
    int rc = fwrite(repo, sizeof(*repo), 1, file) == 1 ? US_OK : US_ERR_IO;
    return fclose(file) == 0 ? rc : US_ERR_IO;
}

int us_repository_load(us_repository_t *repo, const char *path) {
    FILE *file;
    if (!repo || !path) {
        return US_ERR_ARGUMENT;
    }
    file = fopen(path, "rb");
    if (!file) {
        return US_ERR_IO;
    }
    us_repository_t loaded;
    int rc = US_OK;
    if (fread(&loaded, sizeof(loaded), 1, file) != 1 || fgetc(file) != EOF) {
        rc = US_ERR_FORMAT;
    }
    if (ferror(file)) {
        rc = US_ERR_IO;
    }
    if (fclose(file) != 0) {
        rc = US_ERR_IO;
    }
    if (rc != US_OK) {
        return rc;
    }
    if (loaded.count > US_PRODUCTS_MAX) {
        return US_ERR_FORMAT;
    }
    for (size_t i = 0; i < loaded.count; ++i) {
        const us_product_t *p = &loaded.products[i];
        if (!p->sku[0] || !p->name[0] || !memchr(p->sku, 0, sizeof(p->sku)) ||
            !memchr(p->name, 0, sizeof(p->name)) || p->price_cents < 0 || p->stock < 0) {
            return US_ERR_FORMAT;
        }
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(loaded.products[j].sku, p->sku) == 0) {
                return US_ERR_FORMAT;
            }
        }
    }
    *repo = loaded;
    return US_OK;
}
