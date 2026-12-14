#include "loan.h"
#include "book.h"
#include "member.h"

#include <stdlib.h>
#include <string.h>

void loan_list_init(LoanList *list)
{
    if (list == NULL) {
        return;
    }
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

void loan_list_free(LoanList *list)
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

int32_t loan_fine(int32_t due_day, int32_t return_day)
{
    int32_t late = return_day - due_day;
    return late > 0 ? late * FINE_PER_DAY : 0;
}

int loan_count_active_for_member(const LoanList *loans, int32_t member_id)
{
    size_t i;
    int count = 0;

    if (loans == NULL) {
        return 0;
    }

    for (i = 0; i < loans->count; i++) {
        if (loans->items[i].return_day == -1 &&
            loans->items[i].member_id == member_id) {
            count++;
        }
    }
    return count;
}

int loan_count_active_for_book(const LoanList *loans, int32_t book_id)
{
    size_t i;
    int count = 0;

    if (loans == NULL) {
        return 0;
    }

    for (i = 0; i < loans->count; i++) {
        if (loans->items[i].return_day == -1 &&
            loans->items[i].book_id == book_id) {
            count++;
        }
    }
    return count;
}

int loan_member_has_overdue(const LoanList *loans,
                            int32_t member_id,
                            int32_t today_day)
{
    size_t i;

    if (loans == NULL) {
        return 0;
    }

    for (i = 0; i < loans->count; i++) {
        const Loan *l = &loans->items[i];
        if (l->return_day == -1 &&
            l->member_id == member_id &&
            l->due_day < today_day) {
            return 1;
        }
    }
    return 0;
}

static int member_already_holds_book(const LoanList *loans,
                                     int32_t member_id,
                                     int32_t book_id)
{
    size_t i;

    for (i = 0; i < loans->count; i++) {
        const Loan *l = &loans->items[i];
        if (l->return_day == -1 &&
            l->member_id == member_id &&
            l->book_id == book_id) {
            return 1;
        }
    }
    return 0;
}

Status loan_issue(LoanList *loans,
                  const BookList *books,
                  const MemberList *members,
                  int32_t member_id,
                  int32_t book_id,
                  int32_t issue_day,
                  int32_t *out_loan_id)
{
    Loan *grown;
    size_t new_cap;
    Loan loan;

    if (loans == NULL || books == NULL || members == NULL) {
        return LC_ERR_INVALID;
    }

    if (member_find_by_id(members, member_id) == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (book_find_by_id(books, book_id) == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (loan_member_has_overdue(loans, member_id, issue_day)) {
        return LC_ERR_OVERDUE;
    }

    if (member_already_holds_book(loans, member_id, book_id)) {
        return LC_ERR_DUPLICATE;
    }

    if (loan_count_active_for_member(loans, member_id) >= MAX_LOANS) {
        return LC_ERR_LIMIT;
    }

    if (book_available_copies(books, loans, book_id) <= 0) {
        return LC_ERR_NO_COPIES;
    }

    if (loans->count == loans->capacity) {
        new_cap = (loans->capacity == 0) ? INITIAL_CAPACITY : loans->capacity * 2;
        grown = (Loan *)realloc(loans->items, new_cap * sizeof(Loan));
        if (grown == NULL) {
            return LC_ERR_MEMORY;
        }
        loans->items = grown;
        loans->capacity = new_cap;
    }

    memset(&loan, 0, sizeof(loan));
    loan.id = loans->next_id++;
    loan.book_id = book_id;
    loan.member_id = member_id;
    loan.issue_day = issue_day;
    loan.due_day = issue_day + LOAN_DAYS;
    loan.return_day = -1;

    loans->items[loans->count++] = loan;

    if (out_loan_id != NULL) {
        *out_loan_id = loan.id;
    }
    return LC_OK;
}

Status loan_return(LoanList *loans,
                   int32_t member_id,
                   int32_t book_id,
                   int32_t return_day,
                   int32_t *out_fine)
{
    size_t i;

    if (loans == NULL) {
        return LC_ERR_INVALID;
    }

    for (i = 0; i < loans->count; i++) {
        Loan *l = &loans->items[i];
        if (l->return_day == -1 &&
            l->member_id == member_id &&
            l->book_id == book_id) {
            l->return_day = return_day;
            if (out_fine != NULL) {
                *out_fine = loan_fine(l->due_day, return_day);
            }
            return LC_OK;
        }
    }

    return LC_ERR_NOT_FOUND;
}
