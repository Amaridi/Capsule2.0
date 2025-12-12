#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#define MAX_EVENTS 1024  // Maximum events returned by epoll_wait (can handle thousands of connections)

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "../http/request.h"
#include "../http/response.h"
#include "../logger/logger.h"
#include "../utils/buffer/buffer.h"
#include "../utils/date/get_date.h"
#include "../utils/file/file.h"
#include "../utils/mime/mime.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/epoll.h>

enum State { INITIAL_STATE, WRITE_STATE, READ_STATE };

struct connection {
  int fd; // client_fd
  enum State state;
  struct request *req;
  char *output;        // Complete response (headers + body)
  size_t output_len;   // Total length to send
  size_t output_sent;  // Bytes already sent
  int response_status; // HTTP status code for logging
  const char *response_msg; // HTTP status message
  const char *mime_type;   // Content-Type
  char *client_ip;
  struct dynamic_buffer *request_buf;
  const char *root_dir;
  const char *log_file;
  int log;
  const char *server_name;
};

struct connection *init_connection(int client_fd, const char *root_dir,
                                    const char *log_file, int log,
                                    const char *server_name) {
  struct connection *res = calloc(1, sizeof(struct connection));
  if (!res)
    return NULL;
  
  res->fd = client_fd;
  res->output = NULL;
  res->output_len = 0;
  res->output_sent = 0;
  res->response_status = 0;
  res->response_msg = NULL;
  res->mime_type = NULL;
  res->state = READ_STATE;
  res->req = NULL;
  res->client_ip = NULL;
  res->request_buf = NULL;
  res->root_dir = root_dir;
  res->log_file = log_file;
  res->log = log;
  res->server_name = server_name;
  return res;
}

static void free_connection(struct connection *conn) {
  if (!conn)
    return;
  
  if (conn->req)
    free_request(conn->req);
  if (conn->output)
    free(conn->output);
  if (conn->client_ip)
    free(conn->client_ip);
  if (conn->request_buf)
    buffer_destroy(conn->request_buf);
  
  close(conn->fd);
  free(conn);
}

struct server_context {
  volatile int running;
  char *root_dir;
};

static struct server_context *server_ctx = NULL;

void stop_exe(void) {
  if (server_ctx)
    server_ctx->running = 0;
}

// Get the client IP address from socket
static char *get_client_ip(int client_fd) {
  struct sockaddr_in addr;
  socklen_t addr_len = sizeof(addr);
  // Get client IP address from the socket
  if (getpeername(client_fd, (struct sockaddr *)&addr, &addr_len) == -1)
    return NULL;

  // allocate memory for the ip address
  char *ip = malloc(INET_ADDRSTRLEN);
  if (!ip)
    return NULL;

  // convert the ip address from binary to string
  if (inet_ntop(AF_INET, &addr.sin_addr, ip, INET_ADDRSTRLEN) == NULL) {
    free(ip);
    return NULL;
  }

  return ip;
}

int create_and_bind(const char *node, const char *service) {
  struct addrinfo hints = {0};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;

  struct addrinfo *res = NULL;

  if (getaddrinfo(node, service, &hints, &res) == -1) {
    return -1;
  }

  int sockfd = -1;

  for (struct addrinfo *p = res; p != NULL; p = p->ai_next) {
    sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (sockfd == -1)
      continue;

    int yes = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1) {
      close(sockfd);
      continue;
    }

    if (bind(sockfd, p->ai_addr, p->ai_addrlen) != -1)
      break;

    close(sockfd);
    sockfd = -1;
  }

  freeaddrinfo(res);

  return sockfd;
}

static char *build_file_path(const char *root_dir, const char *target) {
  if (!root_dir || !target)
    return NULL;

  // Calculate required size
  size_t root_len = strlen(root_dir);
  size_t target_len = strlen(target);
  size_t total_len = root_len + target_len + 2; // +2 for '/' and '\0'

  char *path = malloc(total_len);
  if (!path)
    return NULL;

  snprintf(path, total_len, "%s/%s", root_dir, target);
  return path;
}

