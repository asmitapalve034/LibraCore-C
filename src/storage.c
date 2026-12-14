#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Status load_records(const char *path,
                           size_t record_size,
                           void **out_items,
                           size_t *out_count,
                           size_t *out_capacity,
                           int32_t *out_next_id)
{
    FILE *fp;
    FileHeader hdr;
    void *items = NULL;
    size_t count = 0;

    if (path == NULL || out_items == NULL || out_count == NULL ||
        out_capacity == NULL || out_next_id == NULL) {
        return LC_ERR_INVALID;
    }

    errno = 0;
    fp = fopen(path, "rb");
    if (fp == NULL) {
        /* A missing file is normal on first run: start with an empty list */
        if (errno == ENOENT) {
            free(*out_items);
            *out_items = NULL;
            *out_count = 0;
            *out_capacity = 0;
            *out_next_id = 1;
            return LC_OK;
        }
        return LC_ERR_FILE;
    }

    if (fread(&hdr, sizeof(FileHeader), 1, fp) != 1) {
        fclose(fp);
        return LC_ERR_FILE;
    }

    if (memcmp(hdr.magic, FILE_MAGIC, 4) != 0 ||
        hdr.record_size != (int32_t)record_size ||
        hdr.count < 0 ||
        hdr.next_id < 1) {
        fclose(fp);
        return LC_ERR_FILE;
    }

    count = (size_t)hdr.count;
    if (count > 0) {
        if (count > SIZE_MAX / record_size) {
            fclose(fp);
            return LC_ERR_FILE;
        }
        items = malloc(count * record_size);
        if (items == NULL) {
            fclose(fp);
            return LC_ERR_MEMORY;
        }
        if (fread(items, record_size, count, fp) != count) {
            free(items);
            fclose(fp);
            return LC_ERR_FILE;
        }
    }

    fclose(fp);

    free(*out_items);
    *out_items = items;
    *out_count = count;
    *out_capacity = count;
    *out_next_id = hdr.next_id;
    return LC_OK;
}

static Status save_records(const char *path,
                           size_t record_size,
                           const void *items,
                           size_t count,
                           int32_t next_id)
{
    char tmp_path[512];
    FILE *fp;
    FileHeader hdr;

    if (path == NULL || strlen(path) + 5 >= sizeof(tmp_path)) {
        return LC_ERR_INVALID;
    }

    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

    fp = fopen(tmp_path, "wb");
    if (fp == NULL) {
        return LC_ERR_FILE;
    }

    memset(&hdr, 0, sizeof(hdr));
    memcpy(hdr.magic, FILE_MAGIC, 4);
    hdr.record_size = (int32_t)record_size;
    hdr.count = (int32_t)count;
    hdr.next_id = next_id;

    if (fwrite(&hdr, sizeof(FileHeader), 1, fp) != 1) {
        fclose(fp);
        remove(tmp_path);
        return LC_ERR_FILE;
    }

    if (count > 0 && fwrite(items, record_size, count, fp) != count) {
        fclose(fp);
        remove(tmp_path);
        return LC_ERR_FILE;
    }

    if (fclose(fp) != 0) {
        remove(tmp_path);
        return LC_ERR_FILE;
    }

    /* On Windows, rename fails if the target file already exists */
    remove(path);
    if (rename(tmp_path, path) != 0) {
        return LC_ERR_FILE;
    }

    return LC_OK;
}

Status storage_load_books(BookList *list, const char *path)
{
    void *items = list->items;
    Status st = load_records(path,
                             sizeof(Book),
                             &items,
                             &list->count,
                             &list->capacity,
                             &list->next_id);
    if (st == LC_OK) {
        list->items = (Book *)items;
    }
    return st;
}

Status storage_load_members(MemberList *list, const char *path)
{
    void *items = list->items;
    Status st = load_records(path,
                             sizeof(Member),
                             &items,
                             &list->count,
                             &list->capacity,
                             &list->next_id);
    if (st == LC_OK) {
        list->items = (Member *)items;
    }
    return st;
}

Status storage_load_loans(LoanList *list, const char *path)
{
    void *items = list->items;
    Status st = load_records(path,
                             sizeof(Loan),
                             &items,
                             &list->count,
                             &list->capacity,
                             &list->next_id);
    if (st == LC_OK) {
        list->items = (Loan *)items;
    }
    return st;
}

Status storage_load_all(BookList *books,
                        MemberList *members,
                        LoanList *loans,
                        const char *books_path,
                        const char *members_path,
                        const char *loans_path)
{
    Status st;

    st = storage_load_books(books, books_path);
    if (st != LC_OK) {
        return st;
    }

    st = storage_load_members(members, members_path);
    if (st != LC_OK) {
        return st;
    }

    st = storage_load_loans(loans, loans_path);
    return st;
}

Status storage_save_books(const BookList *list, const char *path)
{
    if (list == NULL) {
        return LC_ERR_INVALID;
    }
    return save_records(path,
                        sizeof(Book),
                        list->items,
                        list->count,
                        list->next_id);
}

Status storage_save_members(const MemberList *list, const char *path)
{
    if (list == NULL) {
        return LC_ERR_INVALID;
    }
    return save_records(path,
                        sizeof(Member),
                        list->items,
                        list->count,
                        list->next_id);
}

Status storage_save_loans(const LoanList *list, const char *path)
{
    if (list == NULL) {
        return LC_ERR_INVALID;
    }
    return save_records(path,
                        sizeof(Loan),
                        list->items,
                        list->count,
                        list->next_id);
}
