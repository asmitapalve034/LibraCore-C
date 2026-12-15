#include "web.h"
#include "book.h"
#include "member.h"
#include "loan.h"
#include "storage.h"
#include "utils.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET socket_t;
#define CLOSE_SOCKET closesocket
#define INVALID_SOCK INVALID_SOCKET
#else
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
typedef int socket_t;
#define CLOSE_SOCKET close
#define INVALID_SOCK (-1)
#endif

#define REQ_BUF_SIZE 32768

/* Growable HTML response buffer */
typedef struct {
    char  *data;
    size_t len;
    size_t cap;
} HtmlBuf;

static int buf_init(HtmlBuf *b, size_t initial_cap)
{
    b->data = (char *)malloc(initial_cap);
    if (b->data == NULL) {
        b->len = 0;
        b->cap = 0;
        return 0;
    }
    b->data[0] = '\0';
    b->len = 0;
    b->cap = initial_cap;
    return 1;
}

static void buf_free(HtmlBuf *b)
{
    free(b->data);
    b->data = NULL;
    b->len = 0;
    b->cap = 0;
}

static int buf_ensure(HtmlBuf *b, size_t extra)
{
    size_t needed = b->len + extra + 1;
    size_t new_cap;
    char *grown;

    if (needed <= b->cap) {
        return 1;
    }

    new_cap = (b->cap == 0) ? 4096 : b->cap;
    while (new_cap < needed) {
        new_cap *= 2;
    }

    grown = (char *)realloc(b->data, new_cap);
    if (grown == NULL) {
        return 0;
    }
    b->data = grown;
    b->cap = new_cap;
    return 1;
}

static void buf_append_n(HtmlBuf *b, const char *str, size_t n)
{
    if (str == NULL || n == 0) {
        return;
    }
    if (!buf_ensure(b, n)) {
        return;
    }
    memcpy(b->data + b->len, str, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void buf_append(HtmlBuf *b, const char *str)
{
    if (str != NULL) {
        buf_append_n(b, str, strlen(str));
    }
}

static void buf_appendf(HtmlBuf *b, const char *fmt, ...)
{
    va_list args;
    va_list args_copy;
    int needed;

    va_start(args, fmt);
    va_copy(args_copy, args);
    needed = vsnprintf(NULL, 0, fmt, args_copy);
    va_end(args_copy);

    if (needed < 0) {
        va_end(args);
        return;
    }

    if (!buf_ensure(b, (size_t)needed)) {
        va_end(args);
        return;
    }

    vsnprintf(b->data + b->len, b->cap - b->len, fmt, args);
    b->len += (size_t)needed;
    va_end(args);
}

/* Escape HTML special characters so user input renders safely */
static void buf_append_html(HtmlBuf *b, const char *text)
{
    size_t i;

    if (text == NULL) {
        return;
    }

    for (i = 0; text[i] != '\0'; i++) {
        switch (text[i]) {
            case '&':
                buf_append(b, "&amp;");
                break;
            case '<':
                buf_append(b, "&lt;");
                break;
            case '>':
                buf_append(b, "&gt;");
                break;
            case '"':
                buf_append(b, "&quot;");
                break;
            case '\'':
                buf_append(b, "&#39;");
                break;
            default:
                buf_append_n(b, &text[i], 1);
                break;
        }
    }
}

/* URL decoding for query strings and application/x-www-form-urlencoded bodies */
static int hex_val(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return 10 + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'F') {
        return 10 + (ch - 'A');
    }
    return -1;
}

static void url_decode(char *dst, size_t dst_size, const char *src, size_t src_len)
{
    size_t i = 0;
    size_t out = 0;

    if (dst == NULL || dst_size == 0) {
        return;
    }

    while (i < src_len && out + 1 < dst_size) {
        if (src[i] == '+') {
            dst[out++] = ' ';
            i++;
        } else if (src[i] == '%' && i + 2 < src_len) {
            int hi = hex_val(src[i + 1]);
            int lo = hex_val(src[i + 2]);
            if (hi >= 0 && lo >= 0) {
                dst[out++] = (char)((hi << 4) | lo);
                i += 3;
            } else {
                dst[out++] = src[i++];
            }
        } else {
            dst[out++] = src[i++];
        }
    }
    dst[out] = '\0';
}

/* Extract a parameter value from key1=val1&key2=val2 */
static int form_get_param(const char *params,
                          const char *key,
                          char *out_val,
                          size_t out_size)
{
    size_t key_len;
    const char *p;

    if (out_val != NULL && out_size > 0) {
        out_val[0] = '\0';
    }

    if (params == NULL || key == NULL || out_val == NULL || out_size == 0) {
        return 0;
    }

    key_len = strlen(key);
    p = params;

    while (*p != '\0') {
        const char *amp = strchr(p, '&');
        size_t pair_len = (amp != NULL) ? (size_t)(amp - p) : strlen(p);
        const char *eq = (const char *)memchr(p, '=', pair_len);

        if (eq != NULL) {
            size_t klen = (size_t)(eq - p);
            if (klen == key_len && strncmp(p, key, key_len) == 0) {
                const char *val_start = eq + 1;
                size_t vlen = pair_len - klen - 1;
                url_decode(out_val, out_size, val_start, vlen);
                return 1;
            }
        }

        if (amp == NULL) {
            break;
        }
        p = amp + 1;
    }

    return 0;
}

static int32_t form_get_int(const char *params, const char *key, int32_t fallback)
{
    char buf[64];
    char *endptr;
    long val;

    if (!form_get_param(params, key, buf, sizeof(buf)) || buf[0] == '\0') {
        return fallback;
    }

    val = strtol(buf, &endptr, 10);
    if (*endptr != '\0') {
        return fallback;
    }
    return (int32_t)val;
}

/* Shared page header, navigation bar, and footer */
static void render_page_start(HtmlBuf *b,
                              const char *title,
                              const char *active_nav,
                              const char *msg,
                              int is_error)
{
    buf_append(b,
        "<!DOCTYPE html>\n"
        "<html lang=\"en\">\n"
        "<head>\n"
        "    <meta charset=\"UTF-8\">\n"
        "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
        "    <title>LibraCore-C | ");
    buf_append_html(b, title);
    buf_append(b,
        "</title>\n"
        "    <link rel=\"stylesheet\" href=\"/style.css\">\n"
        "</head>\n"
        "<body>\n"
        "    <nav class=\"navbar\">\n"
        "        <a href=\"/\" class=\"brand\">Libra<span>Core</span>-C</a>\n"
        "        <ul class=\"nav-links\">\n");

    buf_appendf(b, "            <li><a href=\"/\"%s>Dashboard</a></li>\n",
                strcmp(active_nav, "home") == 0 ? " class=\"active\"" : "");
    buf_appendf(b, "            <li><a href=\"/books\"%s>Books</a></li>\n",
                strcmp(active_nav, "books") == 0 ? " class=\"active\"" : "");
    buf_appendf(b, "            <li><a href=\"/members\"%s>Members</a></li>\n",
                strcmp(active_nav, "members") == 0 ? " class=\"active\"" : "");
    buf_appendf(b, "            <li><a href=\"/issue\"%s>Issue Book</a></li>\n",
                strcmp(active_nav, "issue") == 0 ? " class=\"active\"" : "");
    buf_appendf(b, "            <li><a href=\"/return\"%s>Return Book</a></li>\n",
                strcmp(active_nav, "return") == 0 ? " class=\"active\"" : "");
    buf_appendf(b, "            <li><a href=\"/reports\"%s>Reports</a></li>\n",
                strcmp(active_nav, "reports") == 0 ? " class=\"active\"" : "");

    buf_append(b,
        "        </ul>\n"
        "    </nav>\n"
        "    <main class=\"container\">\n");

    if (msg != NULL && msg[0] != '\0') {
        buf_appendf(b, "        <div class=\"alert %s\">",
                    is_error ? "alert-error" : "alert-success");
        buf_append_html(b, msg);
        buf_append(b, "</div>\n");
    }
}

static void render_page_end(HtmlBuf *b)
{
    buf_append(b,
        "    </main>\n"
        "    <footer class=\"footer\">\n"
        "        LibraCore-C &bull; Pure C11 Backend with HTML5 &amp; CSS3 Frontend\n"
        "    </footer>\n"
        "</body>\n"
        "</html>\n");
}

/* Page 1: Dashboard */
static void render_dashboard(HtmlBuf *b,
                             const BookList *books,
                             const MemberList *members,
                             const LoanList *loans)
{
    size_t i;
    int active_books = 0;
    int active_members = 0;
    int issued_count = 0;
    int overdue_count = 0;
    int32_t today = date_today();

    for (i = 0; i < books->count; i++) {
        if (books->items[i].is_active) {
            active_books++;
        }
    }
    for (i = 0; i < members->count; i++) {
        if (members->items[i].is_active) {
            active_members++;
        }
    }
    for (i = 0; i < loans->count; i++) {
        if (loans->items[i].return_day == -1) {
            issued_count++;
            if (loans->items[i].due_day < today) {
                overdue_count++;
            }
        }
    }

    render_page_start(b, "Dashboard", "home", NULL, 0);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Library Management Dashboard</h1>\n"
        "            <p>Live C11 backend connected to binary files in <code>data/</code>.</p>\n"
        "        </div>\n"
        "        <section class=\"stats-grid\">\n");
    buf_appendf(b,
        "            <div class=\"stat-card\"><div class=\"stat-label\">Active Books</div><div class=\"stat-value\">%d</div></div>\n",
        active_books);
    buf_appendf(b,
        "            <div class=\"stat-card accent\"><div class=\"stat-label\">Active Members</div><div class=\"stat-value\">%d</div></div>\n",
        active_members);
    buf_appendf(b,
        "            <div class=\"stat-card\"><div class=\"stat-label\">Books Issued</div><div class=\"stat-value\">%d</div></div>\n",
        issued_count);
    buf_appendf(b,
        "            <div class=\"stat-card warn\"><div class=\"stat-label\">Overdue Loans</div><div class=\"stat-value\">%d</div></div>\n",
        overdue_count);

    buf_append(b,
        "        </section>\n"
        "        <div class=\"two-col\">\n"
        "            <section class=\"card\">\n"
        "                <h2>Quick Actions</h2>\n"
        "                <div class=\"actions-cell\">\n"
        "                    <a href=\"/books\" class=\"btn btn-primary\">Manage Books</a>\n"
        "                    <a href=\"/members\" class=\"btn btn-primary\">Manage Members</a>\n"
        "                    <a href=\"/issue\" class=\"btn btn-accent\">Issue a Book</a>\n"
        "                    <a href=\"/return\" class=\"btn btn-secondary\">Return a Book</a>\n"
        "                    <a href=\"/reports\" class=\"btn btn-secondary\">View Reports</a>\n"
        "                </div>\n"
        "            </section>\n"
        "            <section class=\"card\">\n"
        "                <h2>Library Business Rules</h2>\n"
        "                <ul class=\"rules-list\">\n");
    buf_appendf(b, "                    <li>Standard loan period: <strong>%d days</strong></li>\n", LOAN_DAYS);
    buf_appendf(b, "                    <li>Maximum books per member: <strong>%d books</strong></li>\n", MAX_LOANS);
    buf_appendf(b, "                    <li>Late return fine: <strong>Rs. %d per day</strong></li>\n", FINE_PER_DAY);
    buf_append(b,
        "                    <li>Same book cannot be issued twice to one member at a time</li>\n"
        "                    <li>Members with overdue books cannot borrow until returned</li>\n"
        "                </ul>\n"
        "            </section>\n"
        "        </div>\n");

    render_page_end(b);
}

