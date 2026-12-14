#include "member.h"
#include "loan.h"
#include "utils.h"

#include <stdlib.h>
#include <string.h>

void member_list_init(MemberList *list)
{
    if (list == NULL) {
        return;
    }
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

void member_list_free(MemberList *list)
{
    if (list == NULL) {
        return;
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
    list->next_id = 1;
}

Member *member_find_by_id(const MemberList *list, int32_t id)
{
    size_t i;

    if (list == NULL || id <= 0) {
        return NULL;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].is_active && list->items[i].id == id) {
            return &list->items[i];
        }
    }
    return NULL;
}

const Member *member_find_any_by_id(const MemberList *list, int32_t id)
{
    size_t i;

    if (list == NULL || id <= 0) {
        return NULL;
    }

    for (i = 0; i < list->count; i++) {
        if (list->items[i].id == id) {
            return &list->items[i];
        }
    }
    return NULL;
}

Status member_add(MemberList *list,
                  const char *name,
                  const char *phone,
                  int32_t *out_id)
{
    char clean_name[NAME_LEN];
    char clean_phone[PHONE_LEN];
    Member *grown;
    size_t new_cap;
    Member member;

    if (list == NULL || name == NULL || phone == NULL) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(clean_name, name, sizeof(clean_name));
    str_copy_safe(clean_phone, phone, sizeof(clean_phone));
    str_trim(clean_name);
    str_trim(clean_phone);

    if (str_is_blank(clean_name) || str_is_blank(clean_phone)) {
        return LC_ERR_INVALID;
    }

    if (list->count == list->capacity) {
        new_cap = (list->capacity == 0) ? INITIAL_CAPACITY : list->capacity * 2;
        grown = (Member *)realloc(list->items, new_cap * sizeof(Member));
        if (grown == NULL) {
            return LC_ERR_MEMORY;
        }
        list->items = grown;
        list->capacity = new_cap;
    }

    memset(&member, 0, sizeof(member));
    member.id = list->next_id++;
    str_copy_safe(member.name, clean_name, sizeof(member.name));
    str_copy_safe(member.phone, clean_phone, sizeof(member.phone));
    member.is_active = 1;

    list->items[list->count++] = member;

    if (out_id != NULL) {
        *out_id = member.id;
    }
    return LC_OK;
}

Status member_update(MemberList *list,
                     int32_t id,
                     const char *name,
                     const char *phone)
{
    Member *member = member_find_by_id(list, id);
    char clean_name[NAME_LEN];
    char clean_phone[PHONE_LEN];

    if (member == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (name == NULL || phone == NULL) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(clean_name, name, sizeof(clean_name));
    str_copy_safe(clean_phone, phone, sizeof(clean_phone));
    str_trim(clean_name);
    str_trim(clean_phone);

    if (str_is_blank(clean_name) || str_is_blank(clean_phone)) {
        return LC_ERR_INVALID;
    }

    str_copy_safe(member->name, clean_name, sizeof(member->name));
    str_copy_safe(member->phone, clean_phone, sizeof(member->phone));

    return LC_OK;
}

Status member_remove(MemberList *list, const LoanList *loans, int32_t id)
{
    Member *member = member_find_by_id(list, id);

    if (member == NULL) {
        return LC_ERR_NOT_FOUND;
    }

    if (loan_count_active_for_member(loans, id) > 0) {
        return LC_ERR_IN_USE;
    }

    member->is_active = 0;
    return LC_OK;
}

size_t member_search(const MemberList *list,
                     const char *query,
                     size_t *out_indices,
                     size_t max_results)
{
    size_t i;
    size_t found = 0;
    int32_t query_id = -1;
    char clean_query[NAME_LEN];

    if (list == NULL || out_indices == NULL || max_results == 0) {
        return 0;
    }

    if (query == NULL) {
        clean_query[0] = '\0';
    } else {
        str_copy_safe(clean_query, query, sizeof(clean_query));
        str_trim(clean_query);
        query_id = (int32_t)strtol(clean_query, NULL, 10);
    }

    for (i = 0; i < list->count && found < max_results; i++) {
        const Member *m = &list->items[i];
        int match = 0;

        if (!m->is_active) {
            continue;
        }

        if (clean_query[0] == '\0') {
            match = 1;
        } else if (query_id > 0 && m->id == query_id) {
            match = 1;
        } else if (str_contains_ci(m->name, clean_query)) {
            match = 1;
        }

        if (match) {
            out_indices[found++] = i;
        }
    }

    return found;
}
