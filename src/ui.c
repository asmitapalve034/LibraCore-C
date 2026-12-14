#include "ui.h"
#include "book.h"
#include "member.h"
#include "loan.h"
#include "storage.h"
#include "utils.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static void print_status_error(Status st)
{
    printf("Error: %s\n", status_message(st));
}

static void save_or_warn_books(const BookList *books)
{
    Status st = storage_save_books(books, BOOKS_FILE);
    if (st != LC_OK) {
        printf("Warning: Failed to save %s (%s)\n",
               BOOKS_FILE, status_message(st));
    }
}

static void save_or_warn_members(const MemberList *members)
{
    Status st = storage_save_members(members, MEMBERS_FILE);
    if (st != LC_OK) {
        printf("Warning: Failed to save %s (%s)\n",
               MEMBERS_FILE, status_message(st));
    }
}

static void save_or_warn_loans(const LoanList *loans)
{
    Status st = storage_save_loans(loans, LOANS_FILE);
    if (st != LC_OK) {
        printf("Warning: Failed to save %s (%s)\n",
               LOANS_FILE, status_message(st));
    }
}

static void print_book_row(const Book *b, const BookList *books, const LoanList *loans)
{
    int32_t avail = book_available_copies(books, loans, b->id);
    printf("%-5" PRId32 " | %-28.28s | %-18.18s | %-15.15s | %3" PRId32 "/%-3" PRId32 "\n",
           b->id, b->title, b->author, b->isbn, avail, b->total_copies);
}

static void handle_book_add(BookList *books)
{
    char title[TITLE_LEN];
    char author[NAME_LEN];
    char isbn[ISBN_LEN];
    int copies = 0;
    int32_t new_id = 0;
    Status st;

    read_line("Title: ", title, sizeof(title));
    read_line("Author: ", author, sizeof(author));
    read_line("ISBN: ", isbn, sizeof(isbn));
    if (!read_int("Total copies: ", &copies)) {
        return;
    }

    st = book_add(books, title, author, isbn, (int32_t)copies, &new_id);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Book added successfully. Book ID: %" PRId32 "\n", new_id);
    save_or_warn_books(books);
}

static void handle_book_update(BookList *books, const LoanList *loans)
{
    int id = 0;
    Book *existing;
    char title[TITLE_LEN];
    char author[NAME_LEN];
    char isbn[ISBN_LEN];
    int copies = 0;
    Status st;

    if (!read_int("Enter Book ID to update: ", &id)) {
        return;
    }

    existing = book_find_by_id(books, (int32_t)id);
    if (existing == NULL) {
        printf("Book not found.\n");
        return;
    }

    printf("Current Title: %s\n", existing->title);
    read_line("New Title: ", title, sizeof(title));
    printf("Current Author: %s\n", existing->author);
    read_line("New Author: ", author, sizeof(author));
    printf("Current ISBN: %s\n", existing->isbn);
    read_line("New ISBN: ", isbn, sizeof(isbn));
    printf("Current Total Copies: %" PRId32 "\n", existing->total_copies);
    if (!read_int("New Total Copies: ", &copies)) {
        return;
    }

    st = book_update(books, loans, (int32_t)id, title, author, isbn, (int32_t)copies);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Book updated successfully.\n");
    save_or_warn_books(books);
}

static void handle_book_remove(BookList *books, const LoanList *loans)
{
    int id = 0;
    Status st;

    if (!read_int("Enter Book ID to remove: ", &id)) {
        return;
    }

    st = book_remove(books, loans, (int32_t)id);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Book removed successfully.\n");
    save_or_warn_books(books);
}