/* Page 2: Books */
static void render_books_page(HtmlBuf *b,
                              const BookList *books,
                              const LoanList *loans,
                              const char *query,
                              const char *sort_mode,
                              int32_t edit_id,
                              const char *msg,
                              int is_error)
{
    const Book *editing = (edit_id > 0) ? book_find_by_id(books, edit_id) : NULL;
    int sort_by_title = (sort_mode != NULL && strcmp(sort_mode, "title") == 0) ? 1 : 0;
    Book *sorted = NULL;
    size_t sorted_count = 0;
    size_t i;
    int shown = 0;
    int32_t query_id = -1;

    render_page_start(b, "Books", "books", msg, is_error);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Books Management</h1>\n"
        "            <p>Add, update, search, sort, and remove library books.</p>\n"
        "        </div>\n");

    /* Add or Edit Book Card */
    buf_append(b, "        <section class=\"card\">\n");
    if (editing != NULL) {
        buf_appendf(b, "            <h2>Edit Book #%" PRId32 "</h2>\n", editing->id);
        buf_append(b, "            <form action=\"/books/update\" method=\"post\">\n");
        buf_appendf(b, "                <input type=\"hidden\" name=\"id\" value=\"%" PRId32 "\">\n", editing->id);
    } else {
        buf_append(b,
            "            <h2>Add New Book</h2>\n"
            "            <form action=\"/books/add\" method=\"post\">\n");
    }

    buf_append(b,
        "                <div class=\"form-grid\">\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"title\">Book Title</label>\n"
        "                        <input type=\"text\" id=\"title\" name=\"title\" value=\"");
    if (editing != NULL) {
        buf_append_html(b, editing->title);
    }
    buf_append(b,
        "\" placeholder=\"e.g. The C Programming Language\" required>\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"author\">Author</label>\n"
        "                        <input type=\"text\" id=\"author\" name=\"author\" value=\"");
    if (editing != NULL) {
        buf_append_html(b, editing->author);
    }
    buf_append(b,
        "\" placeholder=\"e.g. Brian Kernighan\" required>\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"isbn\">ISBN</label>\n"
        "                        <input type=\"text\" id=\"isbn\" name=\"isbn\" value=\"");
    if (editing != NULL) {
        buf_append_html(b, editing->isbn);
    }
    buf_append(b,
        "\" placeholder=\"e.g. 9780131103627\">\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"copies\">Total Copies</label>\n"
        "                        <input type=\"number\" id=\"copies\" name=\"copies\" min=\"1\" value=\"");
    buf_appendf(b, "%" PRId32, (editing != NULL) ? editing->total_copies : 1);
    buf_append(b,
        "\" required>\n"
        "                    </div>\n"
        "                </div>\n");

    if (editing != NULL) {
        buf_append(b,
            "                <button type=\"submit\" class=\"btn btn-accent\">Save Changes</button>\n"
            "                <a href=\"/books\" class=\"btn btn-secondary\">Cancel</a>\n");
    } else {
        buf_append(b, "                <button type=\"submit\" class=\"btn btn-primary\">Add Book</button>\n");
    }
    buf_append(b, "            </form>\n        </section>\n");

    /* Catalog Card */
    buf_append(b,
        "        <section class=\"card\">\n"
        "            <h2>Book Catalog</h2>\n"
        "            <form action=\"/books\" method=\"get\" class=\"toolbar\">\n"
        "                <input type=\"text\" name=\"q\" value=\"");
    if (query != NULL) {
        buf_append_html(b, query);
    }
    buf_append(b, "\" placeholder=\"Search by ID, title, or author...\">\n"
                  "                <select name=\"sort\">\n");
    buf_appendf(b, "                    <option value=\"id\"%s>Sort by ID</option>\n",
                !sort_by_title ? " selected" : "");
    buf_appendf(b, "                    <option value=\"title\"%s>Sort by Title</option>\n",
                sort_by_title ? " selected" : "");
    buf_append(b,
        "                </select>\n"
        "                <button type=\"submit\" class=\"btn btn-primary\">Search / Sort</button>\n"
        "                <a href=\"/books\" class=\"btn btn-secondary\">Reset</a>\n"
        "            </form>\n"
        "            <div class=\"table-wrap\">\n"
        "                <table>\n"
        "                    <thead>\n"
        "                        <tr>\n"
        "                            <th>ID</th>\n"
        "                            <th>Title</th>\n"
        "                            <th>Author</th>\n"
        "                            <th>ISBN</th>\n"
        "                            <th>Available / Total</th>\n"
        "                            <th>Status</th>\n"
        "                            <th>Actions</th>\n"
        "                        </tr>\n"
        "                    </thead>\n"
        "                    <tbody>\n");

    if (query != NULL && query[0] != '\0') {
        query_id = (int32_t)strtol(query, NULL, 10);
    }

    if (book_get_sorted(books, sort_by_title, &sorted, &sorted_count) == LC_OK) {
        for (i = 0; i < sorted_count; i++) {
            const Book *bk = &sorted[i];
            int match = 1;

            if (query != NULL && query[0] != '\0') {
                match = (query_id > 0 && bk->id == query_id) ||
                        str_contains_ci(bk->title, query) ||
                        str_contains_ci(bk->author, query);
            }

            if (!match) {
                continue;
            }

            {
                int32_t avail = book_available_copies(books, loans, bk->id);
                buf_append(b, "                        <tr>\n");
                buf_appendf(b, "                            <td>%" PRId32 "</td>\n", bk->id);
                buf_append(b, "                            <td>");
                buf_append_html(b, bk->title);
                buf_append(b, "</td>\n                            <td>");
                buf_append_html(b, bk->author);
                buf_append(b, "</td>\n                            <td>");
                buf_append_html(b, bk->isbn[0] ? bk->isbn : "-");
                buf_appendf(b, "</td>\n                            <td>%" PRId32 " / %" PRId32 "</td>\n",
                            avail, bk->total_copies);
                if (avail > 0) {
                    buf_append(b, "                            <td><span class=\"badge badge-ok\">Available</span></td>\n");
                } else {
                    buf_append(b, "                            <td><span class=\"badge badge-danger\">Out of Stock</span></td>\n");
                }
                buf_append(b, "                            <td class=\"actions-cell\">\n");
                buf_appendf(b, "                                <a href=\"/books?edit=%" PRId32 "\" class=\"btn btn-secondary btn-sm\">Edit</a>\n",
                            bk->id);
                buf_append(b, "                                <form action=\"/books/remove\" method=\"post\" class=\"inline-form\">\n");
                buf_appendf(b, "                                    <input type=\"hidden\" name=\"id\" value=\"%" PRId32 "\">\n",
                            bk->id);
                buf_append(b, "                                    <button type=\"submit\" class=\"btn btn-danger btn-sm\">Remove</button>\n"
                              "                                </form>\n"
                              "                            </td>\n"
                              "                        </tr>\n");
                shown++;
            }
        }
        free(sorted);
    }

    if (shown == 0) {
        buf_append(b,
            "                        <tr><td colspan=\"7\">No matching books found.</td></tr>\n");
    }

    buf_append(b,
        "                    </tbody>\n"
        "                </table>\n"
        "            </div>\n"
        "        </section>\n");

    render_page_end(b);
}