// Check if we should keep connection alive
// HTTP/1.1 defaults to keep-alive unless client explicitly requests close
// HTTP/1.0 defaults to close unless client explicitly requests keep-alive
static int wants_keep_alive(struct connection *conn) {
  if (!conn || !conn->req)
    return 0;  // Default to close if no request info
  
  // Determine HTTP version
  int is_http11 = (strcmp(conn->req->version, "HTTP/1.1") == 0);
  
  // If no Connection header
  if (!conn->req->connection) {
    // HTTP/1.1 defaults to keep-alive, HTTP/1.0 defaults to close
    return is_http11 ? 1 : 0;
  }
  
  // Check Connection header (case insensitive)
  char *conn_header = conn->req->connection;
  char *lower = strdup(conn_header);
  if (!lower)
    return is_http11 ? 1 : 0;  // Default based on version on error
  
  // Convert to lowercase
  for (size_t i = 0; lower[i]; i++) {
    if (lower[i] >= 'A' && lower[i] <= 'Z')
      lower[i] = lower[i] - 'A' + 'a';
  }
  
  // Check for explicit "close" or "keep-alive"
  int has_close = (strstr(lower, "close") != NULL);
  int has_keepalive = (strstr(lower, "keep-alive") != NULL);
  
  free(lower);
  
  // If client explicitly requests "close", always close
  if (has_close)
    return 0;
  
  // If client explicitly requests "keep-alive", always keep alive
  if (has_keepalive)
    return 1;
  
  // No explicit request: HTTP/1.1 defaults to keep-alive, HTTP/1.0 defaults to close
  return is_http11 ? 1 : 0;
}

// Prepare response data in connection using build_response from http/response.c
static int prepare_response_data(struct connection *conn, int status, const char *msg,
                                 const void *body, size_t body_len,
                                 const char *mime_type) {
  if (!conn)
    return -1;

  // Store metadata for logging
  conn->response_status = status;
  conn->response_msg = msg;
  conn->mime_type = mime_type;

  // Determine if we should use keep-alive
  // Default to keep-alive for HTTP/1.1 unless client explicitly requests close
  int keep_alive = wants_keep_alive(conn);

  // Build complete response using build_response from http/response.c
  char *date_str = get_date();
  if (!date_str)
    date_str = "Unknown Date";

  size_t response_len = 0;
  conn->output = build_response(status, msg, body, body_len,
                               conn->req ? conn->req->method : NULL,
                               mime_type, date_str, conn->server_name,
                               &response_len, keep_alive);

  free(date_str);

  if (!conn->output)
    return -1;

  conn->output_len = response_len;
  conn->output_sent = 0;

  return 0;
}

// Try to send data immediately, return 1 if all sent, 0 if need to wait for EPOLLOUT
static int try_send_immediately(struct connection *conn) {
  if (!conn || !conn->output)
    return 0;

  // With EPOLLET (edge-triggered), we must write until EAGAIN to drain the socket
  // Otherwise we won't get another EPOLLOUT event until socket becomes writable again
  while (conn->output_sent < conn->output_len) {
    size_t remaining = conn->output_len - conn->output_sent;
    ssize_t sent = send(conn->fd, conn->output + conn->output_sent, remaining, 0);

    if (sent < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        // Socket not ready, need to wait for EPOLLOUT
        return 0;
      }
      // Error
      return -1;
    }

    conn->output_sent += sent;
  }

  // All data sent
  return 1;
}

