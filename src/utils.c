#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void str_trim(char *str)
{
    size_t len;
    size_t start = 0;

    if (str == NULL) {
        return;
    }

    len = strlen(str);
    while (start < len && isspace((unsigned char)str[start])) {
        start++;
    }

    while (len > start && isspace((unsigned char)str[len - 1])) {
        len--;
    }

    if (start > 0) {
        memmove(str, str + start, len - start);
    }
    str[len - start] = '\0';
}

int str_is_blank(const char *str)
{
    size_t i;

    if (str == NULL) {
        return 1;
    }

    for (i = 0; str[i] != '\0'; i++) {
        if (!isspace((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}

int str_contains_ci(const char *haystack, const char *needle)
{
    size_t i;
    size_t j;

    if (haystack == NULL || needle == NULL) {
        return 0;
    }

    if (needle[0] == '\0') {
        return 1;
    }

    for (i = 0; haystack[i] != '\0'; i++) {
        j = 0;
        while (haystack[i + j] != '\0' && needle[j] != '\0') {
            int c1 = tolower((unsigned char)haystack[i + j]);
            int c2 = tolower((unsigned char)needle[j]);
            if (c1 != c2) {
                break;
            }
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

int str_compare_ci(const char *a, const char *b)
{
    size_t i = 0;

    if (a == NULL && b == NULL) {
        return 0;
    }
    if (a == NULL) {
        return -1;
    }
    if (b == NULL) {
        return 1;
    }

    while (a[i] != '\0' && b[i] != '\0') {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) {
            return ca - cb;
        }
        i++;
    }

    return tolower((unsigned char)a[i]) - tolower((unsigned char)b[i]);
}

void str_copy_safe(char *dest, const char *src, size_t dest_size)
{
    size_t len;

    if (dest == NULL || dest_size == 0) {
        return;
    }

    if (src == NULL) {
        dest[0] = '\0';
        return;
    }

    len = strlen(src);
    if (len >= dest_size) {
        len = dest_size - 1;
    }
    memcpy(dest, src, len);
    dest[len] = '\0';
}

/* Howard Hinnant's civil-from-days / days-from-civil formulas (from DATA_DESIGN.md) */
int32_t days_from_civil(int y, int m, int d)
{
    int era;
    int yoe;
    int doy;
    int doe;

    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = y - era * 400;
    doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int32_t)(era * 146097 + doe - 719468);
}

void civil_from_days(int32_t days, int *y, int *m, int *d)
{
    int z = (int)days + 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int year = (int)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned day = doy - (153 * mp + 2) / 5 + 1;
    unsigned month = mp < 10 ? mp + 3 : mp - 9;

    year += (month <= 2);
    if (y != NULL) {
        *y = year;
    }
    if (m != NULL) {
        *m = (int)month;
    }
    if (d != NULL) {
        *d = (int)day;
    }
}

int32_t date_today(void)
{
    time_t now = time(NULL);
    struct tm *local = localtime(&now);

    if (local == NULL) {
        return days_from_civil(2026, 1, 1);
    }

    return days_from_civil(local->tm_year + 1900,
                           local->tm_mon + 1,
                           local->tm_mday);
}

void date_format(int32_t day, char *buf, size_t size)
{
    int y;
    int m;
    int d;

    if (buf == NULL || size == 0) {
        return;
    }

    if (day < 0) {
        str_copy_safe(buf, "Not returned", size);
        return;
    }

    civil_from_days(day, &y, &m, &d);
    snprintf(buf, size, "%04d-%02d-%02d", y, m, d);
}

void read_line(const char *prompt, char *buf, size_t size)
{
    size_t len;
    int ch;

    if (buf == NULL || size == 0) {
        return;
    }

    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }

    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }

    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* Clear any extra characters left on the input line */
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }

    str_trim(buf);
}

int read_int(const char *prompt, int *out_val)
{
    char line[64];
    char *endptr;
    long val;

    if (out_val == NULL) {
        return 0;
    }

    while (1) {
        if (prompt != NULL) {
            printf("%s", prompt);
            fflush(stdout);
        }

        if (fgets(line, sizeof(line), stdin) == NULL) {
            return 0;
        }

        if (strchr(line, '\n') == NULL) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
            }
        }

        str_trim(line);
        if (line[0] == '\0') {
            printf("Please enter a valid number.\n");
            continue;
        }

        errno = 0;
        val = strtol(line, &endptr, 10);
        if (errno == 0 && *endptr == '\0' && val >= INT_MIN && val <= INT_MAX) {
            *out_val = (int)val;
            return 1;
        }

        printf("Invalid number. Please try again.\n");
    }
}

const char *status_message(Status status)
{
    switch (status) {
        case LC_OK:
            return "Success.";
        case LC_ERR_NOT_FOUND:
            return "Record not found.";
        case LC_ERR_INVALID:
            return "Invalid input details provided.";
        case LC_ERR_NO_COPIES:
            return "No copies available.";
        case LC_ERR_LIMIT:
            return "Borrowing limit reached (maximum 3 books).";
        case LC_ERR_DUPLICATE:
            return "Member already has this book.";
        case LC_ERR_OVERDUE:
            return "Member has an overdue book. Return it first.";
        case LC_ERR_IN_USE:
            return "Cannot remove: currently on loan.";
        case LC_ERR_MEMORY:
            return "Out of memory.";
        case LC_ERR_FILE:
            return "Could not read or write data file.";
        default:
            return "Unknown error.";
    }
}
