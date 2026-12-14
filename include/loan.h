#ifndef LOAN_H
#define LOAN_H

#include "common.h"

/* Initialize and free the dynamic loan list */
void loan_list_init(LoanList *list);
void loan_list_free(LoanList *list);

/* Calculate fine in rupees for a return date */
int32_t loan_fine(int32_t due_day, int32_t return_day);

/* Count active (unreturned) loans for a member or book */
int loan_count_active_for_member(const LoanList *loans, int32_t member_id);
int loan_count_active_for_book(const LoanList *loans, int32_t book_id);

/* Check if a member has at least one overdue unreturned book on today_day */
int loan_member_has_overdue(const LoanList *loans,
                            int32_t member_id,
                            int32_t today_day);

/* Issue a book to a member on issue_day (pass day number for testability) */
Status loan_issue(LoanList *loans,
                  const BookList *books,
                  const MemberList *members,
                  int32_t member_id,
                  int32_t book_id,
                  int32_t issue_day,
                  int32_t *out_loan_id);

/* Return an active loan on return_day; stores fine in out_fine (if non-NULL) */
Status loan_return(LoanList *loans,
                   int32_t member_id,
                   int32_t book_id,
                   int32_t return_day,
                   int32_t *out_fine);

#endif
