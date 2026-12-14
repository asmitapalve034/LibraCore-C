# Requirements

## 1. Purpose
LibraCore-C helps a librarian of a small library keep records of books, members and loans.

## 2. Scope
A single-user console application. No network, database server or graphical interface in v1.0.

## 3. User
The librarian, who performs all operations.

## 4. Functional requirements

| ID | Requirement |
|---|---|
| FR-01 | Add a book with title, author, ISBN and number of copies |
| FR-02 | Update the details of a book |
| FR-03 | Remove a book that has no copies on loan |
| FR-04 | Search books by ID, title or author (title and author: partial, case-insensitive) |
| FR-05 | List all books, sorted by ID or title |
| FR-06 | Register a member with name and phone number |
| FR-07 | Update or remove a member; removal is blocked while the member holds a book |
| FR-08 | Search members by ID or name |
| FR-09 | Issue a book to a member if a copy is available |
| FR-10 | Return a book and show any fine |
| FR-11 | List issued books and overdue books |
| FR-12 | Show the loan history of a member |
| FR-13 | Save every change to disk and load it at start-up |

## 5. Business rules

| Rule | Value |
|---|---|
| Loan period | 14 days |
| Maximum books per member | 3 |
| Fine per late day | Rs. 5 |
| Same book twice to one member | Not allowed |
| Member with an overdue book | Cannot borrow until it is returned |

These values are constants in `include/common.h` and can be changed.

## 6. Non-functional requirements
- Written in standard C11 with no external libraries
- Compiles with no warnings using `-Wall -Wextra -Wpedantic`
- Runs on Linux, macOS and Windows (MinGW)
- Invalid input shows a message and never crashes the program
- No memory leaks
- Handles at least 1,000 books without noticeable delay

## 7. Out of scope for v1.0
Login and passwords, reservations, barcode scanning, multiple users at once.
