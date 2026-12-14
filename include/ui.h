#ifndef UI_H
#define UI_H

#include "common.h"

/* Run the main interactive console menu loop */
void ui_main_menu(BookList *books, MemberList *members, LoanList *loans);

/* Sub-menus and workflows */
void ui_book_menu(BookList *books, const LoanList *loans);
void ui_member_menu(MemberList *members, const LoanList *loans);
void ui_issue_book(BookList *books, MemberList *members, LoanList *loans);
void ui_return_book(const BookList *books, const MemberList *members, LoanList *loans);
void ui_reports_menu(const BookList *books, const MemberList *members, const LoanList *loans);

#endif
