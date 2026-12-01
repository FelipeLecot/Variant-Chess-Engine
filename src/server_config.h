#ifndef SERVER_CONFIG_H
#define SERVER_CONFIG_H

typedef struct {
    char host[64];
    int port;
} ServerConfig;

ServerConfig loadServerConfigFromEnv(void);

#endif
