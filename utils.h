
#ifndef UTILS_H

#define UTILS_H

#include <pthread.h>

/**
 * Process cmd line arguments
 */
int process_args(int argc, char **argv, int *pflag, int *aflag, int *vflag, char **portno);

/**
 * Setup socket
 */
int socket_setup(int portno, int fd);

/**
 * Handles client connections
 */
void *worker(void *arg);

void *worker_smtp(void *arg);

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

/**
 * Signal handler for server
 */
void signal_handler(int signum);

/**
 * Signal handler for workers
 */
void signal_handler_worker(int signum);

#endif // UTILS_H