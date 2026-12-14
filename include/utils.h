#ifndef UTILS_H
#define UTILS_H

#include "common.h"
#include <stddef.h>
#include <stdint.h>

/* String helpers */
void str_trim(char *str);
int  str_is_blank(const char *str);
int  str_contains_ci(const char *haystack, const char *needle);
int  str_compare_ci(const char *a, const char *b);
void str_copy_safe(char *dest, const char *src, size_t dest_size);

/* Date helpers (days since 1970-01-01) */
int32_t days_from_civil(int y, int m, int d);
void    civil_from_days(int32_t days, int *y, int *m, int *d);
int32_t date_today(void);
void    date_format(int32_t day, char *buf, size_t size);

/* Console input helpers using fgets */
void read_line(const char *prompt, char *buf, size_t size);
int  read_int(const char *prompt, int *out_val);

/* Human-readable message for a Status code */
const char *status_message(Status status);

#endif
