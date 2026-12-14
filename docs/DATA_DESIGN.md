# Data design

## Constants and structures

```c
#include <stdint.h>

#define TITLE_LEN        100
#define NAME_LEN          60
#define ISBN_LEN          20
#define PHONE_LEN         16

#define LOAN_DAYS         14
#define MAX_LOANS          3
#define FINE_PER_DAY       5   /* rupees */

typedef struct {
    int32_t id;
    char    title[TITLE_LEN];
    char    author[NAME_LEN];
    char    isbn[ISBN_LEN];
    int32_t total_copies;
    int32_t is_active;          /* 0 = removed */
} Book;

typedef struct {
    int32_t id;
    char    name[NAME_LEN];
    char    phone[PHONE_LEN];
    int32_t is_active;
} Member;

typedef struct {
    int32_t id;
    int32_t book_id;
    int32_t member_id;
    int32_t issue_day;          /* days since 1970-01-01 */
    int32_t due_day;
    int32_t return_day;         /* -1 = not returned */
} Loan;
```

## In memory
Each record type is held in a growable array:

```c
typedef struct {
    Book  *items;
    size_t count;
    size_t capacity;
    int32_t next_id;
} BookList;
```

`MemberList` and `LoanList` follow the same pattern. When `count == capacity`, double the capacity with `realloc`, keeping the old pointer until the call succeeds.

## Files

| File | Contents |
|---|---|
| `data/books.dat` | Book records |
| `data/members.dat` | Member records |
| `data/loans.dat` | Loan records, including returned ones |

Each file is binary: a header followed by the records.

```c
typedef struct {
    char    magic[4];     /* "LBC1" */
    int32_t record_size;  /* sizeof the record type */
    int32_t count;
    int32_t next_id;
} FileHeader;
```

On load, reject a file whose `magic` or `record_size` does not match.

### Safe saving
Write to `name.tmp`, check that every `fwrite` and `fclose` succeeded, then `rename` it over the old file. On Windows, `rename` fails if the target exists, so `remove` the old file first.

### Limitation
Binary files are not guaranteed to work across different compilers or machines.

## Design decisions
- **Available copies are not stored.** They are `total_copies` minus the loans with `return_day == -1`, so the two files can never disagree.
- **Removal only sets `is_active = 0`**, so old loans still show the book and member.
- **IDs are never reused.**

## Calculations

Days since 1970-01-01 from a calendar date:

```c
int32_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
```

Get today's year, month and day with `time()` and `localtime()`.

Fine:

```c
int32_t loan_fine(int32_t due_day, int32_t return_day)
{
    int32_t late = return_day - due_day;
    return late > 0 ? late * FINE_PER_DAY : 0;
}
```
