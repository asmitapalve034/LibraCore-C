#ifndef MEMBER_H
#define MEMBER_H

#include "common.h"

/* Initialize and free the dynamic member list */
void member_list_init(MemberList *list);
void member_list_free(MemberList *list);

/* Find an active member by ID, or NULL if not found / removed */
Member *member_find_by_id(const MemberList *list, int32_t id);

/* Find any member (even removed) by ID for displaying loan history */
const Member *member_find_any_by_id(const MemberList *list, int32_t id);

/* Register a new member; assigns ID into out_id (if non-NULL) */
Status member_add(MemberList *list,
                  const char *name,
                  const char *phone,
                  int32_t *out_id);

/* Update an existing active member */
Status member_update(MemberList *list,
                     int32_t id,
                     const char *name,
                     const char *phone);

/* Soft-remove a member (blocked if member currently holds a book) */
Status member_remove(MemberList *list, const LoanList *loans, int32_t id);

/* Search active members by ID or partial case-insensitive name */
size_t member_search(const MemberList *list,
                     const char *query,
                     size_t *out_indices,
                     size_t max_results);

#endif