static void handle_book_search(const BookList *books, const LoanList *loans)
{
    char query[TITLE_LEN];
    size_t *indices;
    size_t count;
    size_t i;

    if (books->count == 0) {
        printf("No books in library.\n");
        return;
    }

    read_line("Search by ID, title, or author: ", query, sizeof(query));

    indices = (size_t *)malloc(books->count * sizeof(size_t));
    if (indices == NULL) {
        printf("Out of memory.\n");
        return;
    }

    count = book_search(books, query, indices, books->count);
    if (count == 0) {
        printf("No matching books found.\n");
    } else {
        printf("\n%-5s | %-28s | %-18s | %-15s | %s\n",
               "ID", "Title", "Author", "ISBN", "Avail/Total");
        printf("--------------------------------------------------------------------------------\n");
        for (i = 0; i < count; i++) {
            print_book_row(&books->items[indices[i]], books, loans);
        }
    }

    free(indices);
}

static void handle_book_list(const BookList *books, const LoanList *loans)
{
    int sort_choice = 1;
    Book *sorted = NULL;
    size_t count = 0;
    size_t i;
    Status st;

    if (!read_int("Sort by (1 = ID, 2 = Title): ", &sort_choice)) {
        return;
    }

    st = book_get_sorted(books, (sort_choice == 2) ? 1 : 0, &sorted, &count);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    if (count == 0) {
        printf("No books found.\n");
        free(sorted);
        return;
    }

    printf("\n%-5s | %-28s | %-18s | %-15s | %s\n",
           "ID", "Title", "Author", "ISBN", "Avail/Total");
    printf("--------------------------------------------------------------------------------\n");
    for (i = 0; i < count; i++) {
        print_book_row(&sorted[i], books, loans);
    }

    free(sorted);
}

void ui_book_menu(BookList *books, const LoanList *loans)
{
    int choice = -1;

    while (choice != 0) {
        printf("\n--- Books ---\n");
        printf("1. Add  2. Update  3. Remove  4. Search  5. List  0. Back\n");
        if (!read_int("Enter choice: ", &choice)) {
            return;
        }

        switch (choice) {
            case 1:
                handle_book_add(books);
                break;
            case 2:
                handle_book_update(books, loans);
                break;
            case 3:
                handle_book_remove(books, loans);
                break;
            case 4:
                handle_book_search(books, loans);
                break;
            case 5:
                handle_book_list(books, loans);
                break;
            case 0:
                break;
            default:
                printf("Invalid option.\n");
                break;
        }
    }
}

static void handle_member_add(MemberList *members)
{
    char name[NAME_LEN];
    char phone[PHONE_LEN];
    int32_t new_id = 0;
    Status st;

    read_line("Member name: ", name, sizeof(name));
    read_line("Phone number: ", phone, sizeof(phone));

    st = member_add(members, name, phone, &new_id);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Member registered successfully. Member ID: %" PRId32 "\n", new_id);
    save_or_warn_members(members);
}

static void handle_member_update(MemberList *members)
{
    int id = 0;
    Member *existing;
    char name[NAME_LEN];
    char phone[PHONE_LEN];
    Status st;

    if (!read_int("Enter Member ID to update: ", &id)) {
        return;
    }

    existing = member_find_by_id(members, (int32_t)id);
    if (existing == NULL) {
        printf("Member not found.\n");
        return;
    }

    printf("Current Name: %s\n", existing->name);
    read_line("New Name: ", name, sizeof(name));
    printf("Current Phone: %s\n", existing->phone);
    read_line("New Phone: ", phone, sizeof(phone));

    st = member_update(members, (int32_t)id, name, phone);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Member updated successfully.\n");
    save_or_warn_members(members);
}

static void handle_member_remove(MemberList *members, const LoanList *loans)
{
    int id = 0;
    Status st;

    if (!read_int("Enter Member ID to remove: ", &id)) {
        return;
    }

    st = member_remove(members, loans, (int32_t)id);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Member removed successfully.\n");
    save_or_warn_members(members);
}