/* Page 3: Members */
static void render_members_page(HtmlBuf *b,
                                const MemberList *members,
                                const LoanList *loans,
                                const char *query,
                                int32_t edit_id,
                                const char *msg,
                                int is_error)
{
    const Member *editing = (edit_id > 0) ? member_find_by_id(members, edit_id) : NULL;
    size_t i;
    int shown = 0;
    int32_t query_id = -1;

    render_page_start(b, "Members", "members", msg, is_error);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Members Management</h1>\n"
        "            <p>Register, update, search, and remove library members.</p>\n"
        "        </div>\n");

    buf_append(b, "        <section class=\"card\">\n");
    if (editing != NULL) {
        buf_appendf(b, "            <h2>Edit Member #%" PRId32 "</h2>\n", editing->id);
        buf_append(b, "            <form action=\"/members/update\" method=\"post\">\n");
        buf_appendf(b, "                <input type=\"hidden\" name=\"id\" value=\"%" PRId32 "\">\n", editing->id);
    } else {
        buf_append(b,
            "            <h2>Register New Member</h2>\n"
            "            <form action=\"/members/add\" method=\"post\">\n");
    }

    buf_append(b,
        "                <div class=\"form-grid\">\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"name\">Full Name</label>\n"
        "                        <input type=\"text\" id=\"name\" name=\"name\" value=\"");
    if (editing != NULL) {
        buf_append_html(b, editing->name);
    }
    buf_append(b,
        "\" placeholder=\"e.g. Aarav Sharma\" required>\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"phone\">Phone Number</label>\n"
        "                        <input type=\"text\" id=\"phone\" name=\"phone\" value=\"");
    if (editing != NULL) {
        buf_append_html(b, editing->phone);
    }
    buf_append(b,
        "\" placeholder=\"e.g. 9876543210\" required>\n"
        "                    </div>\n"
        "                </div>\n");

    if (editing != NULL) {
        buf_append(b,
            "                <button type=\"submit\" class=\"btn btn-accent\">Save Changes</button>\n"
            "                <a href=\"/members\" class=\"btn btn-secondary\">Cancel</a>\n");
    } else {
        buf_append(b, "                <button type=\"submit\" class=\"btn btn-primary\">Register Member</button>\n");
    }
    buf_append(b, "            </form>\n        </section>\n");

    buf_append(b,
        "        <section class=\"card\">\n"
        "            <h2>Registered Members</h2>\n"
        "            <form action=\"/members\" method=\"get\" class=\"toolbar\">\n"
        "                <input type=\"text\" name=\"q\" value=\"");
    if (query != NULL) {
        buf_append_html(b, query);
    }
    buf_append(b,
        "\" placeholder=\"Search by Member ID or Name...\">\n"
        "                <button type=\"submit\" class=\"btn btn-primary\">Search</button>\n"
        "                <a href=\"/members\" class=\"btn btn-secondary\">Show All</a>\n"
        "            </form>\n"
        "            <div class=\"table-wrap\">\n"
        "                <table>\n"
        "                    <thead>\n"
        "                        <tr>\n"
        "                            <th>ID</th>\n"
        "                            <th>Name</th>\n"
        "                            <th>Phone</th>\n"
        "                            <th>Active Loans</th>\n"
        "                            <th>Actions</th>\n"
        "                        </tr>\n"
        "                    </thead>\n"
        "                    <tbody>\n");

    if (query != NULL && query[0] != '\0') {
        query_id = (int32_t)strtol(query, NULL, 10);
    }

    for (i = 0; i < members->count; i++) {
        const Member *m = &members->items[i];
        int match = 1;

        if (!m->is_active) {
            continue;
        }

        if (query != NULL && query[0] != '\0') {
            match = (query_id > 0 && m->id == query_id) ||
                    str_contains_ci(m->name, query);
        }

        if (!match) {
            continue;
        }

        {
            int active = loan_count_active_for_member(loans, m->id);
            buf_append(b, "                        <tr>\n");
            buf_appendf(b, "                            <td>%" PRId32 "</td>\n", m->id);
            buf_append(b, "                            <td>");
            buf_append_html(b, m->name);
            buf_append(b, "</td>\n                            <td>");
            buf_append_html(b, m->phone);
            buf_appendf(b, "</td>\n                            <td><span class=\"badge %s\">%d / %d</span></td>\n",
                        (active >= MAX_LOANS) ? "badge-danger" : (active > 0 ? "badge-warn" : "badge-ok"),
                        active, MAX_LOANS);
            buf_append(b, "                            <td class=\"actions-cell\">\n");
            buf_appendf(b, "                                <a href=\"/reports?tab=history&amp;member_id=%" PRId32 "\" class=\"btn btn-secondary btn-sm\">History</a>\n",
                        m->id);
            buf_appendf(b, "                                <a href=\"/members?edit=%" PRId32 "\" class=\"btn btn-secondary btn-sm\">Edit</a>\n",
                        m->id);
            buf_append(b, "                                <form action=\"/members/remove\" method=\"post\" class=\"inline-form\">\n");
            buf_appendf(b, "                                    <input type=\"hidden\" name=\"id\" value=\"%" PRId32 "\">\n",
                        m->id);
            buf_append(b, "                                    <button type=\"submit\" class=\"btn btn-danger btn-sm\">Remove</button>\n"
                          "                                </form>\n"
                          "                            </td>\n"
                          "                        </tr>\n");
            shown++;
        }
    }

    if (shown == 0) {
        buf_append(b, "                        <tr><td colspan=\"5\">No matching members found.</td></tr>\n");
    }

    buf_append(b,
        "                    </tbody>\n"
        "                </table>\n"
        "            </div>\n"
        "        </section>\n");

    render_page_end(b);
}

