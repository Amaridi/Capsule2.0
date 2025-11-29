#ifndef RESPONSE_H
#define RESPONSE_H

void send_response(int fd_cli, int status, const char *msg, const void *body,
                  size_t len_body, char *method, const char *content_type,char* date,const char *server_name);
// Uses snprintf to write HTTP headers with msg, status, len_body
// Uses send() to transmit the formatted headers
// Sends body immediately after if it exists
// Uses send() for transmission

#endif /* RESPONSE_H */

