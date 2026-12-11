#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "engine.h"
#include "engine_ops.h"
#include "httpserver.h"
#include "server_config.h"

static void writeJsonResponse(HttpResponse *res, int statusCode, cJSON *json) {
    res->statusCode = statusCode;
    char *rendered = cJSON_PrintUnformatted(json);
    strncpy(res->body, rendered, sizeof(res->body) - 1);
    res->body[sizeof(res->body) - 1] = '\0';
    free(rendered);
    cJSON_Delete(json);
}

static void writeRawJsonResponse(HttpResponse *res, int statusCode, char *rendered) {
    res->statusCode = statusCode;
    strncpy(res->body, rendered, sizeof(res->body) - 1);
    res->body[sizeof(res->body) - 1] = '\0';
    free(rendered);
}

static void handleHealth(const HttpRequest *req, HttpResponse *res) {
    (void)req;
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "status", "ok");
    writeJsonResponse(res, 200, json);
}

static void handleReady(const HttpRequest *req, HttpResponse *res) {
    handleHealth(req, res);
}

static void handleStart(const HttpRequest *req, HttpResponse *res) {
    writeRawJsonResponse(res, 200, engineStart(req->body));
}

static void handleLegalMoves(const HttpRequest *req, HttpResponse *res) {
    writeRawJsonResponse(res, 200, engineLegalMoves(req->body));
}

static void handleAnalyze(const HttpRequest *req, HttpResponse *res) {
    writeRawJsonResponse(res, 200, engineAnalyze(req->body));
}

static void handleStop(const HttpRequest *req, HttpResponse *res) {
    (void)req;
    engineRequestStop();
    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "stopping", true);
    writeJsonResponse(res, 200, json);
}

static void handleApplyMove(const HttpRequest *req, HttpResponse *res) {
    /* Rejections stay HTTP 200; the body's "error" field signals them. */
    writeRawJsonResponse(res, 200, engineApplyMove(req->body));
}

int main(void) {
    engineInit();

    ServerConfig config = loadServerConfigFromEnv();

    static const Route routes[] = {
        {"GET", "/health", handleHealth, false},
        {"GET", "/ready", handleReady, false},
        {"POST", "/start", handleStart, true},
        {"POST", "/legal-moves", handleLegalMoves, true},
        {"POST", "/analyze", handleAnalyze, true},
        {"POST", "/stop", handleStop, false},
        {"POST", "/apply-move", handleApplyMove, true},
    };

    return runHttpServer(config.host, config.port, routes,
                         (int)(sizeof(routes) / sizeof(routes[0])));
}