/* Page 4: Issue Book */
static void render_issue_page(HtmlBuf *b,
                              const BookList *books,
                              const MemberList *members,
                              const LoanList *loans,
                              const char *msg,
                              int is_error)
{
    size_t i;
    int member_opts = 0;
    int book_opts = 0;

    render_page_start(b, "Issue Book", "issue", msg, is_error);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Issue a Book</h1>\n"
        "            <p>Select a member and an available book. Due date is automatically set to 14 days from today.</p>\n"
        "        </div>\n"
        "        <div class=\"two-col\">\n"
        "            <section class=\"card\">\n"
        "                <h2>Issue Form</h2>\n"
        "                <form action=\"/issue\" method=\"post\">\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"member_id\">Select Member</label>\n"
        "                        <select id=\"member_id\" name=\"member_id\" required>\n");

    for (i = 0; i < members->count; i++) {
        const Member *m = &members->items[i];
        if (!m->is_active) {
            continue;
        }
        buf_appendf(b, "                            <option value=\"%" PRId32 "\">#%" PRId32 " - ",
                    m->id, m->id);
        buf_append_html(b, m->name);
        buf_appendf(b, " (%d/%d loans)</option>\n",
                    loan_count_active_for_member(loans, m->id), MAX_LOANS);
        member_opts++;
    }
    if (member_opts == 0) {
        buf_append(b, "                            <option value=\"\">No active members</option>\n");
    }

    buf_append(b,
        "                        </select>\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"book_id\">Select Book</label>\n"
        "                        <select id=\"book_id\" name=\"book_id\" required>\n");

    for (i = 0; i < books->count; i++) {
        const Book *bk = &books->items[i];
        int32_t avail;
        if (!bk->is_active) {
            continue;
        }
        avail = book_available_copies(books, loans, bk->id);
        buf_appendf(b, "                            <option value=\"%" PRId32 "\">#%" PRId32 " - ",
                    bk->id, bk->id);
        buf_append_html(b, bk->title);
        buf_appendf(b, " (%" PRId32 " available)</option>\n", avail);
        book_opts++;
    }
    if (book_opts == 0) {
        buf_append(b, "                            <option value=\"\">No active books</option>\n");
    }

    buf_append(b,
        "                        </select>\n"
        "                    </div>\n"
        "                    <button type=\"submit\" class=\"btn btn-accent\">Issue Book</button>\n"
        "                </form>\n"
        "            </section>\n"
        "            <section class=\"card\">\n"
        "                <h2>Borrowing Checks</h2>\n"
        "                <ul class=\"rules-list\">\n"
        "                    <li>Member must be registered and active.</li>\n"
        "                    <li>Member cannot have any overdue unreturned book.</li>\n"
        "                    <li>Member can borrow at most <strong>3 books</strong> at once.</li>\n"
        "                    <li>Member cannot borrow a second copy of the same book.</li>\n"
        "                    <li>Book must have at least 1 available copy.</li>\n"
        "                </ul>\n"
        "            </section>\n"
        "        </div>\n");

    render_page_end(b);
}

