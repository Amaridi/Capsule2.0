#ifndef LOGGER_H
#define LOGGER_H

#include "../http/request.h"

void log_message_response(const char *client_ip, const char *date_str,
                         struct request *req, int status, const char *server_name,
                         const char *log_file, int log);
void log_message_request(const char *client_ip, const char *date_str,
                        struct request *req, const char *server_name,
                        const char *log_file, int log);

#endif /* LOGGER_H */
