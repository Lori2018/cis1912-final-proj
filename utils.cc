#include "utils.h"

#include <ctime>
#include <algorithm>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <strings.h>
#include <regex>
#include <pthread.h>
#include <cstdint>
#include <string>
#include <sys/file.h>
#include <arpa/inet.h>
#include <errno.h>
#include <cstring>
#include <csignal>
#include <pthread.h>
#include <iostream>
#include <vector>
#include <fcntl.h>

using namespace std;
extern volatile int quit;

int process_args(int argc, char **argv, int *pflag, int *aflag, int *vflag, char **portno)
{
    int c;

    while ((c = getopt(argc, argv, "p:av")) != -1)
    {
        switch (c)
        {
        case 'p':
            // specify port number
            *pflag = 1;
            *portno = optarg;
            break;
        case 'a':
            // print name
            cerr << "Lori Brown blor\n";
            return 1;
        case 'v':
            // debug
            *vflag = 1;
            break;
        case '?':
            // handle wrong arguments
            cerr << "Incorrect argument\n";
            return 1;
        default:
            abort();
        }
    }
    return 0;
}

/**
 * sets up socket
 * start listening
 */
int socket_setup(int portno, int fd)
{
    // socket setup
    struct sockaddr_in servaddr;
    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htons(INADDR_ANY); // ipv4 address
    servaddr.sin_port = htons(portno);
    bind(fd, (struct sockaddr *)&servaddr, sizeof(servaddr));
    listen(fd, 100);

    return 0;
}

/**
 * prints a debug message if verbose is enabled
 */
void new_connection_msg(int vflag, int fd)
{
    char reply[128];

    // debug messages
    if (vflag)
    {
        int len = fprintf(stderr,
                          "[%d] New connection\n",
                          fd);
    }

    // connection initalization msg
    int len = snprintf(reply, sizeof(reply),
                       "+OK Server ready (Author: Lori Brown / blor)\r\n");

    write(fd, reply, len);
}

void *worker(void *arg)
{
    // handle ^C from client
    signal(SIGINT, signal_handler);

    // deconstruct worker
    Worker w = *(Worker *)arg;
    int comm_fd = *w.fd;
    int vflag = w.vflag;

    char buf[1024];
    string line, cmd, acc;

    int flags = fcntl(comm_fd, F_GETFL, 0);
    fcntl(comm_fd, F_SETFL, flags | O_NONBLOCK);

    while (!quit)
    {
        int n = read(comm_fd, &buf, 1024);
        if (n < 0)
        {
            // no data right now
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            {
                continue;
            }
        }

        string line(buf, n);

        // handle ^C
        if (line.compare("\377\364\377\375\006") == 0)
        {
            char *reply;
            reply = "+OK Goodbye!\r\n";
            int w = write(comm_fd, reply, strlen(reply));

            if (vflag)
            {
                char sent[n];
                strncpy(sent, buf, n);
                fprintf(stderr, "[%d] C: QUIT\n", comm_fd, n);
                fprintf(stderr, "[%d] S: %.*s", comm_fd, strlen(reply), reply);
            }

            // exit and close socket
            close(comm_fd);
            return NULL;
        }

        // accumulator
        acc.append(buf, (size_t)n);

        // find CRLF
        int CRLF = acc.find("\r\n");
        new_connection_msg(vflag, comm_fd);
        while (CRLF != std::string::npos)
        {
            std::string line = acc.substr(0, CRLF); // excludes CRLF
            acc.erase(0, CRLF + 2);

            size_t space_pos = line.find(' ');
            cmd = (space_pos == std::string::npos) ? line : line.substr(0, space_pos);

            // handle ECHO command
            if (cmd.compare("ECHO") == 0)
            {
                std::string msg = (space_pos == std::string::npos) ? "" : line.substr(space_pos + 1);
                std::string reply = "+OK " + msg + "\r\n";
                write(comm_fd, reply.c_str(), reply.size());

                // print debug msg
                if (vflag)
                {
                    fprintf(stderr, "[%d] C: %.*s\n", comm_fd, CRLF, buf);
                    fprintf(stderr, "[%d] S: %s", comm_fd, reply.c_str());
                }
            }
            // handle QUIT command
            else if (cmd.compare("QUIT") == 0)
            {
                char *reply;
                reply = "+OK Goodbye!\r\n";
                int w = write(comm_fd, reply, strlen(reply));

                // debug message
                if (vflag)
                {
                    char sent[CRLF];
                    strncpy(sent, buf, CRLF);
                    fprintf(stderr, "[%d] C: %.*s\n", comm_fd, CRLF + 1, buf);
                    fprintf(stderr, "[%d] S: %.*s", comm_fd, strlen(reply), reply);
                }

                // exit and close socket
                close(comm_fd);
                return NULL;
            }
            // allow newlines
            else if (cmd.compare("\n") != 0)
            {
                char *reply;
                reply = "-ERR Unknown command\r\n";
                int w = write(comm_fd, reply, strlen(reply));
            }
            // update based on acc
            CRLF = acc.find("\r\n");
        }
    }

    // debug message
    if (vflag)
    {
        fprintf(stderr, "[%d] Connection closed\n", comm_fd);
    }

    // close socket
    char *msg;
    msg = "-ERR Server shutting down\n";
    write(comm_fd, msg, strlen(msg));
    close(comm_fd);
}