/* Page 5: Return Book */
static void render_return_page(HtmlBuf *b,
                               const BookList *books,
                               const MemberList *members,
                               const LoanList *loans,
                               const char *msg,
                               int is_error)
{
    size_t i;
    int active_count = 0;
    int32_t today = date_today();

    render_page_start(b, "Return Book", "return", msg, is_error);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Return a Book</h1>\n"
        "            <p>Mark an active loan as returned and calculate late fine (Rs. 5 per day past due date).</p>\n"
        "        </div>\n"
        "        <section class=\"card\">\n"
        "            <h2>Return by ID</h2>\n"
        "            <form action=\"/return\" method=\"post\">\n"
        "                <div class=\"form-grid\">\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"member_id\">Member ID</label>\n"
        "                        <input type=\"number\" id=\"member_id\" name=\"member_id\" min=\"1\" placeholder=\"Enter Member ID\" required>\n"
        "                    </div>\n"
        "                    <div class=\"form-group\">\n"
        "                        <label for=\"book_id\">Book ID</label>\n"
        "                        <input type=\"number\" id=\"book_id\" name=\"book_id\" min=\"1\" placeholder=\"Enter Book ID\" required>\n"
        "                    </div>\n"
        "                </div>\n"
        "                <button type=\"submit\" class=\"btn btn-primary\">Return Book</button>\n"
        "            </form>\n"
        "        </section>\n"
        "        <section class=\"card\">\n"
        "            <h2>Currently Issued Books</h2>\n"
        "            <div class=\"table-wrap\">\n"
        "                <table>\n"
        "                    <thead>\n"
        "                        <tr>\n"
        "                            <th>Loan ID</th>\n"
        "                            <th>Member</th>\n"
        "                            <th>Book</th>\n"
        "                            <th>Issue Date</th>\n"
        "                            <th>Due Date</th>\n"
        "                            <th>Current Fine</th>\n"
        "                            <th>Action</th>\n"
        "                        </tr>\n"
        "                    </thead>\n"
        "                    <tbody>\n");

    for (i = 0; i < loans->count; i++) {
        const Loan *l = &loans->items[i];
        const Book *bk;
        const Member *m;
        char issue_buf[20];
        char due_buf[20];
        int32_t fine;

        if (l->return_day != -1) {
            continue;
        }

        bk = book_find_any_by_id(books, l->book_id);
        m = member_find_any_by_id(members, l->member_id);
        date_format(l->issue_day, issue_buf, sizeof(issue_buf));
        date_format(l->due_day, due_buf, sizeof(due_buf));
        fine = loan_fine(l->due_day, today);

        buf_append(b, "                        <tr>\n");
        buf_appendf(b, "                            <td>%" PRId32 "</td>\n", l->id);
        buf_append(b, "                            <td>");
        buf_append_html(b, m ? m->name : "Unknown");
        buf_appendf(b, " (#%" PRId32 ")</td>\n                            <td>", l->member_id);
        buf_append_html(b, bk ? bk->title : "Unknown");
        buf_appendf(b, " (#%" PRId32 ")</td>\n", l->book_id);
        buf_appendf(b, "                            <td>%s</td>\n", issue_buf);
        buf_appendf(b, "                            <td>%s</td>\n", due_buf);
        buf_appendf(b, "                            <td><span class=\"badge %s\">Rs. %" PRId32 "</span></td>\n",
                    fine > 0 ? "badge-danger" : "badge-ok", fine);
        buf_append(b,
            "                            <td>\n"
            "                                <form action=\"/return\" method=\"post\" class=\"inline-form\">\n");
        buf_appendf(b, "                                    <input type=\"hidden\" name=\"member_id\" value=\"%" PRId32 "\">\n",
                    l->member_id);
        buf_appendf(b, "                                    <input type=\"hidden\" name=\"book_id\" value=\"%" PRId32 "\">\n",
                    l->book_id);
        buf_append(b,
            "                                    <button type=\"submit\" class=\"btn btn-primary btn-sm\">Return Now</button>\n"
            "                                </form>\n"
            "                            </td>\n"
            "                        </tr>\n");
        active_count++;
    }

    if (active_count == 0) {
        buf_append(b, "                        <tr><td colspan=\"7\">No books are currently issued.</td></tr>\n");
    }

    buf_append(b,
        "                    </tbody>\n"
        "                </table>\n"
        "            </div>\n"
        "        </section>\n");

    render_page_end(b);
}