static void handle_member_search(const MemberList *members, const LoanList *loans)
{
    char query[NAME_LEN];
    size_t *indices;
    size_t count;
    size_t i;

    if (members->count == 0) {
        printf("No members registered.\n");
        return;
    }

    read_line("Search by ID or name (leave blank for all): ", query, sizeof(query));

    indices = (size_t *)malloc(members->count * sizeof(size_t));
    if (indices == NULL) {
        printf("Out of memory.\n");
        return;
    }

    count = member_search(members, query, indices, members->count);
    if (count == 0) {
        printf("No matching members found.\n");
    } else {
        printf("\n%-5s | %-28s | %-16s | %s\n",
               "ID", "Name", "Phone", "Active Loans");
        printf("-----------------------------------------------------------------\n");
        for (i = 0; i < count; i++) {
            const Member *m = &members->items[indices[i]];
            int active = loan_count_active_for_member(loans, m->id);
            printf("%-5" PRId32 " | %-28.28s | %-16.16s | %d\n",
                   m->id, m->name, m->phone, active);
        }
    }

    free(indices);
}

void ui_member_menu(MemberList *members, const LoanList *loans)
{
    int choice = -1;

    while (choice != 0) {
        printf("\n--- Members ---\n");
        printf("1. Register  2. Update  3. Remove  4. Search  0. Back\n");
        if (!read_int("Enter choice: ", &choice)) {
            return;
        }

        switch (choice) {
            case 1:
                handle_member_add(members);
                break;
            case 2:
                handle_member_update(members);
                break;
            case 3:
                handle_member_remove(members, loans);
                break;
            case 4:
                handle_member_search(members, loans);
                break;
            case 0:
                break;
            default:
                printf("Invalid option.\n");
                break;
        }
    }
}

void ui_issue_book(BookList *books, MemberList *members, LoanList *loans)
{
    int member_id = 0;
    int book_id = 0;
    int32_t today = date_today();
    int32_t loan_id = 0;
    char due_buf[20];
    Status st;

    printf("\n--- Issue Book ---\n");
    if (!read_int("Enter Member ID: ", &member_id)) {
        return;
    }
    if (!read_int("Enter Book ID: ", &book_id)) {
        return;
    }

    st = loan_issue(loans,
                    books,
                    members,
                    (int32_t)member_id,
                    (int32_t)book_id,
                    today,
                    &loan_id);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    date_format(today + LOAN_DAYS, due_buf, sizeof(due_buf));
    printf("Book issued (Loan ID: %" PRId32 "). Due date: %s\n", loan_id, due_buf);
    save_or_warn_loans(loans);
}

void ui_return_book(const BookList *books, const MemberList *members, LoanList *loans)
{
    int member_id = 0;
    int book_id = 0;
    int32_t today = date_today();
    int32_t fine = 0;
    Status st;

    (void)books;
    (void)members;

    printf("\n--- Return Book ---\n");
    if (!read_int("Enter Member ID: ", &member_id)) {
        return;
    }
    if (!read_int("Enter Book ID: ", &book_id)) {
        return;
    }

    st = loan_return(loans,
                     (int32_t)member_id,
                     (int32_t)book_id,
                     today,
                     &fine);
    if (st != LC_OK) {
        print_status_error(st);
        return;
    }

    printf("Book returned successfully. Fine: Rs. %" PRId32 "\n", fine);
    save_or_warn_loans(loans);
}

static void report_issued_books(const BookList *books,
                                const MemberList *members,
                                const LoanList *loans,
                                int only_overdue)
{
    size_t i;
    int found = 0;
    int32_t today = date_today();

    printf("\n%-6s | %-22s | %-18s | %-12s | %-12s | %s\n",
           "LoanID", "Book", "Member", "Issued", "Due", "Fine");
    printf("------------------------------------------------------------------------------------\n");

    for (i = 0; i < loans->count; i++) {
        const Loan *l = &loans->items[i];
        const Book *b;
        const Member *m;
        char issue_buf[20];
        char due_buf[20];
        int32_t fine;

        if (l->return_day != -1) {
            continue;
        }
        if (only_overdue && l->due_day >= today) {
            continue;
        }

        b = book_find_any_by_id(books, l->book_id);
        m = member_find_any_by_id(members, l->member_id);
        date_format(l->issue_day, issue_buf, sizeof(issue_buf));
        date_format(l->due_day, due_buf, sizeof(due_buf));
        fine = loan_fine(l->due_day, today);

        printf("%-6" PRId32 " | %-22.22s | %-18.18s | %-12s | %-12s | Rs. %" PRId32 "\n",
               l->id,
               b ? b->title : "Unknown",
               m ? m->name : "Unknown",
               issue_buf,
               due_buf,
               fine);
        found++;
    }

    if (found == 0) {
        printf(only_overdue ? "No overdue books.\n" : "No books currently issued.\n");
    }
}