// Handle write connection - sends response using non-blocking send with epoll
static void handle_write_connection(struct connection *conn, int epollfd) {
  if (!conn || conn->state != WRITE_STATE || !conn->output)
    return;

  int result = try_send_immediately(conn);
  
  if (result == -1) {
    // Error, close connection
    epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
    free_connection(conn);
    return;
  }
  
  if (result == 0) {
    // Not all data sent, need to wait for EPOLLOUT
    return;
  }

  // All data sent - clean up and handle keep-alive
  // Log the response
  char *date_str = get_date();
  if (date_str && conn->req && conn->client_ip) {
    log_message_response(conn->client_ip, date_str, conn->req,
                        conn->response_status, conn->server_name,
                        conn->log_file, conn->log);
    free(date_str);
  }

  // Check if we should keep the connection alive
  int keep_alive = wants_keep_alive(conn);
  
  // Free response data
  if (conn->output) {
    free(conn->output);
    conn->output = NULL;
  }
  conn->output_len = 0;
  conn->output_sent = 0;

  // Free request (we'll parse a new one on next read)
  if (conn->req) {
    free_request(conn->req);
    conn->req = NULL;
  }

  // Free request buffer (we'll create a new one on next read)
  if (conn->request_buf) {
    buffer_destroy(conn->request_buf);
    conn->request_buf = NULL;
  }

  if (keep_alive) {
    // Keep connection alive - reset state and listen for next request
    conn->state = READ_STATE;
    struct epoll_event event;
    event.events = EPOLLIN | EPOLLET;
    event.data.ptr = conn;
    epoll_ctl(epollfd, EPOLL_CTL_MOD, conn->fd, &event);
  } else {
    // Close connection
    epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
    free_connection(conn);
  }
}

// Switch to write state and try to send immediately
// Only wait for EPOLLOUT if send returns EAGAIN
static void switch_to_write_and_send(struct connection *conn, int epollfd) {
  if (!conn)
    return;
  
  conn->state = WRITE_STATE;
  
  // Try to send immediately
  int result = try_send_immediately(conn);
  
  if (result == -1) {
    // Error, close connection
    epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
    free_connection(conn);
    return;
  }
  
  if (result == 1) {
    // All data sent immediately - clean up
    char *date_str = get_date();
    if (date_str && conn->req && conn->client_ip) {
      log_message_response(conn->client_ip, date_str, conn->req,
                          conn->response_status, conn->server_name,
                          conn->log_file, conn->log);
      free(date_str);
    }
    
    int keep_alive = wants_keep_alive(conn);
    
    if (conn->output) {
      free(conn->output);
      conn->output = NULL;
    }
    conn->output_len = 0;
    conn->output_sent = 0;
    
    if (conn->req) {
      free_request(conn->req);
      conn->req = NULL;
    }
    
    if (conn->request_buf) {
      buffer_destroy(conn->request_buf);
      conn->request_buf = NULL;
    }
    
    if (keep_alive) {
      conn->state = READ_STATE;
      struct epoll_event event;
      event.events = EPOLLIN | EPOLLET;
      event.data.ptr = conn;
      epoll_ctl(epollfd, EPOLL_CTL_MOD, conn->fd, &event);
    } else {
      epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
      free_connection(conn);
    }
    return;
  }
  
  // Need to wait for EPOLLOUT
  struct epoll_event event;
  event.events = EPOLLOUT | EPOLLET;
  event.data.ptr = conn;
  epoll_ctl(epollfd, EPOLL_CTL_MOD, conn->fd, &event);
}