void signal_handler_worker(int signum)
{
    quit = 1;
}

void signal_handler(int signum)
{
    if (signum == SIGINT)
    {
        quit = 1;
    }
}

void new_connection_msg_smtp(int vflag, int fd, char *domain)
{
    char reply[128];

    // debug messages
    if (vflag)
    {
        int len = fprintf(stderr,
                          "[%d] New connection\n",
                          fd);
    }

    // connection initalization msg
    int len = snprintf(reply, sizeof(reply),
                       "220 %s HI\r\n", domain);

    write(fd, reply, len);
}

int helo_first(int happened, int comm_fd)
{
    char *reply;
    if (!happened)
    {
        reply = "503 Bad sequence of commands\r\n";
        int w = write(comm_fd, reply, strlen(reply));
        return 1;
    }
    return 0;
}

int ok(int fd, int vflag)
{
    char *reply = "250 OK\r\n";
    write(fd, reply, strlen(reply));
    if (vflag)
    {
        cerr << "[DEBUG] OK" << endl;
    }
}

string remove_whitespace(string s)
{
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch)
                                    { return !std::isspace(ch); }));

    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch)
                         { return !std::isspace(ch); })
                .base(),
            s.end());

    regex pattern("\\s+");
    string line = regex_replace(s, pattern, " ");
    return line;
}

