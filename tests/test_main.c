#include "common.h"
#include "book.h"
#include "member.h"
#include "loan.h"
#include "storage.h"
#include "utils.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void test_books_and_search(void)
{
    BookList books;
    LoanList loans;
    int32_t id1 = 0;
    int32_t id2 = 0;
    size_t indices[10];
    size_t found;
    Book *sorted = NULL;
    size_t sorted_count = 0;

    book_list_init(&books);
    loan_list_init(&loans);

    /* TC-01: Add a book */
    assert(book_add(&books, "The C Programming Language", "Kernighan", "9780131103627", 2, &id1) == LC_OK);
    assert(id1 == 1);
    assert(book_find_by_id(&books, id1) != NULL);

    /* TC-02: Add a book with 0 copies or an empty title -> Rejected */
    assert(book_add(&books, "", "Author", "123", 2, NULL) == LC_ERR_INVALID);
    assert(book_add(&books, "   ", "Author", "123", 2, NULL) == LC_ERR_INVALID);
    assert(book_add(&books, "Clean Code", "Robert Martin", "9780132350884", 0, NULL) == LC_ERR_INVALID);
    assert(book_add(&books, "Clean Code", "Robert Martin", "9780132350884", -1, NULL) == LC_ERR_INVALID);

    /* TC-03: Search part of a title in different case */
    assert(book_add(&books, "Algorithms Unlocked", "Cormen", "9780262518802", 3, &id2) == LC_OK);
    found = book_search(&books, "pRoGrAmMiNg", indices, 10);
    assert(found == 1);
    assert(books.items[indices[0]].id == id1);

    /* Verify sorting by title using qsort */
    assert(book_get_sorted(&books, 1, &sorted, &sorted_count) == LC_OK);
    assert(sorted_count == 2);
    assert(sorted[0].id == id2); /* "Algorithms..." before "The C..." */
    assert(sorted[1].id == id1);
    free(sorted);

    book_list_free(&books);
    loan_list_free(&loans);
}

static void test_loans_and_rules(void)
{
    BookList books;
    MemberList members;
    LoanList loans;
    int32_t b1 = 0, b2 = 0, b3 = 0, b4 = 0;
    int32_t m1 = 0, m2 = 0;
    int32_t day0 = days_from_civil(2026, 1, 10);
    int32_t fine = -1;

    book_list_init(&books);
    member_list_init(&members);
    loan_list_init(&loans);

    assert(book_add(&books, "Book One", "Author A", "111", 1, &b1) == LC_OK);
    assert(book_add(&books, "Book Two", "Author B", "222", 2, &b2) == LC_OK);
    assert(book_add(&books, "Book Three", "Author C", "333", 2, &b3) == LC_OK);
    assert(book_add(&books, "Book Four", "Author D", "444", 2, &b4) == LC_OK);

    assert(member_add(&members, "Aarav Sharma", "9876543210", &m1) == LC_OK);
    assert(member_add(&members, "Diya Patel", "9876543211", &m2) == LC_OK);

    /* TC-04: Issue an available book -> available copies reduced by 1 */
    assert(book_available_copies(&books, &loans, b1) == 1);
    assert(loan_issue(&loans, &books, &members, m1, b1, day0, NULL) == LC_OK);
    assert(book_available_copies(&books, &loans, b1) == 0);

    /* TC-05: Issue when no copies are left -> Rejected */
    assert(loan_issue(&loans, &books, &members, m2, b1, day0, NULL) == LC_ERR_NO_COPIES);

    /* TC-07: Issue the same book twice to one member -> Rejected */
    assert(loan_issue(&loans, &books, &members, m1, b2, day0, NULL) == LC_OK);
    assert(loan_issue(&loans, &books, &members, m1, b2, day0, NULL) == LC_ERR_DUPLICATE);

    /* TC-06: Issue a 4th book to one member -> Rejected */
    assert(loan_issue(&loans, &books, &members, m1, b3, day0, NULL) == LC_OK);
    assert(loan_issue(&loans, &books, &members, m1, b4, day0, NULL) == LC_ERR_LIMIT);

    /* TC-12: Remove a book that is on loan -> Rejected */
    assert(book_remove(&books, &loans, b1) == LC_ERR_IN_USE);

    /* Remove member holding a book -> Rejected */
    assert(member_remove(&members, &loans, m1) == LC_ERR_IN_USE);

    /* TC-09: Return on the due date -> Fine Rs. 0 */
    assert(loan_return(&loans, m1, b2, day0 + LOAN_DAYS, &fine) == LC_OK);
    assert(fine == 0);

    /* TC-08: Issue to a member with an overdue book -> Rejected */
    /* b1 was issued on day0, due on day0 + 14; on day0 + 17 it is overdue */
    assert(loan_issue(&loans, &books, &members, m1, b4, day0 + LOAN_DAYS + 3, NULL) == LC_ERR_OVERDUE);

    /* TC-10: Return 3 days late -> Fine Rs. 15 */
    assert(loan_return(&loans, m1, b1, day0 + LOAN_DAYS + 3, &fine) == LC_OK);
    assert(fine == 15);

    /* TC-11: Return a book that was not issued -> Rejected */
    assert(loan_return(&loans, m2, b4, day0, &fine) == LC_ERR_NOT_FOUND);

    /* Now b1 has 0 active loans, so removing it succeeds */
    assert(book_remove(&books, &loans, b1) == LC_OK);
    assert(book_find_by_id(&books, b1) == NULL);

    book_list_free(&books);
    member_list_free(&members);
    loan_list_free(&loans);
}

