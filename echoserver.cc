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
  char *portno = "10000";

  if (process_args(argc, argv, &pflag, &aflag, &vflag, &portno))
    exit(0);

  int server_fd = socket(PF_INET, SOCK_STREAM, 0);
  int p = atoi(portno);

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
      thread_ids.push_back(temp_thread);
      char *buf;

      // create worker
      Worker w;
      w.fd = fd;
      w.vflag = vflag;
      w.quit = &quit;

      // spawn worker
      pthread_create(&temp_thread, NULL, worker, &w);
    }
  }

  // clean up threads
  for (const auto &id : thread_ids)
  {
    pthread_join(id, NULL);
  }

  // close server socket
  close(server_fd);
  return 0;
}
