#include "server_config.h"

#include <stdlib.h>
#include <string.h>

ServerConfig loadServerConfigFromEnv(void) {
    ServerConfig config;

    const char *host = getenv("APP_HOST");
    strncpy(config.host, host ? host : "0.0.0.0", sizeof(config.host) - 1);
    config.host[sizeof(config.host) - 1] = '\0';

    const char *port = getenv("APP_PORT");
    config.port = port ? atoi(port) : 4000;

    return config;
}
