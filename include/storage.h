#ifndef STORAGE_H
#define STORAGE_H

#include "common.h"

/* Load all three data files; missing files result in empty lists */
Status storage_load_all(BookList *books,
                        MemberList *members,
                        LoanList *loans,
                        const char *books_path,
                        const char *members_path,
                        const char *loans_path);

/* Individual load and safe-save functions */
Status storage_load_books(BookList *list, const char *path);
Status storage_load_members(MemberList *list, const char *path);
Status storage_load_loans(LoanList *list, const char *path);

Status storage_save_books(const BookList *list, const char *path);
Status storage_save_members(const MemberList *list, const char *path);
Status storage_save_loans(const LoanList *list, const char *path);

#endif
