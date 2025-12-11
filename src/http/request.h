#ifndef REQUEST_H
#define REQUEST_H

struct request
{
    // request line
    char *method;
    char *target;
    char *version;
    // headers
    // char *content-length
    char *host;
    char *connection;  // Connection header (keep-alive or close)
    // body
    //  char *body
};

struct request *build_request(char *message);

void free_request(struct request *req);

#endif /* REQUEST_H */
