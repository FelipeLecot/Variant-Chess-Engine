#include "httpserver.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define RECV_BUF_SIZE 262144
/* A stalled/partial client must not hold a connection thread (and its socket) forever. */
#define CLIENT_IO_TIMEOUT_SECONDS 5
/* Bound concurrent connection threads so a flood can't exhaust the process. */
#define MAX_ACTIVE_CONNECTIONS 64
/* musl's default thread stack is only 128 KB; search copies a Board (~288 bytes) per
 * frame plus a Move[512] (~14 KB) inside legalMoves. 64 MB is virtual reservation,
 * touched pages only. */
#define CONNECTION_THREAD_STACK_BYTES (64 * 1024 * 1024)

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

/* Engine-exclusive routes run one at a time (shared TT/attack tables); health routes
 * skip this lock on purpose so probes stay responsive during a long search. */
static pthread_mutex_t g_engineLock = PTHREAD_MUTEX_INITIALIZER;
static atomic_int g_activeConnections = 0;

static const char *statusText(int statusCode) {
    switch (statusCode) {
        case 200: return "OK";
        case 404: return "Not Found";
        case 503: return "Service Unavailable";
        default: return "Internal Server Error";
    }
}

static void parseRequest(const char *raw, HttpRequest *req) {
    memset(req, 0, sizeof(*req));
    sscanf(raw, "%7s %255s", req->method, req->path);

    const char *headerEnd = strstr(raw, "\r\n\r\n");
    if (headerEnd) {
        const char *body = headerEnd + 4;
        strncpy(req->body, body, sizeof(req->body) - 1);
    }
}

/* Case-insensitive lookup of a "Content-Length: N" header value. Returns -1 when the
 * header is absent. Earlier versions of this server read a request with a single
 * recv(), which silently produced an empty body whenever the client's headers and
 * body arrived in separate TCP segments -- intermittent "illegal move" rejections on
 * localhost. Callers now keep reading until the advertised byte count is in hand. */
static long findContentLength(const char *raw) {
    static const char name[] = "content-length:";
    const size_t nameLen = sizeof(name) - 1;
    for (const char *p = raw; *p; p++) {
        if (p != raw && p[-1] != '\n') continue;
        size_t i = 0;
        while (i < nameLen && p[i] && tolower((unsigned char)p[i]) == name[i]) i++;
        if (i == nameLen) return atol(p + nameLen);
    }
    return -1;
}

/* Sends the whole buffer, retrying short writes. Combined with SIGPIPE being ignored
 * (see runHttpServer), a peer that has gone away makes send() return EPIPE here instead
 * of terminating the entire engine process. */
static bool sendAll(int fd, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, MSG_NOSIGNAL);
        if (n > 0) {
            sent += (size_t)n;
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        return false;
    }
    return true;
}

static void writeResponse(int clientFd, const HttpResponse *res) {
    char header[256];
    int headerLen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        res->statusCode, statusText(res->statusCode), strlen(res->body));
    if (headerLen <= 0) return;
    if (!sendAll(clientFd, header, (size_t)headerLen)) return;
    sendAll(clientFd, res->body, strlen(res->body));
}

static void handleConnection(int clientFd, const Route *routes, int routeCount) {
    char buf[RECV_BUF_SIZE];
    size_t total = 0;
    buf[0] = '\0';
    long contentLength = -1;

    /* Read until the headers are complete AND the full Content-Length body has
     * arrived (or the peer closes / the socket read times out). */
    for (;;) {
        if (total >= sizeof(buf) - 1) break;
        ssize_t n = recv(clientFd, buf + total, sizeof(buf) - 1 - total, 0);
        if (n > 0) {
            total += (size_t)n;
            buf[total] = '\0';
        } else if (n == 0) {
            break;
        } else {
            if (errno == EINTR) continue;
            break;
        }

        const char *headerEnd = strstr(buf, "\r\n\r\n");
        if (headerEnd) {
            if (contentLength < 0) contentLength = findContentLength(buf);
            size_t headerBytes = (size_t)(headerEnd + 4 - buf);
            if (contentLength <= 0) break;
            if (total >= headerBytes + (size_t)contentLength) break;
        }
    }
    if (total == 0) return;

    HttpRequest req;
    parseRequest(buf, &req);

    HttpResponse res;
    res.statusCode = 404;
    snprintf(res.body, sizeof(res.body), "{\"error\":\"not found\"}");

    for (int i = 0; i < routeCount; i++) {
        if (strcmp(req.method, routes[i].method) == 0 && strcmp(req.path, routes[i].path) == 0) {
            bool locked = false;
            if (routes[i].engineExclusive) {
                pthread_mutex_lock(&g_engineLock);
                locked = true;
            }
            routes[i].handler(&req, &res);
            if (locked) pthread_mutex_unlock(&g_engineLock);
            break;
        }
    }

    writeResponse(clientFd, &res);
}

typedef struct {
    int clientFd;
    const Route *routes;
    int routeCount;
} ConnectionJob;

static void *connectionThread(void *arg) {
    ConnectionJob *job = (ConnectionJob *)arg;
    handleConnection(job->clientFd, job->routes, job->routeCount);
    close(job->clientFd);
    free(job);
    atomic_fetch_sub(&g_activeConnections, 1);
    return NULL;
}

static void setClientIoTimeout(int fd) {
    struct timeval tv;
    tv.tv_sec = CLIENT_IO_TIMEOUT_SECONDS;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

int runHttpServer(const char *host, int port, const Route *routes, int routeCount) {
    /* A client that disconnects mid-request/mid-response must never kill the engine
     * (the default SIGPIPE action is process termination on Linux/musl). */
    signal(SIGPIPE, SIG_IGN);

    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        addr.sin_addr.s_addr = INADDR_ANY;
    }

    if (bind(serverFd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 16) < 0) {
        perror("listen");
        close(serverFd);
        return 1;
    }

    printf("variant-chess-engine listening on %s:%d\n", host, port);
    fflush(stdout);

    for (;;) {
        int clientFd = accept(serverFd, NULL, NULL);
        if (clientFd < 0) {
            if (errno == EINTR) continue;
            continue;
        }

        if (atomic_load(&g_activeConnections) >= MAX_ACTIVE_CONNECTIONS) {
            close(clientFd);
            continue;
        }

        setClientIoTimeout(clientFd);

        ConnectionJob *job = malloc(sizeof(*job));
        if (!job) {
            close(clientFd);
            continue;
        }
        job->clientFd = clientFd;
        job->routes = routes;
        job->routeCount = routeCount;

        atomic_fetch_add(&g_activeConnections, 1);
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, CONNECTION_THREAD_STACK_BYTES);
        pthread_t thread;
        int createResult = pthread_create(&thread, &attr, connectionThread, job);
        pthread_attr_destroy(&attr);
        if (createResult != 0) {
            atomic_fetch_sub(&g_activeConnections, 1);
            free(job);
            close(clientFd);
            continue;
        }
        pthread_detach(thread);
    }
}
