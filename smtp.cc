#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <strings.h>
#include <pthread.h>
#include <cstdint>
#include <arpa/inet.h>
#include <errno.h>
#include <cstring>
#include <signal.h>
#include <algorithm>
#include <iostream>
#include <list>

#include "utils.h"
#include <fcntl.h>

using namespace std;

volatile int quit = 0;

int main(int argc, char *argv[])
{
  // handle ^C from server
  signal(SIGINT, signal_handler);

  int pflag = 0, aflag = 0, vflag = 0;
  char *maildir;
  char *portno = "2500";
  pthread_mutex_t mutex;

  if (process_args(argc, argv, &pflag, &aflag, &vflag, &portno))
    exit(0);
  maildir = argv[argc - 1];
  if (vflag)
  {
    cerr << "[DEBUG] Mailbox directory " << maildir << endl;
  }

  int server_fd = socket(PF_INET, SOCK_STREAM, 0);
  int opt = 1;
  int ret = setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  int p = atoi(portno);

  pthread_mutex_init(&mutex, NULL);

  // debug message
  if (vflag)
  {
    cout << "[DEBUG] Port number argument = " << p << "\n";
  }
  socket_setup(p, server_fd);

  int flags = fcntl(server_fd, F_GETFL, 0);
  fcntl(server_fd, F_SETFL, flags | O_NONBLOCK);

  // store thread ids
  list<pthread_t> thread_ids;
  list<Worker *> workers;
  while (!quit)
  {
    // setup accept connections
    struct sockaddr_in clientaddr;
    socklen_t clientaddrlen = sizeof(clientaddr);
    int *fd = (int *)malloc(sizeof(int));
    *fd = accept(server_fd, (struct sockaddr *)&clientaddr, &clientaddrlen);

    // if connection accepted
    if (*fd > 0)
    {
      // thread creation
      pthread_t temp_thread;
      char *buf;

      // create worker
      Worker *w = (Worker *)malloc(sizeof(Worker));
      w->fd = fd;
      w->vflag = vflag;
      w->maildir = maildir;
      w->mutex = &mutex;

      // spawn worker
      pthread_create(&temp_thread, NULL, worker_smtp, w);

      workers.push_back(w);
      thread_ids.push_back(temp_thread);
    }
  }

  // clean up threads
  for (const auto &id : thread_ids)
  {
    pthread_join(id, NULL);
  }

  for (const auto w : workers)
  {
    free(w);
  }

  pthread_mutex_destroy(&mutex);

  // close server socket
  close(server_fd);
  return 0;
}
