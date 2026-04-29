
#ifndef UTILS_POP_H

#define UTILS_POP_H

#include <pthread.h>

int process_args(int argc, char **argv, int *pflag, int *aflag, int *vflag, char **portno);

void *worker_pop(void *arg);

/**
 * Struct for workers
 */
typedef struct
{
    int *fd;
    int vflag;
    volatile int *quit;
    char *maildir;
    pthread_mutex_t *mutex;
} Worker;

void signal_handler(int signum);

int socket_setup(int portno, int fd);

#endif // UTILS_POP_H