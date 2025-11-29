#ifndef CORE_SERVER_H
#define CORE_SERVER_H

void stop_exe(void);
int create_and_bind(const char *node, const char *service);
void start_server(int server_socket, char *root_dir,const char *log_file,int log,const char *server_name);
#endif /* CORE_SERVER_H */

