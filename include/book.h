#ifndef BOOK_H
#define BOOK_H

#include "common.h"

/* Initialize and free the dynamic book list */
void book_list_init(BookList *list);
void book_list_free(BookList *list);

/* Find an active book by ID, or NULL if not found / removed */
Book *book_find_by_id(const BookList *list, int32_t id);

/* Find any book (even removed) by ID for displaying old loan history */
const Book *book_find_any_by_id(const BookList *list, int32_t id);

/* Count available copies: total_copies - active loans for this book */
int32_t book_available_copies(const BookList *books,
                              const LoanList *loans,
                              int32_t book_id);

/* Add a new book; assigns ID into out_id (if non-NULL) */
Status book_add(BookList *list,
                const char *title,
                const char *author,
                const char *isbn,
                int32_t total_copies,
                int32_t *out_id);

/* Update an existing active book */
Status book_update(BookList *list,
                   const LoanList *loans,
                   int32_t id,
                   const char *title,
                   const char *author,
                   const char *isbn,
                   int32_t total_copies);

/* Soft-remove a book (blocked if any copy is currently on loan) */
Status book_remove(BookList *list, const LoanList *loans, int32_t id);

/* Search active books by ID or partial case-insensitive title/author */
size_t book_search(const BookList *list,
                   const char *query,
                   size_t *out_indices,
                   size_t max_results);

/* Create a sorted copy of active books (sort_by_title: 0 = ID, 1 = Title) */
Status book_get_sorted(const BookList *list,
                       int sort_by_title,
                       Book **out_books,
                       size_t *out_count);

#endif