/* Page 6: Reports */
static void render_reports_page(HtmlBuf *b,
                                const BookList *books,
                                const MemberList *members,
                                const LoanList *loans,
                                const char *tab,
                                int32_t member_id)
{
    const char *active_tab = (tab != NULL && tab[0] != '\0') ? tab : "issued";
    int32_t today = date_today();
    size_t i;
    int shown = 0;

    render_page_start(b, "Reports", "reports", NULL, 0);

    buf_append(b,
        "        <div class=\"page-header\">\n"
        "            <h1>Library Reports</h1>\n"
        "            <p>View issued books, overdue books, and member borrowing history.</p>\n"
        "        </div>\n"
        "        <div class=\"tabs\">\n");
    buf_appendf(b, "            <a href=\"/reports?tab=issued\" class=\"tab-link%s\">Issued Books</a>\n",
                strcmp(active_tab, "issued") == 0 ? " active" : "");
    buf_appendf(b, "            <a href=\"/reports?tab=overdue\" class=\"tab-link%s\">Overdue Books</a>\n",
                strcmp(active_tab, "overdue") == 0 ? " active" : "");
    buf_appendf(b, "            <a href=\"/reports?tab=history\" class=\"tab-link%s\">Member History</a>\n",
                strcmp(active_tab, "history") == 0 ? " active" : "");
    buf_append(b, "        </div>\n");

    if (strcmp(active_tab, "history") == 0) {
        buf_append(b,
            "        <section class=\"card\">\n"
            "            <h2>Member Loan History</h2>\n"
            "            <form action=\"/reports\" method=\"get\" class=\"toolbar\">\n"
            "                <input type=\"hidden\" name=\"tab\" value=\"history\">\n"
            "                <select name=\"member_id\" required>\n"
            "                    <option value=\"\">-- Select Member --</option>\n");

        for (i = 0; i < members->count; i++) {
            const Member *m = &members->items[i];
            buf_appendf(b, "                    <option value=\"%" PRId32 "\"%s>#%" PRId32 " - ",
                        m->id, (m->id == member_id) ? " selected" : "", m->id);
            buf_append_html(b, m->name);
            if (!m->is_active) {
                buf_append(b, " (Removed)");
            }
            buf_append(b, "</option>\n");
        }

        buf_append(b,
            "                </select>\n"
            "                <button type=\"submit\" class=\"btn btn-primary\">View History</button>\n"
            "            </form>\n"
            "            <div class=\"table-wrap\">\n"
            "                <table>\n"
            "                    <thead>\n"
            "                        <tr>\n"
            "                            <th>Loan ID</th>\n"
            "                            <th>Book Title</th>\n"
            "                            <th>Issue Date</th>\n"
            "                            <th>Due Date</th>\n"
            "                            <th>Return Date</th>\n"
            "                            <th>Status</th>\n"
            "                            <th>Fine</th>\n"
            "                        </tr>\n"
            "                    </thead>\n"
            "                    <tbody>\n");

        if (member_id > 0) {
            for (i = 0; i < loans->count; i++) {
                const Loan *l = &loans->items[i];
                const Book *bk;
                char issue_buf[20];
                char due_buf[20];
                char ret_buf[20];
                int32_t fine;

                if (l->member_id != member_id) {
                    continue;
                }

                bk = book_find_any_by_id(books, l->book_id);
                date_format(l->issue_day, issue_buf, sizeof(issue_buf));
                date_format(l->due_day, due_buf, sizeof(due_buf));
                date_format(l->return_day, ret_buf, sizeof(ret_buf));
                fine = (l->return_day >= 0) ? loan_fine(l->due_day, l->return_day)
                                            : loan_fine(l->due_day, today);

                buf_append(b, "                        <tr>\n");
                buf_appendf(b, "                            <td>%" PRId32 "</td>\n", l->id);
                buf_append(b, "                            <td>");
                buf_append_html(b, bk ? bk->title : "Unknown");
                buf_append(b, "</td>\n");
                buf_appendf(b, "                            <td>%s</td>\n", issue_buf);
                buf_appendf(b, "                            <td>%s</td>\n", due_buf);
                buf_appendf(b, "                            <td>%s</td>\n", ret_buf);

                if (l->return_day >= 0) {
                    buf_append(b, "                            <td><span class=\"badge badge-muted\">Returned</span></td>\n");
                } else if (l->due_day < today) {
                    buf_append(b, "                            <td><span class=\"badge badge-danger\">Overdue</span></td>\n");
                } else {
                    buf_append(b, "                            <td><span class=\"badge badge-ok\">Issued</span></td>\n");
                }
                buf_appendf(b, "                            <td>Rs. %" PRId32 "</td>\n", fine);
                buf_append(b, "                        </tr>\n");
                shown++;
            }
        }

        if (shown == 0) {
            buf_append(b, "                        <tr><td colspan=\"7\">Select a member to view loan records.</td></tr>\n");
        }

        buf_append(b,
            "                    </tbody>\n"
            "                </table>\n"
            "            </div>\n"
            "        </section>\n");
    } else {
        int only_overdue = (strcmp(active_tab, "overdue") == 0);

        buf_append(b, "        <section class=\"card\">\n");
        buf_appendf(b, "            <h2>%s</h2>\n",
                    only_overdue ? "Overdue Books Report" : "Issued Books Report");
        buf_append(b,
            "            <div class=\"table-wrap\">\n"
            "                <table>\n"
            "                    <thead>\n"
            "                        <tr>\n"
            "                            <th>Loan ID</th>\n"
            "                            <th>Book Title</th>\n"
            "                            <th>Member Name</th>\n"
            "                            <th>Issue Date</th>\n"
            "                            <th>Due Date</th>\n"
            "                            <th>Status</th>\n"
            "                            <th>Fine</th>\n"
            "                        </tr>\n"
            "                    </thead>\n"
            "                    <tbody>\n");

        for (i = 0; i < loans->count; i++) {
            const Loan *l = &loans->items[i];
            const Book *bk;
            const Member *m;
            char issue_buf[20];
            char due_buf[20];
            int32_t fine;
            int is_late;

            if (l->return_day != -1) {
                continue;
            }
            is_late = (l->due_day < today);
            if (only_overdue && !is_late) {
                continue;
            }

            bk = book_find_any_by_id(books, l->book_id);
            m = member_find_any_by_id(members, l->member_id);
            date_format(l->issue_day, issue_buf, sizeof(issue_buf));
            date_format(l->due_day, due_buf, sizeof(due_buf));
            fine = loan_fine(l->due_day, today);

            buf_append(b, "                        <tr>\n");
            buf_appendf(b, "                            <td>%" PRId32 "</td>\n", l->id);
            buf_append(b, "                            <td>");
            buf_append_html(b, bk ? bk->title : "Unknown");
            buf_append(b, "</td>\n                            <td>");
            buf_append_html(b, m ? m->name : "Unknown");
            buf_append(b, "</td>\n");
            buf_appendf(b, "                            <td>%s</td>\n", issue_buf);
            buf_appendf(b, "                            <td>%s</td>\n", due_buf);
            if (is_late) {
                buf_append(b, "                            <td><span class=\"badge badge-danger\">Overdue</span></td>\n");
            } else {
                buf_append(b, "                            <td><span class=\"badge badge-ok\">On Time</span></td>\n");
            }
            buf_appendf(b, "                            <td>Rs. %" PRId32 "</td>\n", fine);
            buf_append(b, "                        </tr>\n");
            shown++;
        }

        if (shown == 0) {
            buf_appendf(b, "                        <tr><td colspan=\"7\">%s</td></tr>\n",
                        only_overdue ? "No overdue books." : "No books currently issued.");
        }

        buf_append(b,
            "                    </tbody>\n"
            "                </table>\n"
            "            </div>\n"
            "        </section>\n");
    }

    render_page_end(b);
}

/* Send an HTTP response completely */
static void send_all(socket_t sock, const char *data, size_t len)
{
    size_t sent = 0;

    while (sent < len) {
        int chunk = (int)((len - sent) > 32768 ? 32768 : (len - sent));
#ifdef _WIN32
        int n = send(sock, data + sent, chunk, 0);
#else
        ssize_t n = send(sock, data + sent, (size_t)chunk, 0);
#endif
        if (n <= 0) {
            break;
        }
        sent += (size_t)n;
    }
}

