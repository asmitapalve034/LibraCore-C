# Testing

Automated tests go in `tests/test_main.c` using `assert.h`. Run them with `make test`. Menu tests are done by hand.

## Test cases

| ID | Test | Expected result |
|---|---|---|
| TC-01 | Add a book | Book gets a new ID and is listed |
| TC-02 | Add a book with 0 copies or an empty title | Rejected |
| TC-03 | Search part of a title in different case | Book found |
| TC-04 | Issue an available book | Loan created, available copies reduced by 1 |
| TC-05 | Issue when no copies are left | Rejected |
| TC-06 | Issue a 4th book to one member | Rejected |
| TC-07 | Issue the same book twice to one member | Rejected |
| TC-08 | Issue to a member with an overdue book | Rejected |
| TC-09 | Return on the due date | Fine Rs. 0 |
| TC-10 | Return 3 days late | Fine Rs. 15 |
| TC-11 | Return a book that was not issued | Rejected |
| TC-12 | Remove a book that is on loan | Rejected |
| TC-13 | Restart the program | All data is still there |
| TC-14 | Start with no data files | Starts with empty lists |
| TC-15 | Load a damaged file | Error shown, file not overwritten |
| TC-16 | Type letters where a number is expected | Asks again |

For date tests, pass the day number into the loan functions instead of reading the clock inside them.
