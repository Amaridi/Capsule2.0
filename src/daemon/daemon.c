
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int exists(const char *fname)
{
    FILE *file;
    if ((file = fopen(fname, "r")))
    {
        fclose(file);
        return 1;
    }
    return 0;
}

static pid_t get_pid(const char *pid_file)
{
    FILE *file;
    if ((file = fopen(pid_file, "r")))
    {
        char pid_char[32];
        fgets(pid_char, 32, file);
        int pid = atoi(pid_char);

        fclose(file);
        return pid;
    }
    return -1;
}

int daemon_start(const char *pid_file_path)
{
    pid_t old = get_pid(pid_file_path);
    if (old != -1)
    {
        if (kill(old, 0) == 0)
        {
            return 1;
        }
    }

    pid_t pid = fork();

    if (pid < 0)
    {
        return 1;
    }

    if (pid > 0)
    {
        exit(0);
    }

    // faudrait rederiger les erreurs pour avoir un truc clean
    int dev_null = open("/dev/null", O_RDWR);
    if (dev_null != -1)
    {
        dup2(dev_null, STDIN_FILENO);
        dup2(dev_null, STDOUT_FILENO);
        dup2(dev_null, STDERR_FILENO);
        close(dev_null);
    }

    FILE *f = fopen(pid_file_path, "w");
    if (!f)
        return 1;
    fprintf(f, "%d", getpid());
    fclose(f);

    return 0;
}
int daemon_stop(const char *pid_file)
{
    pid_t pid = get_pid(pid_file);
    if (pid == -1)
        return 0;

    if (exists(pid_file) == 1 && kill(pid, 0) == 0)
    {
        kill(pid, SIGINT);
    }
    if (exists(pid_file) == 1)
    {
        remove(pid_file);
    }

    return 0;
}

int daemon_restart(const char *pid_file)
{
    daemon_stop(pid_file);
    // ajouter un sleep ou pas
    return daemon_start(pid_file);
}
