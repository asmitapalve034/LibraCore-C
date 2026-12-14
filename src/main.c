#include "common.h"
#include "book.h"
#include "member.h"
#include "loan.h"
#include "storage.h"
#include "ui.h"
#include "utils.h"

#include <stdio.h>

int main(void)
{
    BookList books;
    MemberList members;
    LoanList loans;
    Status st;

    book_list_init(&books);
    member_list_init(&members);
    loan_list_init(&loans);

    st = storage_load_all(&books,
                          &members,
                          &loans,
                          BOOKS_FILE,
                          MEMBERS_FILE,
                          LOANS_FILE);
    if (st != LC_OK) {
        printf("Error loading data files: %s\n", status_message(st));
        book_list_free(&books);
        member_list_free(&members);
        loan_list_free(&loans);
        return 1;
    }

    ui_main_menu(&books, &members, &loans);

    book_list_free(&books);
    member_list_free(&members);
    loan_list_free(&loans);
    return 0;
}
