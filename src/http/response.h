#ifndef RESPONSE_H
#define RESPONSE_H

#include <stddef.h>

void send_response(int fd_cli, int status, const char *msg, const void *body,
                  size_t len_body, char *method, const char *content_type,char* date,const char *server_name);
// Uses snprintf to write HTTP headers with msg, status, len_body
// Uses send() to transmit the formatted headers
// Sends body immediately after if it exists
// Uses send() for transmission

// Build response and return it in a buffer (for epoll non-blocking write)
// Returns allocated buffer with complete response (headers + body), or NULL on error
// Caller must free the returned buffer
// keep_alive: 1 for keep-alive, 0 for close
char *build_response(int status, const char *msg, const void *body,
                     size_t len_body, char *method, const char *content_type,
                     const char *date, const char *server_name, size_t *response_len,
                     int keep_alive);

#endif /* RESPONSE_H */

