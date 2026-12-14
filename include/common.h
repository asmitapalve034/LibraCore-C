#ifndef COMMON_H
#define COMMON_H

#include <stddef.h>
#include <stdint.h>

/* String field sizes */
#define TITLE_LEN        100
#define NAME_LEN          60
#define ISBN_LEN          20
#define PHONE_LEN         16

/* Library business rule constants */
#define LOAN_DAYS         14
#define MAX_LOANS          3
#define FINE_PER_DAY       5   /* rupees per late day */

/* Storage settings */
#define FILE_MAGIC       "LBC1"
#define INITIAL_CAPACITY   8

#define BOOKS_FILE       "data/books.dat"
#define MEMBERS_FILE     "data/members.dat"
#define LOANS_FILE       "data/loans.dat"

/* Status codes returned by business and storage functions */
typedef enum {
    LC_OK = 0,
    LC_ERR_NOT_FOUND,
    LC_ERR_INVALID,
    LC_ERR_NO_COPIES,
    LC_ERR_LIMIT,
    LC_ERR_DUPLICATE,
    LC_ERR_OVERDUE,
    LC_ERR_IN_USE,
    LC_ERR_MEMORY,
    LC_ERR_FILE
} Status;

/* Book record */
typedef struct {
    int32_t id;
    char    title[TITLE_LEN];
    char    author[NAME_LEN];
    char    isbn[ISBN_LEN];
    int32_t total_copies;
    int32_t is_active;          /* 1 = active, 0 = removed */
} Book;

/* Member record */
typedef struct {
    int32_t id;
    char    name[NAME_LEN];
    char    phone[PHONE_LEN];
    int32_t is_active;          /* 1 = active, 0 = removed */
} Member;

/* Loan record */
typedef struct {
    int32_t id;
    int32_t book_id;
    int32_t member_id;
    int32_t issue_day;          /* days since 1970-01-01 */
    int32_t due_day;
    int32_t return_day;         /* -1 = not returned yet */
} Loan;

/* Growable array for books */
typedef struct {
    Book   *items;
    size_t  count;
    size_t  capacity;
    int32_t next_id;
} BookList;

/* Growable array for members */
typedef struct {
    Member *items;
    size_t  count;
    size_t  capacity;
    int32_t next_id;
} MemberList;

/* Growable array for loans */
typedef struct {
    Loan   *items;
    size_t  count;
    size_t  capacity;
    int32_t next_id;
} LoanList;

/* Binary file header written at the start of each .dat file */
typedef struct {
    char    magic[4];           /* "LBC1" */
    int32_t record_size;        /* sizeof the record struct */
    int32_t count;
    int32_t next_id;
} FileHeader;

#endif
