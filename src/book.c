#include "book.h"
#include "loan.h"
#include "utils.h"

#include <stdlib.h>
#include <string.h>

static int cmp_book_by_id(const void *a, const void *b)
{
    const Book *ba = (const Book *)a;
    const Book *bb = (const Book *)b;

    if (ba->id < bb->id) {
        return -1;
    }
    if (ba->id > bb->id) {
        return 1;
    }
    return 0;
}

static int cmp_book_by_title(const void *a, const void *b)
{
    const Book *ba = (const Book *)a;
    const Book *bb = (const Book *)b;
    int cmp = str_compare_ci(ba->title, bb->title);

    if (cmp != 0) {
        return cmp;
    }
    return cmp_book_by_id(a, b);
}

void book_list_init(BookList *list)
{
    if (list == NULL) {
        return;
    }
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

void book_list_free(BookList *list)
{
    if (list == NULL) {
        return;
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

Book *book_find_by_id(const BookList *list, int32_t id)
{
    size_t i;

    if (list == NULL || id <= 0) {
        return NULL;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].is_active && list->items[i].id == id) {
            return &list->items[i];
        }
    }
    return NULL;
}

const Book *book_find_any_by_id(const BookList *list, int32_t id)
{
    size_t i;

    if (list == NULL || id <= 0) {
        return NULL;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            return &list->items[i];
        }
    }
    return NULL;
}

int32_t book_available_copies(const BookList *books,
                              const LoanList *loans,
                              int32_t book_id)
{
    const Book *book = book_find_by_id(books, book_id);
    int issued;
    int32_t avail;

    if (book == NULL) {
        return 0;
    }

    issued = loan_count_active_for_book(loans, book_id);
    avail = book->total_copies - (int32_t)issued;
    return avail > 0 ? avail : 0;
}

Status book_add(BookList *list,
                const char *title,
                const char *author,
                const char *isbn,
                int32_t total_copies,
                int32_t *out_id)
{
    char clean_title[TITLE_LEN];
    char clean_author[NAME_LEN];
    char clean_isbn[ISBN_LEN];
    Book *grown;
    size_t new_cap;
    Book book;

    if (list == NULL || title == NULL || author == NULL || isbn == NULL) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(clean_title, title, sizeof(clean_title));
    str_copy_safe(clean_author, author, sizeof(clean_author));
    str_copy_safe(clean_isbn, isbn, sizeof(clean_isbn));

    str_trim(clean_title);
    str_trim(clean_author);
    str_trim(clean_isbn);

    if (str_is_blank(clean_title) || str_is_blank(clean_author) || total_copies <= 0) {
        return LC_ERR_INVALID;
    }

    if (list->count == list->capacity) {
        new_cap = (list->capacity == 0) ? INITIAL_CAPACITY : list->capacity * 2;
        grown = (Book *)realloc(list->items, new_cap * sizeof(Book));
        if (grown == NULL) {
            return LC_ERR_MEMORY;
        }
        list->items = grown;
        list->capacity = new_cap;
    }

    memset(&book, 0, sizeof(book));
    book.id = list->next_id++;
    str_copy_safe(book.title, clean_title, sizeof(book.title));
    str_copy_safe(book.author, clean_author, sizeof(book.author));
    str_copy_safe(book.isbn, clean_isbn, sizeof(book.isbn));
    book.total_copies = total_copies;
    book.is_active = 1;

    list->items[list->count++] = book;

    if (out_id != NULL) {
        *out_id = book.id;
    }
    return LC_OK;
}

Status book_update(BookList *list,
                   const LoanList *loans,
                   int32_t id,
                   const char *title,
                   const char *author,
                   const char *isbn,
                   int32_t total_copies)
{
    Book *book = book_find_by_id(list, id);
    char clean_title[TITLE_LEN];
    char clean_author[NAME_LEN];
    char clean_isbn[ISBN_LEN];
    int active_loans;

    if (book == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (title == NULL || author == NULL || isbn == NULL) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(clean_title, title, sizeof(clean_title));
    str_copy_safe(clean_author, author, sizeof(clean_author));
    str_copy_safe(clean_isbn, isbn, sizeof(clean_isbn));

    str_trim(clean_title);
    str_trim(clean_author);
    str_trim(clean_isbn);

    if (str_is_blank(clean_title) || str_is_blank(clean_author) || total_copies <= 0) {
        return LC_ERR_INVALID;
    }

    active_loans = loan_count_active_for_book(loans, id);
    if (total_copies < (int32_t)active_loans) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(book->title, clean_title, sizeof(book->title));
    str_copy_safe(book->author, clean_author, sizeof(book->author));
    str_copy_safe(book->isbn, clean_isbn, sizeof(book->isbn));
    book->total_copies = total_copies;

    return LC_OK;
}

Status book_remove(BookList *list, const LoanList *loans, int32_t id)
{
    Book *book = book_find_by_id(list, id);

    if (book == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (loan_count_active_for_book(loans, id) > 0) {
        return LC_ERR_IN_USE;
    }

    book->is_active = 0;
    return LC_OK;
}

size_t book_search(const BookList *list,
                   const char *query,
                   size_t *out_indices,
                   size_t max_results)
{
    size_t i;
    size_t found = 0;
    int32_t query_id = -1;
    char clean_query[TITLE_LEN];

    if (list == NULL || out_indices == NULL || max_results == 0) {
        return 0;
    }

    if (query == NULL) {
        clean_query[0] = '\0';
    } else {
        str_copy_safe(clean_query, query, sizeof(clean_query));
        str_trim(clean_query);
        query_id = (int32_t)strtol(clean_query, NULL, 10);
    }

    for (i = 0; i < list->count && found < max_results; i++) {
        const Book *b = &list->items[i];
        int match = 0;

        if (!b->is_active) {
            continue;
        }

        if (clean_query[0] == '\0') {
            match = 1;
        } else if (query_id > 0 && b->id == query_id) {
            match = 1;
        } else if (str_contains_ci(b->title, clean_query) ||
                   str_contains_ci(b->author, clean_query)) {
            match = 1;
        }

        if (match) {
            out_indices[found++] = i;
        }
    }

    return found;
}

Status book_get_sorted(const BookList *list,
                       int sort_by_title,
                       Book **out_books,
                       size_t *out_count)
{
    size_t i;
    size_t active_count = 0;
    Book *copy;
    size_t pos = 0;

    if (list == NULL || out_books == NULL || out_count == NULL) {
        return LC_ERR_INVALID;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].is_active) {
            active_count++;
        }
    }

    if (active_count == 0) {
        *out_books = NULL;
        *out_count = 0;
        return LC_OK;
    }

    copy = (Book *)malloc(active_count * sizeof(Book));
    if (copy == NULL) {
        return LC_ERR_MEMORY;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].is_active) {
            copy[pos++] = list->items[i];
        }
    }

    qsort(copy,
          active_count,
          sizeof(Book),
          sort_by_title ? cmp_book_by_title : cmp_book_by_id);

    *out_books = copy;
    *out_count = active_count;
    return LC_OK;
}