static void send_http_response(socket_t client,
                               const char *status_line,
                               const char *content_type,
                               const char *body,
                               size_t body_len)
{
    char header[512];
    int hlen = snprintf(header, sizeof(header),
                        "HTTP/1.1 %s\r\n"
                        "Content-Type: %s\r\n"
                        "Content-Length: %lu\r\n"
                        "Connection: close\r\n"
                        "\r\n",
                        status_line,
                        content_type,
                        (unsigned long)body_len);
    if (hlen > 0) {
        send_all(client, header, (size_t)hlen);
        if (body != NULL && body_len > 0) {
            send_all(client, body, body_len);
        }
    }
}

static void serve_css(socket_t client)
{
    FILE *fp = fopen("web/style.css", "rb");
    long file_size;
    char *css;

    if (fp != NULL) {
        if (fseek(fp, 0, SEEK_END) == 0) {
            file_size = ftell(fp);
            if (file_size > 0 && fseek(fp, 0, SEEK_SET) == 0) {
                css = (char *)malloc((size_t)file_size);
                if (css != NULL) {
                    size_t read_n = fread(css, 1, (size_t)file_size, fp);
                    fclose(fp);
                    send_http_response(client, "200 OK", "text/css; charset=utf-8", css, read_n);
                    free(css);
                    return;
                }
            }
        }
        fclose(fp);
    }

    /* Fallback CSS if launched from outside project root */
    {
        const char *fallback = "body { font-family: sans-serif; margin: 20px; }";
        send_http_response(client, "200 OK", "text/css; charset=utf-8", fallback, strlen(fallback));
    }
}

static int find_header_ci(const char *headers, const char *name, char *out, size_t out_size)
{
    size_t name_len = strlen(name);
    const char *line = headers;

    while (line != NULL && *line != '\0') {
        const char *eol = strstr(line, "\r\n");
        size_t i;
        int match = 1;

        if (eol == NULL || eol == line) {
            break;
        }

        if ((size_t)(eol - line) > name_len) {
            for (i = 0; i < name_len; i++) {
                if (tolower((unsigned char)line[i]) != tolower((unsigned char)name[i])) {
                    match = 0;
                    break;
                }
            }
            if (match && line[name_len] == ':') {
                const char *val = line + name_len + 1;
                while (val < eol && (*val == ' ' || *val == '\t')) {
                    val++;
                }
                {
                    size_t len = (size_t)(eol - val);
                    if (len >= out_size) {
                        len = out_size - 1;
                    }
                    memcpy(out, val, len);
                    out[len] = '\0';
                    return 1;
                }
            }
        }
        line = eol + 2;
    }
    return 0;
}

static int read_http_request(socket_t client, char *buf, size_t buf_size, size_t *out_len)
{
    size_t total = 0;
    char *hdr_end = NULL;
    size_t content_len = 0;

    while (total + 1 < buf_size) {
#ifdef _WIN32
        int n = recv(client, buf + total, (int)(buf_size - 1 - total), 0);
#else
        ssize_t n = recv(client, buf + total, buf_size - 1 - total, 0);
#endif
        if (n <= 0) {
            break;
        }
        total += (size_t)n;
        buf[total] = '\0';

        if (hdr_end == NULL) {
            hdr_end = strstr(buf, "\r\n\r\n");
            if (hdr_end != NULL) {
                char cl_buf[32];
                if (find_header_ci(buf, "Content-Length", cl_buf, sizeof(cl_buf))) {
                    long cl = strtol(cl_buf, NULL, 10);
                    if (cl > 0) {
                        content_len = (size_t)cl;
                    }
                }
            }
        }

        if (hdr_end != NULL) {
            size_t header_bytes = (size_t)(hdr_end - buf) + 4;
            if (total >= header_bytes + content_len) {
                break;
            }
        }
    }

    *out_len = total;
    return hdr_end != NULL;
}