void *worker_smtp(void *arg)
{
    // handle ^C from client
    signal(SIGINT, signal_handler);

    // deconstruct worker
    Worker w = *(Worker *)arg;
    int comm_fd = *w.fd;
    int vflag = w.vflag;
    char *maildir = w.maildir;
    pthread_mutex_t *mutex = w.mutex;

    char buf[1024];
    string line, cmd, cmd_, acc, domain, recipient, sender, mailbox_path;
    int helo_occured = 0;
    int receiving_data = 0;
    FILE *mbox;

    int flags = fcntl(comm_fd, F_GETFL, 0);
    fcntl(comm_fd, F_SETFL, flags & ~O_NONBLOCK);

    //-1 - HELO not received yet
    // 0 - no transaction started or RSET called
    // 1 - received transaction beginning command
    // 2 - received 1+ RCPT commands
    // 3 - received a DATA command
    int transaction_status = -1;
    vector<FILE *> open_mailboxes = {};
    vector<string> mailbox_paths = {};

    new_connection_msg_smtp(vflag, comm_fd, "localhost");
    while (!quit)
    {
        int n = read(comm_fd, &buf, 1024);
        if (n < 0)
        {
            // if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            // {
            //     continue;
            // }
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                n = 0; // <- crucial
            else
            {
                perror("read");
                break;
            }
        }

        string line(buf, n);

        // handle ^C
        if (line.compare("\377\364\377\375\006") == 0)
        {
            char *reply;
            reply = "+OK Goodbye!\r\n";
            int w = write(comm_fd, reply, strlen(reply));

            if (vflag)
            {
                char sent[n];
                strncpy(sent, buf, n);
                fprintf(stderr, "[%d] C: QUIT\n", comm_fd, n);
                fprintf(stderr, "[%d] S: %.*s", comm_fd, strlen(reply), reply);
            }

            // exit and close socket
            close(comm_fd);
            return NULL;
        }

        // accumulator
        acc.append(buf, (size_t)n);

        // keep accumulating until you see "<CR>.<CR>"
        int end_data = acc.find("\r\n.\r\n");
        if ((receiving_data && end_data != string::npos) || acc.size() > 1024)
        {
            if (vflag)
            {
                cerr << "[DEBUG] Accumulator string has " << acc.size() << " bits" << endl;
                cerr << "[DEBUG] Acc: " << acc << endl;
            }

            int x = 0;
            for (auto m : open_mailboxes)
            {
                // file lock across processes
                flock(fileno(m), LOCK_EX);
                // thread lock
                if (pthread_mutex_trylock(mutex) == 0)
                {
                    int end = acc.size();
                    if (end_data != string::npos)
                    {
                        end = end_data + 2;
                    }
                    x = fwrite(acc.c_str(), sizeof(char), end, m);
                    fflush(m);

                    pthread_mutex_unlock(mutex);
                }
                else
                {
                    // could not acquire lock - return error
                    cerr << "[DEBUG] Could not get thread lock" << endl;
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }

                // done writing -- release file lock
                flock(fileno(m), LOCK_UN);
            }

            if (vflag)
            {
                cerr << "[DEBUG] Wrote " << x << " bits" << endl;
            }

            acc.clear();

            if (end_data != string::npos)
            {
                receiving_data = 0;
                ok(comm_fd, vflag);
                // close all open mailboxes
                for (auto m : open_mailboxes)
                {
                    fclose(m);
                }
                open_mailboxes.clear();
                transaction_status = 0;
                mailbox_path.clear();
                sender.clear();
                mailbox_paths.clear();
                recipient.clear();
            }
            continue;
        }

        int CRLF = acc.find("\r\n");

        while (!receiving_data && CRLF != string::npos)
        {
            string raw_line = acc.substr(0, CRLF); // excludes CRLF
            string line = remove_whitespace(raw_line);
            if (vflag)
            {
                cerr << "[DEBUG] Received line " << line << endl;
            }

            // remove excess whitespace from line

            acc.erase(0, CRLF + 2);

            size_t space_pos = line.find(' ');
            size_t colon_pos = line.find(':');
            cmd = (space_pos == string::npos) ? line : line.substr(0, space_pos);
            cmd_ = (colon_pos == string::npos) ? line : line.substr(0, colon_pos);

            std::transform(cmd.begin(), cmd.end(), cmd.begin(),
                           [](unsigned char c)
                           { return std::toupper(c); });
            std::transform(cmd_.begin(), cmd_.end(), cmd_.begin(),
                           [](unsigned char c)
                           { return std::toupper(c); });
            if (cmd.compare("HELO") == 0)
            {
                if (transaction_status >= 1)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }
                domain = line.substr(space_pos + 1);
                if (space_pos == -1 || domain.size() == 0)
                {
                    char *reply;
                    reply = "501 Syntax error in parameters or arguments\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }

                char *reply;
                reply = "250 localhost\r\n";
                int w = write(comm_fd, reply, strlen(reply));
                transaction_status = 0;
            }
            else if (cmd_.compare("MAIL FROM") == 0)
            {
                if (transaction_status != 0)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }

                // check angle brackets
                if (!(line[space_pos + 6] == '<' && line[line.size() - 1] == '>'))
                {
                    char *reply;
                    reply = "501 Syntax error in parameters or arguments\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }

                transaction_status = 1;
                sender = line.substr(space_pos + 7, line.find('@') - (space_pos + 7));
                ok(comm_fd, vflag);

                if (vflag)
                {
                    fprintf(stderr, "[%d] C: Sender %s\n", comm_fd, sender.c_str());
                }
            }
            else if (cmd_.compare("RCPT TO") == 0)
            {
                vector<string> recipients = {"linhphan", "bcpierce", "zives"};

                // check angle brackets
                if (!(line[space_pos + 4] == '<' && line[line.size() - 1] == '>'))
                {
                    char *reply;
                    reply = "501 Syntax error in parameters or arguments\r\n";
                    if (vflag)
                    {
                        cerr << reply;
                    }
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }

                if (transaction_status != 1 && transaction_status != 2)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));

                    if (vflag)
                    {
                        cerr << reply;
                    }
                    continue;
                }

                transaction_status = 2;
                recipient = line.substr(space_pos + 5, line.find('@') - (space_pos + 5));
                domain = line.substr(line.find('@') + 1, strlen("localhost"));

                if (domain.compare("localhost") != 0)
                {
                    char *reply = "551 User not local\r\n";
                    write(comm_fd, reply, strlen(reply));
                    if (vflag)
                    {
                        cerr << reply;
                    }
                    continue;
                }

                // check recipient is valid
                int found_r = 0;
                for (string r : recipients)
                {
                    if (r.compare(recipient) == 0)
                    {
                        found_r = 1;
                    }
                }

                // if recipient is not in the allowed list given
                if (!found_r)
                {
                    char *reply = "550 Requested action not taken: mailbox unavailable\r\n";
                    write(comm_fd, reply, strlen(reply));
                    if (vflag)
                    {
                        cerr << "[DEBUG] A " << reply;
                    }
                    continue;
                }

                mailbox_path = string(maildir) + "/" + recipient + ".mbox";

                int found = 0;
                for (string s : mailbox_paths)
                {
                    if (mailbox_path == s)
                    {
                        found = 1;
                    }
                }

                if (found)
                {
                    ok(comm_fd, vflag);
                    continue;
                }

                int fd = open(mailbox_path.c_str(), O_WRONLY | O_APPEND);
                if (fd == -1)
                {
                    cerr << "[DEBUG] File " << mailbox_path << " not found" << endl;
                    char *reply = "550 Requested action not taken: mailbox unavailable\r\n";
                    write(comm_fd, reply, strlen(reply));
                    if (vflag)
                    {
                        cerr << reply;
                    }
                    continue;
                }
                mbox = fdopen(fd, "a");

                open_mailboxes.push_back(mbox);
                mailbox_paths.push_back(mailbox_path);

                // error handling

                ok(comm_fd, vflag);

                if (vflag)
                {
                    fprintf(stderr, "[%d] C: Recipient %s\n", comm_fd, recipient.c_str());
                }
            }
            else if (cmd.compare("DATA") == 0)
            {
                if (transaction_status != 2)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }
                receiving_data = 1;
                char *reply = "354 Start mail input\r\n";

                write(comm_fd, reply, strlen(reply));
                transaction_status = 0;

                time_t now = time(NULL);
                char *t = ctime(&now);
                string sep = "From <" + sender + "@localhost> " + string(t);

                // write  separator to every recipient mailbox (open_mailboxes)
                for (auto m : open_mailboxes)
                {
                    // cross-process lock
                    flock(fileno(m), LOCK_EX);

                    // thread lock
                    pthread_mutex_lock(mutex);

                    fwrite(sep.c_str(), 1, sep.size(), m);
                    fflush(m);

                    pthread_mutex_unlock(mutex);

                    flock(fileno(m), LOCK_UN);
                }
            }
            else if (cmd.compare("QUIT") == 0)
            {
                if (transaction_status == -1)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }
                if (vflag)
                {
                    cerr << "[DEBUG] QUIT received" << endl;
                }
                char *msg;
                msg = "221 Service closing transmission channel\r\n";
                int w = write(comm_fd, msg, strlen(msg));
                close(comm_fd);
                if (vflag)
                {
                    fprintf(stderr, "[%d] Connection closed\n", comm_fd);
                }

                return NULL;
            }
            else if (cmd.compare("RSET") == 0)
            {
                if (transaction_status == -1)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }
                transaction_status = 0;
                receiving_data = 0;
                mailbox_path.clear();
                sender.clear();
                mailbox_paths.clear();
                recipient.clear();
                for (auto m : open_mailboxes)
                {
                    fclose(m);
                }
                open_mailboxes.clear();
                ok(comm_fd, vflag);
            }
            else if (cmd.compare("NOOP") == 0)
            {
                if (transaction_status == -1)
                {
                    char *reply;
                    reply = "503 Bad sequence of commands\r\n";
                    int w = write(comm_fd, reply, strlen(reply));
                    continue;
                }
                char *reply;
                reply = "250 OK\r\n";
                int w = write(comm_fd, reply, strlen(reply));
                continue;
            }
            else if (cmd.compare("\n") != 0 && cmd.size() > 0)
            {
                char *reply;
                reply = "500 Syntax error, command unrecognized\r\n";
                int w = write(comm_fd, reply, strlen(reply));
            }
            // update based on acc
            CRLF = acc.find("\r\n");
        }
    }

    // debug message
    if (vflag)
    {
        fprintf(stderr, "[%d] Connection closed\n", comm_fd);
    }

    flags = fcntl(comm_fd, F_GETFD);
    if (flags == -1 && errno == EBADF)
        return 0;

    // close socket
    if (quit)
    {
        char *msg;
        msg = "421 Service closing transmission channel\n";
        write(comm_fd, msg, strlen(msg));
        close(comm_fd);
    }
}