# User guide

> Describes the planned menus. Update it if the program differs.

## Main menu

```
===== LibraCore =====
1. Books
2. Members
3. Issue book
4. Return book
5. Reports
0. Exit
Enter choice:
```

## Books
`1. Add  2. Update  3. Remove  4. Search  5. List  0. Back`

To add a book, enter the title, author, ISBN and number of copies. The program shows the new book ID.

## Members
`1. Register  2. Update  3. Remove  4. Search  0. Back`

To register a member, enter the name and phone number. Note the member ID.

## Issue a book
1. Choose **3**.
2. Enter the member ID, then the book ID.
3. The program shows the due date (14 days from today).

## Return a book
1. Choose **4**.
2. Enter the member ID, then the book ID.
3. The program shows the fine, if any.

## Reports
`1. Issued books  2. Overdue books  3. Member history  0. Back`

## Common messages

| Message | Meaning |
|---|---|
| Book not found | Check the ID using Search |
| No copies available | All copies are on loan |
| Borrowing limit reached | The member already has 3 books |
| Member already has this book | The same title cannot be issued twice |
| Member has an overdue book | Return it first |
| Cannot remove: on loan | Return all copies first |

## Backup
Close the program and copy the `data/` folder.