static void handle_client(socket_t client,
                          BookList *books,
                          MemberList *members,
                          LoanList *loans)
{
    char req[REQ_BUF_SIZE];
    size_t req_len = 0;
    char method[16] = {0};
    char raw_target[512] = {0};
    char path[256] = {0};
    char query[256] = {0};
    const char *body = "";
    char *hdr_end;
    char *qmark;
    HtmlBuf html;

    if (!read_http_request(client, req, sizeof(req), &req_len)) {
        return;
    }

    if (sscanf(req, "%15s %511s", method, raw_target) != 2) {
        return;
    }

    hdr_end = strstr(req, "\r\n\r\n");
    if (hdr_end != NULL) {
        body = hdr_end + 4;
    }

    qmark = strchr(raw_target, '?');
    if (qmark != NULL) {
        size_t plen = (size_t)(qmark - raw_target);
        if (plen >= sizeof(path)) {
            plen = sizeof(path) - 1;
        }
        memcpy(path, raw_target, plen);
        path[plen] = '\0';
        str_copy_safe(query, qmark + 1, sizeof(query));
    } else {
        str_copy_safe(path, raw_target, sizeof(path));
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/style.css") == 0) {
        serve_css(client);
        return;
    }

    if (!buf_init(&html, 8192)) {
        const char *oom = "Out of memory";
        send_http_response(client, "500 Internal Server Error", "text/plain", oom, strlen(oom));
        return;
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) {
        render_dashboard(&html, books, members, loans);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/books") == 0) {
        char q[TITLE_LEN];
        char sort_mode[16];
        int32_t edit_id;
        form_get_param(query, "q", q, sizeof(q));
        form_get_param(query, "sort", sort_mode, sizeof(sort_mode));
        edit_id = form_get_int(query, "edit", 0);
        render_books_page(&html, books, loans, q, sort_mode, edit_id, NULL, 0);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/books/add") == 0) {
        char title[TITLE_LEN];
        char author[NAME_LEN];
        char isbn[ISBN_LEN];
        int32_t copies;
        int32_t new_id = 0;
        Status st;
        char msg[160];

        form_get_param(body, "title", title, sizeof(title));
        form_get_param(body, "author", author, sizeof(author));
        form_get_param(body, "isbn", isbn, sizeof(isbn));
        copies = form_get_int(body, "copies", 0);

        st = book_add(books, title, author, isbn, copies, &new_id);
        if (st == LC_OK) {
            storage_save_books(books, BOOKS_FILE);
            snprintf(msg, sizeof(msg), "Book added successfully (Book ID: %" PRId32 ").", new_id);
            render_books_page(&html, books, loans, "", "id", 0, msg, 0);
        } else {
            render_books_page(&html, books, loans, "", "id", 0, status_message(st), 1);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/books/update") == 0) {
        int32_t id = form_get_int(body, "id", 0);
        char title[TITLE_LEN];
        char author[NAME_LEN];
        char isbn[ISBN_LEN];
        int32_t copies = form_get_int(body, "copies", 0);
        Status st;
        char msg[160];

        form_get_param(body, "title", title, sizeof(title));
        form_get_param(body, "author", author, sizeof(author));
        form_get_param(body, "isbn", isbn, sizeof(isbn));

        st = book_update(books, loans, id, title, author, isbn, copies);
        if (st == LC_OK) {
            storage_save_books(books, BOOKS_FILE);
            snprintf(msg, sizeof(msg), "Book #%" PRId32 " updated successfully.", id);
            render_books_page(&html, books, loans, "", "id", 0, msg, 0);
        } else {
            render_books_page(&html, books, loans, "", "id", id, status_message(st), 1);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/books/remove") == 0) {
        int32_t id = form_get_int(body, "id", 0);
        Status st = book_remove(books, loans, id);
        char msg[160];

        if (st == LC_OK) {
            storage_save_books(books, BOOKS_FILE);
            snprintf(msg, sizeof(msg), "Book #%" PRId32 " removed.", id);
            render_books_page(&html, books, loans, "", "id", 0, msg, 0);
        } else {
            render_books_page(&html, books, loans, "", "id", 0, status_message(st), 1);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/members") == 0) {
        char q[NAME_LEN];
        int32_t edit_id;
        form_get_param(query, "q", q, sizeof(q));
        edit_id = form_get_int(query, "edit", 0);
        render_members_page(&html, members, loans, q, edit_id, NULL, 0);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/members/add") == 0) {
        char name[NAME_LEN];
        char phone[PHONE_LEN];
        int32_t new_id = 0;
        Status st;
        char msg[160];

        form_get_param(body, "name", name, sizeof(name));
        form_get_param(body, "phone", phone, sizeof(phone));

        st = member_add(members, name, phone, &new_id);
        if (st == LC_OK) {
            storage_save_members(members, MEMBERS_FILE);
            snprintf(msg, sizeof(msg), "Member registered successfully (Member ID: %" PRId32 ").", new_id);
            render_members_page(&html, members, loans, "", 0, msg, 0);
        } else {
            render_members_page(&html, members, loans, "", 0, status_message(st), 1);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/members/update") == 0) {
        int32_t id = form_get_int(body, "id", 0);
        char name[NAME_LEN];
        char phone[PHONE_LEN];
        Status st;
        char msg[160];

        form_get_param(body, "name", name, sizeof(name));
        form_get_param(body, "phone", phone, sizeof(phone));

        st = member_update(members, id, name, phone);
        if (st == LC_OK) {
            storage_save_members(members, MEMBERS_FILE);
            snprintf(msg, sizeof(msg), "Member #%" PRId32 " updated successfully.", id);
            render_members_page(&html, members, loans, "", 0, msg, 0);
        } else {
            render_members_page(&html, members, loans, "", id, status_message(st), 1);
        }
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/members/remove") == 0) {
        int32_t id = form_get_int(body, "id", 0);
        Status st = member_remove(members, loans, id);
        char msg[160];

        if (st == LC_OK) {
            storage_save_members(members, MEMBERS_FILE);
            snprintf(msg, sizeof(msg), "Member #%" PRId32 " removed.", id);
            render_members_page(&html, members, loans, "", 0, msg, 0);
        } else {
            render_members_page(&html, members, loans, "", 0, status_message(st), 1);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/issue") == 0) {
        render_issue_page(&html, books, members, loans, NULL, 0);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/issue") == 0) {
        int32_t member_id = form_get_int(body, "member_id", 0);
        int32_t book_id = form_get_int(body, "book_id", 0);
        int32_t today = date_today();
        int32_t loan_id = 0;
        Status st = loan_issue(loans, books, members, member_id, book_id, today, &loan_id);

        if (st == LC_OK) {
            char due_buf[20];
            char msg[160];
            storage_save_loans(loans, LOANS_FILE);
            date_format(today + LOAN_DAYS, due_buf, sizeof(due_buf));
            snprintf(msg, sizeof(msg),
                     "Book issued (Loan ID: %" PRId32 "). Due date: %s.",
                     loan_id, due_buf);
            render_issue_page(&html, books, members, loans, msg, 0);
        } else {
            render_issue_page(&html, books, members, loans, status_message(st), 1);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/return") == 0) {
        render_return_page(&html, books, members, loans, NULL, 0);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/return") == 0) {
        int32_t member_id = form_get_int(body, "member_id", 0);
        int32_t book_id = form_get_int(body, "book_id", 0);
        int32_t today = date_today();
        int32_t fine = 0;
        Status st = loan_return(loans, member_id, book_id, today, &fine);

        if (st == LC_OK) {
            char msg[160];
            storage_save_loans(loans, LOANS_FILE);
            snprintf(msg, sizeof(msg),
                     "Book returned successfully. Fine: Rs. %" PRId32 ".",
                     fine);
            render_return_page(&html, books, members, loans, msg, 0);
        } else {
            render_return_page(&html, books, members, loans, status_message(st), 1);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/reports") == 0) {
        char tab[32];
        int32_t mid;
        form_get_param(query, "tab", tab, sizeof(tab));
        mid = form_get_int(query, "member_id", 0);
        render_reports_page(&html, books, members, loans, tab, mid);
    } else {
        render_page_start(&html, "Not Found", "", "Page not found.", 1);
        buf_append(&html, "        <p><a href=\"/\" class=\"btn btn-primary\">Go to Dashboard</a></p>\n");
        render_page_end(&html);
        send_http_response(client, "404 Not Found", "text/html; charset=utf-8", html.data, html.len);
        buf_free(&html);
        return;
    }

    send_http_response(client, "200 OK", "text/html; charset=utf-8", html.data, html.len);
    buf_free(&html);
}

int web_server_run(BookList *books,
                   MemberList *members,
                   LoanList *loans,
                   int port)
{
    socket_t server_sock;
    struct sockaddr_in addr;
    int opt = 1;

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Failed to initialize Winsock.\n");
        return 1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif

    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock == INVALID_SOCK) {
        printf("Failed to create socket.\n");
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(server_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        printf("Failed to bind to port %d. Is another server running?\n", port);
        CLOSE_SOCKET(server_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    if (listen(server_sock, 16) != 0) {
        printf("Failed to listen on port %d.\n", port);
        CLOSE_SOCKET(server_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    printf("LibraCore-C Web Server running at http://localhost:%d\n", port);
    printf("Press Ctrl+C to stop.\n");
    fflush(stdout);

    while (1) {
        socket_t client = accept(server_sock, NULL, NULL);
        if (client == INVALID_SOCK) {
            continue;
        }
        handle_client(client, books, members, loans);
        CLOSE_SOCKET(client);
    }

    CLOSE_SOCKET(server_sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
