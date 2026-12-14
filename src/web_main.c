#include "common.h"
#include "book.h"
#include "member.h"
#include "loan.h"
#include "storage.h"
#include "utils.h"
#include "web.h"

#include <stdio.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(d) _mkdir(d)
#else
#include <sys/stat.h>
#define MAKE_DIR(d) mkdir(d, 0755)
#endif

int main(void)
{
    BookList books;
    MemberList members;
    LoanList loans;
    Status st;
    int rc;

    MAKE_DIR("data");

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

    rc = web_server_run(&books, &members, &loans, WEB_DEFAULT_PORT);

    book_list_free(&books);
    member_list_free(&members);
    loan_list_free(&loans);
    return rc;
}