static void test_storage_and_recovery(void)
{
    const char *test_books = "test_books.dat";
    const char *test_members = "test_members.dat";
    const char *test_loans = "test_loans.dat";
    const char *bad_file = "test_bad.dat";

    BookList books, loaded_books;
    MemberList members, loaded_members;
    LoanList loans, loaded_loans;
    int32_t bid = 0, mid = 0;
    FILE *fp;
    char buf[16];

    remove(test_books);
    remove(test_members);
    remove(test_loans);
    remove(bad_file);

    /* TC-14: Start with no data files -> starts with empty lists */
    book_list_init(&books);
    member_list_init(&members);
    loan_list_init(&loans);
    assert(storage_load_all(&books, &members, &loans,
                            test_books, test_members, test_loans) == LC_OK);
    assert(books.count == 0 && books.next_id == 1);
    assert(members.count == 0 && members.next_id == 1);
    assert(loans.count == 0 && loans.next_id == 1);

    /* Add records, save, and reload (TC-13) */
    assert(book_add(&books, "Operating Systems", "Silberschatz", "9781119800361", 4, &bid) == LC_OK);
    assert(member_add(&members, "Rohan Verma", "9988776655", &mid) == LC_OK);
    assert(loan_issue(&loans, &books, &members, mid, bid, days_from_civil(2026, 2, 1), NULL) == LC_OK);

    assert(storage_save_books(&books, test_books) == LC_OK);
    assert(storage_save_members(&members, test_members) == LC_OK);
    assert(storage_save_loans(&loans, test_loans) == LC_OK);

    book_list_init(&loaded_books);
    member_list_init(&loaded_members);
    loan_list_init(&loaded_loans);
    assert(storage_load_all(&loaded_books, &loaded_members, &loaded_loans,
                            test_books, test_members, test_loans) == LC_OK);
    assert(loaded_books.count == 1);
    assert(strcmp(loaded_books.items[0].title, "Operating Systems") == 0);
    assert(loaded_members.count == 1);
    assert(strcmp(loaded_members.items[0].name, "Rohan Verma") == 0);
    assert(loaded_loans.count == 1);
    assert(loaded_loans.items[0].book_id == bid);

    /* TC-15: Load a damaged file -> Error returned, file not overwritten */
    fp = fopen(bad_file, "wb");
    assert(fp != NULL);
    fwrite("BAD!", 1, 4, fp);
    fclose(fp);

    assert(storage_load_books(&loaded_books, bad_file) == LC_ERR_FILE);
    fp = fopen(bad_file, "rb");
    assert(fp != NULL);
    assert(fread(buf, 1, 4, fp) == 4);
    assert(memcmp(buf, "BAD!", 4) == 0);
    fclose(fp);

    book_list_free(&books);
    member_list_free(&members);
    loan_list_free(&loans);
    book_list_free(&loaded_books);
    member_list_free(&loaded_members);
    loan_list_free(&loaded_loans);

    remove(test_books);
    remove(test_members);
    remove(test_loans);
    remove(bad_file);
}

int main(void)
{
    test_books_and_search();
    test_loans_and_rules();
    test_storage_and_recovery();
    printf("All LibraCore-C tests passed!\n");
    return 0;
}
