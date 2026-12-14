#ifndef WEB_H
#define WEB_H

#include "common.h"

#define WEB_DEFAULT_PORT 8080

/* Start the built-in C HTTP server that serves the HTML/CSS frontend */
int web_server_run(BookList *books,
                   MemberList *members,
                   LoanList *loans,
                   int port);

#endif