static void handle_read_connection(struct connection *conn, int epollfd) {
  if (!conn || conn->state != READ_STATE)
    return;

  // Get client IP address if not already set
  if (!conn->client_ip) {
    conn->client_ip = get_client_ip(conn->fd);
    if (!conn->client_ip)
      conn->client_ip = strdup("unknown");
  }

  // Create buffer if not exists
  if (!conn->request_buf) {
    conn->request_buf = buffer_create();
    if (!conn->request_buf) {
      if (prepare_response_data(conn, 500, "Internal Server Error", NULL, 0, NULL) == 0) {
        switch_to_write_and_send(conn, epollfd);
      }
      return;
    }
  }

  // With EPOLLET (edge-triggered), we must read until EAGAIN to drain the socket
  // Otherwise we won't get another EPOLLIN event until new data arrives
  ssize_t total_bytes_read = 0;
  while (1) {
    ssize_t bytes_read = buffer_read_from_socket(conn->request_buf, conn->fd);
    
    if (bytes_read < 0) {
      // Error reading, close connection
      epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
      free_connection(conn);
      return;
    }
    
    if (bytes_read == 0) {
      // EAGAIN (no more data available) or connection closed
      // With EPOLLET, if we got EPOLLIN event, there should be data
      // If we read 0 bytes, it means connection was closed
      if (total_bytes_read == 0) {
        // Connection closed before reading anything
        epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
        free_connection(conn);
        return;
      }
      // We've read all available data (EAGAIN), break and process what we have
      break;
    }
    
    total_bytes_read += bytes_read;
  }

  size_t buf_size = buffer_get_size(conn->request_buf);
  
  // Check if we have a complete request (look for \r\n\r\n)
  const char *buf_data = buffer_get_data(conn->request_buf);
  if (strstr(buf_data, "\r\n\r\n") == NULL && buf_size < 8192) {
    // Request not complete yet, wait for more data
    return;
  }

  // Limit request size to prevent DoS
  if (buf_size >= 8192) {
    if (prepare_response_data(conn, 413, "Request Entity Too Large", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Process the HTTP request message
  char *request_str = malloc(buf_size + 1);
  if (!request_str) {
    if (prepare_response_data(conn, 500, "Internal Server Error", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }
  memcpy(request_str, buf_data, buf_size);
  request_str[buf_size] = '\0';

  conn->req = build_request(request_str);
  free(request_str);

  if (conn->req == NULL) {
    if (prepare_response_data(conn, 400, "Bad Request", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Log the incoming request
  char *date_str = get_date();
  if (date_str) {
    log_message_request(conn->client_ip, date_str, conn->req, conn->server_name,
                        conn->log_file, conn->log);
    free(date_str);
  }

  if (strstr(conn->req->version, "HTTP") == NULL) {
    if (prepare_response_data(conn, 400, "Bad Request", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  if ((strcmp(conn->req->method, "GET") != 0) && (strcmp(conn->req->method, "HEAD") != 0)) {
    if (prepare_response_data(conn, 405, "Method Not Allowed", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Accept both HTTP/1.0 and HTTP/1.1
  if (strcmp(conn->req->version, "HTTP/1.1") != 0 && strcmp(conn->req->version, "HTTP/1.0") != 0) {
    if (prepare_response_data(conn, 505, "HTTP Version Not Supported", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Build file path dynamically
  char *file_path = build_file_path(conn->root_dir, conn->req->target);
  if (!file_path) {
    if (prepare_response_data(conn, 500, "Internal Server Error", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Stat the file once (read_file will stat again, but we need to check if it's a directory)
  struct stat st;
  if (stat(file_path, &st) == -1) {
    free(file_path);
    if (errno == EACCES) {
      if (prepare_response_data(conn, 403, "Forbidden", NULL, 0, NULL) == 0) {
        switch_to_write_and_send(conn, epollfd);
      }
    } else {
      if (prepare_response_data(conn, 404, "Not Found", NULL, 0, NULL) == 0) {
        switch_to_write_and_send(conn, epollfd);
      }
    }
    return;
  }

  // Check if it's a directory
  if (S_ISDIR(st.st_mode)) {
    free(file_path);
    // Build path to index.html
    size_t path_len = strlen(conn->root_dir) + strlen(conn->req->target) + 14;
    file_path = malloc(path_len);
    if (!file_path) {
      if (prepare_response_data(conn, 500, "Internal Server Error", NULL, 0, NULL) == 0) {
        switch_to_write_and_send(conn, epollfd);
      }
      return;
    }
    snprintf(file_path, path_len, "%s%s/index.html", conn->root_dir, conn->req->target);
    
    // Re-stat the new path
    if (stat(file_path, &st) == -1) {
      free(file_path);
      if (prepare_response_data(conn, 404, "Not Found", NULL, 0, NULL) == 0) {
        switch_to_write_and_send(conn, epollfd);
      }
      return;
    }
  }

  // Get MIME type for Content-Type header (before reading file)
  const char *mime_type = get_mime_type(file_path);

  // Read file (read_file will do open/read/close internally)
  size_t body_len;
  char *body = read_file(file_path, &body_len);
  free(file_path);

  if (!body) {
    if (prepare_response_data(conn, 500, "Internal Server Error", NULL, 0, NULL) == 0) {
      switch_to_write_and_send(conn, epollfd);
    }
    return;
  }

  // Prepare response with proper Content-Type
  if (prepare_response_data(conn, 200, "OK", body, body_len, mime_type) == 0) {
    switch_to_write_and_send(conn, epollfd);
  }

  free(body);
}

void start_server(int server_socket, char *root_dir, const char *log_file,
                  int log, const char *server_name) {
  // Initialize server context
  server_ctx = malloc(sizeof(struct server_context));
  if (!server_ctx) {
    errx(1, "Failed to allocate server context");
    return;
  }
  server_ctx->running = 1;
  server_ctx->root_dir = root_dir;

  if (listen(server_socket, SOMAXCONN) == -1) {
    free(server_ctx);
    server_ctx = NULL;
    errx(1, "Failed to listen on socket");
    return;
  }

  // Create epoll instance for event-driven I/O
  struct epoll_event event;
  struct epoll_event events[MAX_EVENTS];

  int epollfd = epoll_create1(0);
  if (epollfd == -1) {
    perror("epoll_create1");
    exit(EXIT_FAILURE);
  }

  // Set server socket to non-blocking (required for epoll)
  int flags = fcntl(server_socket, F_GETFL, 0);
  if (flags == -1 || fcntl(server_socket, F_SETFL, flags | O_NONBLOCK) == -1) {
    perror("fcntl: server_socket");
    close(epollfd);
    free(server_ctx);
    server_ctx = NULL;
    return;
  }

  // Add server socket to epoll interest list
  event.events = EPOLLIN | EPOLLET;
  event.data.fd = server_socket;

  if (epoll_ctl(epollfd, EPOLL_CTL_ADD, server_socket, &event) == -1) {
    perror("epoll_ctl: listen_sock");
    close(epollfd);
    free(server_ctx);
    server_ctx = NULL;
    return;
  }

  while (server_ctx->running) {
    int nb_fds_ready = epoll_wait(epollfd, events, MAX_EVENTS, -1);
    
    if (nb_fds_ready == -1) {
      if (errno == EINTR) {
        continue; // Interrupted by signal
      }
      perror("epoll_wait");
      break;
    }
    for (int i = 0; i < nb_fds_ready; i++) {
      struct epoll_event ready_event = events[i];
      int client_socket = -1;

      if (ready_event.data.fd == server_socket) {
        while (1) {
          // Accept new client connections
          client_socket = accept4(server_socket, NULL, NULL, SOCK_NONBLOCK);

          if (client_socket == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
              break; // No more connections available, exit accept loop
            }
            perror("accept4: failed");
            exit(EXIT_FAILURE);
          }

          struct connection *new_c = init_connection(client_socket, root_dir,
                                                     log_file, log, server_name);
          if (new_c == NULL) {
            close(client_socket);
          } else {
            event.events = EPOLLIN | EPOLLET;
            event.data.ptr = new_c;

            // Add client to epoll interest list
            if (epoll_ctl(epollfd, EPOLL_CTL_ADD, client_socket, &event) == -1) {
              perror("epoll_ctl: client_socket");
              free_connection(new_c);
            }
          }
        }
      } else {
        struct connection *conn = (struct connection *)ready_event.data.ptr;
        
        if (ready_event.events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
          // Error or connection closed, clean up
          epoll_ctl(epollfd, EPOLL_CTL_DEL, conn->fd, NULL);
          free_connection(conn);
          continue;
        }
        
        if (ready_event.events & EPOLLIN) {
          handle_read_connection(conn, epollfd);
          // handle_read_connection changes state to WRITE_STATE and modifies epoll events
          // if response is ready, or closes connection on error
        }

        if (ready_event.events & EPOLLOUT) {
          handle_write_connection(conn, epollfd);
        }
      }
    }
  }

  // Cleanup
  close(epollfd);
  free(server_ctx);
  server_ctx = NULL;
}
