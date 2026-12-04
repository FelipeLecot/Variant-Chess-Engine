#ifndef HTTPSERVER_H
#define HTTPSERVER_H

#include <stdbool.h>

#define HTTP_MAX_BODY 262144

typedef struct {
    char method[8];
    char path[256];
    char body[HTTP_MAX_BODY];
} HttpRequest;

typedef struct {
    int statusCode;
    char body[HTTP_MAX_BODY];
} HttpResponse;

typedef void (*RouteHandler)(const HttpRequest *req, HttpResponse *res);

typedef struct {
    const char *method;
    const char *path;
    RouteHandler handler;
    /* true = serialize this route against every other engine-exclusive route. The
     * hex engine keeps a process-global transposition table and mutable attack
     * tables, so search/movegen must not run concurrently with each other.
     * /health and /ready deliberately leave this false so probes stay responsive
     * while a long /analyze is in flight. */
    bool engineExclusive;
} Route;

/* Minimal HTTP/1.1 server: one request per connection, exact method+path match, one
 * response, then close (no keep-alive/chunked/streaming). Thread-per-connection so a
 * multi-second /analyze cannot block /health//ready; engine-exclusive routes are
 * serialized by a mutex. Blocks forever serving connections. */
int runHttpServer(const char *host, int port, const Route *routes, int routeCount);

#endif
