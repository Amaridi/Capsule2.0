#ifndef CORE_SERVER_H
#define CORE_SERVER_H
#include <sys/epoll.h>

/*typedef union epoll_data
{
    void *ptr;
    int fd;
    uint32_t u32;
    uint64_t u64;
} epoll_data_t;

struct epoll_event
{
    uint32_t events;  Epoll events (EPOLLIN / EPOLLOUT / EPOLLET / ...)
    epoll_data_t data;  User data variable
};

*/

void stop_exe(void);
int create_and_bind(const char *node, const char *service);
void start_server(int server_socket, char *root_dir, const char *log_file,
                  int log, const char *server_name);
#endif /* CORE_SERVER_H */
