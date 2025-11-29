#ifndef DAEMON_H
#define DAEMON_H

#include <signal.h>
#include <sys/types.h>

// Logique start (fork + pid file)
int daemon_start(const char *pid_file);

// Logique stop (kill)
int daemon_stop(const char *pid_file);

// Logique restart
int daemon_restart(const char *pid_file);

#endif /* DAEMON_H */
