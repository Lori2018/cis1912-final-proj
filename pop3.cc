#include <stdlib.h>
#include <stdio.h>
#include <openssl/md5.h>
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

#include "utils-pop.h"
#include <fcntl.h>

using namespace std;

volatile int quit = 0;

void computeDigest(char *data, int dataLengthBytes, unsigned char *digestBuffer)
{
  /* The digest will be written to digestBuffer, which must be at least MD5_DIGEST_LENGTH bytes long */

  MD5_CTX c;
  MD5_Init(&c);
  MD5_Update(&c, data, dataLengthBytes);
  MD5_Final(digestBuffer, &c);
}

int main(int argc, char *argv[])
{
  // handle ^C from server
  signal(SIGINT, signal_handler);

  int pflag = 0, aflag = 0, vflag = 0;
  char *portno = "11000";

  if (process_args(argc, argv, &pflag, &aflag, &vflag, &portno))
    exit(0);

  if (optind >= argc)
  {
    cerr << "Missing mailbox directory\n";
    exit(1);
  }
  char *maildir = argv[optind];

  int server_fd = socket(PF_INET, SOCK_STREAM, 0);
  int p = atoi(portno);
  int opt = 1;
  setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  // debug message
  if (vflag)
  {
    cout << "[DEBUG] Port number argument = " << p << "\n";
  }
  socket_setup(p, server_fd);

  pthread_mutex_t mutex;
  pthread_mutex_init(&mutex, NULL);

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
      if (vflag)
        fprintf(stderr, "[%d] New connection\n", *fd);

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
      int rc = pthread_create(&temp_thread, NULL, worker_pop, w);
      if (rc != 0)
      {
        // thread creation failed: close only this connection and keep server running
        if (vflag)
          fprintf(stderr, "[%d] pthread_create failed\n", *fd);
        close(*fd);
        free(fd);
        free(w);
      }
      else
        thread_ids.push_back(temp_thread);
    }
    else
    {
      free(fd);
      if (errno == EINTR)
        continue;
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