static void report_member_history(const BookList *books,
                                  const MemberList *members,
                                  const LoanList *loans)
{
    int member_id = 0;
    const Member *m;
    size_t i;
    int found = 0;

    if (!read_int("Enter Member ID: ", &member_id)) {
        return;
    }

    m = member_find_any_by_id(members, (int32_t)member_id);
    if (m == NULL) {
        printf("Member not found.\n");
        return;
    }

    printf("\nLoan history for %s (ID %" PRId32 "):\n", m->name, m->id);
    printf("%-6s | %-24s | %-12s | %-12s | %-12s | %s\n",
           "LoanID", "Book", "Issued", "Due", "Returned", "Fine");
    printf("------------------------------------------------------------------------------------\n");

    for (i = 0; i < loans->count; i++) {
        const Loan *l = &loans->items[i];
        const Book *b;
        char issue_buf[20];
        char due_buf[20];
        char ret_buf[20];
        int32_t fine = 0;

        if (l->member_id != (int32_t)member_id) {
            continue;
        }

        b = book_find_any_by_id(books, l->book_id);
        date_format(l->issue_day, issue_buf, sizeof(issue_buf));
        date_format(l->due_day, due_buf, sizeof(due_buf));
        date_format(l->return_day, ret_buf, sizeof(ret_buf));
        if (l->return_day >= 0) {
            fine = loan_fine(l->due_day, l->return_day);
        } else {
            fine = loan_fine(l->due_day, date_today());
        }

        printf("%-6" PRId32 " | %-24.24s | %-12s | %-12s | %-12s | Rs. %" PRId32 "\n",
               l->id,
               b ? b->title : "Unknown",
               issue_buf,
               due_buf,
               ret_buf,
               fine);
        found++;
    }

    if (found == 0) {
        printf("No loans recorded for this member.\n");
    }
}

void ui_reports_menu(const BookList *books,
                     const MemberList *members,
                     const LoanList *loans)
{
    int choice = -1;

    while (choice != 0) {
        printf("\n--- Reports ---\n");
        printf("1. Issued books  2. Overdue books  3. Member history  0. Back\n");
        if (!read_int("Enter choice: ", &choice)) {
            return;
        }

        switch (choice) {
            case 1:
                report_issued_books(books, members, loans, 0);
                break;
            case 2:
                report_issued_books(books, members, loans, 1);
                break;
            case 3:
                report_member_history(books, members, loans);
                break;
            case 0:
                break;
            default:
                printf("Invalid option.\n");
                break;
        }
    }
}

void ui_main_menu(BookList *books, MemberList *members, LoanList *loans)
{
    int choice = -1;

    while (choice != 0) {
        printf("\n===== LibraCore =====\n");
        printf("1. Books\n");
        printf("2. Members\n");
        printf("3. Issue book\n");
        printf("4. Return book\n");
        printf("5. Reports\n");
        printf("0. Exit\n");

        if (!read_int("Enter choice: ", &choice)) {
            break;
        }

        switch (choice) {
            case 1:
                ui_book_menu(books, loans);
                break;
            case 2:
                ui_member_menu(members, loans);
                break;
            case 3:
                ui_issue_book(books, members, loans);
                break;
            case 4:
                ui_return_book(books, members, loans);
                break;
            case 5:
                ui_reports_menu(books, members, loans);
                break;
            case 0:
                printf("Goodbye!\n");
                break;
            default:
                printf("Invalid option.\n");
                break;
        }
    }
}
