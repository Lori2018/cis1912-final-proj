#include "utils-pop.h"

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
#include <iostream>
#include <vector>
#include <fcntl.h>
#include <sys/stat.h>
#include <openssl/md5.h>

using namespace std;
extern volatile int quit;
extern void computeDigest(char *data, int dataLengthBytes, unsigned char *digestBuffer);

static void send_line(int fd, int vflag, int comm_fd, const string &s)
{
    const char *p = s.c_str();
    size_t left = s.size();
    while (left > 0)
    {
        ssize_t n = write(fd, p, left);
        if (n < 0)
        {
            if (errno == EINTR)
                continue; // retry
            if (errno == EAGAIN || errno == EWOULDBLOCK)
            {
                // shouldn't happen for blocking sockets, but be safe
                continue;
            }
            // hard failure: give up
            break;
        }
        if (n == 0)
            break;
        p += n;
        left -= (size_t)n;
    }
    // strict: always send exactly what we mean
    if (vflag)
    {
        fprintf(stderr, "[%d] S: %.*s", comm_fd, (int)s.size(), s.c_str());
    }
}

struct MsgMeta
{
    off_t msg_start;     // includes "From " line
    off_t content_start; // excludes "From " line
    off_t msg_end;       // end offset (start of next "From " or EOF)
    size_t content_size; // msg_end - content_start
    string uidl;         // MD5 hex over [msg_start, msg_end)
};

static string md5_hex_of_range(int fd, off_t start, off_t end)
{
    if (end < start)
        return "";
    size_t len = (size_t)(end - start);
    vector<unsigned char> data;
    data.resize(len);
    size_t off = 0;
    while (off < len)
    {
        ssize_t n = pread(fd, data.data() + off, len - off, start + (off_t)off);
        if (n <= 0)
            break;
        off += (size_t)n;
    }
    data.resize(off);
    unsigned char digest[MD5_DIGEST_LENGTH];
    computeDigest((char *)data.data(), (int)data.size(), digest);
    static const char *hex = "0123456789abcdef";
    string out;
    out.reserve(MD5_DIGEST_LENGTH * 2);
    for (int i = 0; i < MD5_DIGEST_LENGTH; i++)
    {
        out.push_back(hex[(digest[i] >> 4) & 0xF]);
        out.push_back(hex[digest[i] & 0xF]);
    }
    return out;
}

static int load_mailbox_messages(int mbox_fd, vector<MsgMeta> &msgs)
{
    // scan mailbox for "From " separators
    // mailbox format guaranteed by assignment: each message begins with "From <...> <date>\n"
    msgs.clear();

    FILE *fp = fdopen(dup(mbox_fd), "rb");
    if (!fp)
        return -1;

    char *line = NULL;
    size_t cap = 0;

    off_t cur_msg_start = -1;
    off_t cur_content_start = -1;

    while (1)
    {
        off_t line_off = ftello(fp);
        ssize_t got = getline(&line, &cap, fp);
        if (got < 0)
            break;

        // "From " line indicates new message boundary
        // (safe in this assignment: "You do not need to worry about emails that contain lines that start with “From ”.")
        if (got >= 5 && strncmp(line, "From ", 5) == 0)
        {
            if (cur_msg_start != -1)
            {
                // close previous message at start of this From line
                MsgMeta m;
                m.msg_start = cur_msg_start;
                m.content_start = cur_content_start;
                m.msg_end = line_off;
                m.content_size = (size_t)(m.msg_end - m.content_start);
                msgs.push_back(m);
            }

            cur_msg_start = line_off;
            cur_content_start = line_off + (off_t)got; // after From-line
        }
    }

    // finish last message
    off_t end_off = ftello(fp);
    if (cur_msg_start != -1)
    {
        MsgMeta m;
        m.msg_start = cur_msg_start;
        m.content_start = cur_content_start;
        m.msg_end = end_off;
        m.content_size = (size_t)(m.msg_end - m.content_start);
        msgs.push_back(m);
    }

    if (line)
        free(line);
    fclose(fp);

    // compute uidls
    for (size_t i = 0; i < msgs.size(); i++)
    {
        msgs[i].uidl = md5_hex_of_range(mbox_fd, msgs[i].msg_start, msgs[i].msg_end);
    }

    return 0;
}

static bool mailbox_exists(const string &maildir, const string &user)
{
    string path = maildir;
    if (!path.empty() && path.back() != '/')
        path += "/";
    path += user + ".mbox";

    struct stat st;
    return (stat(path.c_str(), &st) == 0);
}

static string mailbox_path_of(const string &maildir, const string &user)
{
    string path = maildir;
    if (!path.empty() && path.back() != '/')
        path += "/";
    path += user + ".mbox";
    return path;
}

static int rewrite_mailbox_without_deleted(
    int mbox_fd,
    const string &mbox_path,
    const vector<MsgMeta> &msgs,
    const vector<int> &deleted)
{
    // write undeleted msgs into temp file then rename
    // keep lock held while doing this
    string tmp = mbox_path + ".tmp." + to_string(getpid()) + "." + to_string((long long)pthread_self());

    int out_fd = open(tmp.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (out_fd < 0)
        return -1;

    const size_t BUFSZ = 4096;
    unsigned char buf[BUFSZ];

    for (size_t i = 0; i < msgs.size(); i++)
    {
        if (deleted[i])
            continue;

        off_t cur = msgs[i].msg_start;
        off_t end = msgs[i].msg_end;
        while (cur < end)
        {
            size_t want = (size_t)min<off_t>((off_t)BUFSZ, end - cur);
            ssize_t n = pread(mbox_fd, buf, want, cur);
            if (n <= 0)
                break;
            ssize_t w = write(out_fd, buf, (size_t)n);
            if (w != n)
            {
                close(out_fd);
                unlink(tmp.c_str());
                return -1;
            }
            cur += n;
        }
    }

    fsync(out_fd);
    close(out_fd);

    // atomic replace
    if (rename(tmp.c_str(), mbox_path.c_str()) != 0)
    {
        unlink(tmp.c_str());
        return -1;
    }

    return 0;
}

static int is_deleted_index(int index, const vector<int> &deleted)
{
    // index is 1-based
    if (index <= 0 || (size_t)index > deleted.size())
        return 1;
    return deleted[(size_t)index - 1] != 0;
}

// if a line begins with '.', send an extra '.'
static int send_retr_content(int comm_fd, int vflag, int mbox_fd, const MsgMeta &m)
{
    const size_t BUFSZ = 4096;
    vector<unsigned char> buf(BUFSZ);

    off_t cur = m.content_start;
    off_t end = m.msg_end;

    bool at_line_start = true;

    while (cur < end)
    {
        size_t want = (size_t)min<off_t>((off_t)BUFSZ, end - cur);
        ssize_t n = pread(mbox_fd, buf.data(), want, cur);
        if (n <= 0)
            break;

        // stream + dot-stuff
        for (ssize_t i = 0; i < n; i++)
        {
            unsigned char ch = buf[(size_t)i];

            if (at_line_start && ch == '.')
            {
                unsigned char dot = '.';
                write(comm_fd, &dot, 1);
            }

            write(comm_fd, &ch, 1);

            if (ch == '\n')
                at_line_start = true;
            else
                at_line_start = false;
        }

        cur += n;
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

void signal_handler(int signum)
{
    if (signum == SIGINT)
    {
        quit = 1;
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

void *worker_pop(void *arg)
{
    // handle ^C from client
    signal(SIGINT, signal_handler);

    // deconstruct worker
    Worker *wp = (Worker *)arg;
    Worker w = *wp;
    free(wp);

    int comm_fd = *w.fd;
    int vflag = w.vflag;
    char *maildir_c = w.maildir;
    pthread_mutex_t *mutex = w.mutex;

    string maildir = (maildir_c ? string(maildir_c) : string(""));

    // 0 - AUTHORIZATION state before USER
    // 1 - AUTHORIZATION state after USER
    // 2 - TRANSACTION state
    // 3 - UPDATE state
    int status = 0;

    char buf[1024];
    string cmd, acc, user, pass;

    // mailbox state
    int mbox_fd = -1;
    string mbox_path;
    vector<MsgMeta> msgs;
    vector<int> deleted; // 0 or 1 per msg

    int flags = fcntl(comm_fd, F_GETFL, 0);
    fcntl(comm_fd, F_SETFL, flags & ~O_NONBLOCK);

    send_line(comm_fd, vflag, comm_fd, "+OK POP3 ready [localhost]\r\n");

    while (!quit)
    {
        int n = read(comm_fd, &buf, 1024);
        if (n <= 0)
        {
            break;
        }

        // handle ^C
        string chunk(buf, n);
        if (chunk.compare("\377\364\377\375\006") == 0)
        {
            send_line(comm_fd, vflag, comm_fd, "+OK Goodbye!\r\n");
            close(comm_fd);
            return NULL;
        }
        // accumulator
        acc.append(buf, (size_t)n);

        int CRLF = acc.find("\r\n");
        while (CRLF != (int)string::npos)
        {
            string raw_line = acc.substr(0, CRLF); // excludes CRLF
            string line = remove_whitespace(raw_line);

            acc.erase(0, CRLF + 2);

            if (vflag)
            {
                fprintf(stderr, "[%d] C: %s\n", comm_fd, line.c_str());
            }

            // parse command + arg
            size_t space_pos = line.find(' ');
            string cmd = (space_pos == string::npos) ? line : line.substr(0, space_pos);
            string arg = (space_pos == string::npos) ? "" : line.substr(space_pos + 1);

            transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c)
                      { return toupper(c); });

            // shutdown behavior
            if (quit)
            {
                send_line(comm_fd, vflag, comm_fd, "-ERR Server shutting down\r\n");
                close(comm_fd);
                return NULL;
            }

            // AUTHORIZATION
            if (status == 0 || status == 1)
            {
                if (cmd == "USER")
                {
                    // may only be sent in AUTHORIZATION
                    if (arg.size() == 0)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Missing username\r\n");
                        status = 0;
                    }
                    else if (!mailbox_exists(maildir, arg))
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR No such mailbox\r\n");
                        status = 0;
                    }
                    else
                    {
                        user = arg;
                        status = 1;
                        send_line(comm_fd, vflag, comm_fd, "+OK USER good\r\n");
                    }
                }
                else if (cmd == "PASS")
                {
                    if (status != 1)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Send USER first\r\n");
                        status = 0;
                    }
                    else
                    {
                        pass = arg;

                        // password fixed by assignment
                        if (pass != "cis505")
                        {
                            send_line(comm_fd, vflag, comm_fd, "-ERR Invalid password\r\n");
                            // after invalid PASS, must USER again
                            status = 0;
                            user.clear();
                        }
                        else
                        {
                            // open mailbox + lock
                            mbox_path = mailbox_path_of(maildir, user);
                            mbox_fd = open(mbox_path.c_str(), O_RDWR);
                            if (mbox_fd < 0)
                            {
                                send_line(comm_fd, vflag, comm_fd, "-ERR Cannot open mailbox\r\n");
                                status = 0;
                                user.clear();
                            }
                            else
                            {
                                // both mutex (threads) + flock (processes)
                                if (mutex)
                                    pthread_mutex_lock(mutex);

                                int lockret = flock(mbox_fd, LOCK_EX | LOCK_NB);
                                if (lockret != 0)
                                {
                                    if (mutex)
                                        pthread_mutex_unlock(mutex);

                                    close(mbox_fd);
                                    mbox_fd = -1;

                                    // -ERR and allow client to restart AUTH
                                    send_line(comm_fd, vflag, comm_fd, "-ERR Mailbox locked\r\n");
                                    status = 0;
                                    user.clear();
                                }
                                else
                                {
                                    // load message metadata
                                    if (load_mailbox_messages(mbox_fd, msgs) != 0)
                                    {
                                        flock(mbox_fd, LOCK_UN);
                                        if (mutex)
                                            pthread_mutex_unlock(mutex);
                                        close(mbox_fd);
                                        mbox_fd = -1;

                                        send_line(comm_fd, vflag, comm_fd, "-ERR Mailbox parse error\r\n");
                                        status = 0;
                                        user.clear();
                                    }
                                    else
                                    {
                                        deleted.assign(msgs.size(), 0);
                                        status = 2;
                                        send_line(comm_fd, vflag, comm_fd, "+OK Mailbox locked and ready\r\n");
                                    }
                                }
                            }
                        }
                    }
                }
                else if (cmd == "QUIT")
                {
                    send_line(comm_fd, vflag, comm_fd, "+OK Goodbye!\r\n");
                    close(comm_fd);
                    return NULL;
                }
                else if (cmd == "NOOP")
                {
                    if (status != 2)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Wrong state\r\n");
                    }
                    send_line(comm_fd, vflag, comm_fd, "+OK\r\n");
                }
                else
                {
                    send_line(comm_fd, vflag, comm_fd, "-ERR Not supported\r\n");
                }

                CRLF = acc.find("\r\n");
                continue;
            }

            // TRANSACTION
            if (status == 2)
            {
                if (cmd == "STAT")
                {
                    if (status != 2)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Wrong state\r\n");
                    }
                    int count = 0;
                    size_t total = 0;
                    for (size_t i = 0; i < msgs.size(); i++)
                    {
                        if (!deleted[i])
                        {
                            count++;
                            total += msgs[i].content_size;
                        }
                    }
                    send_line(comm_fd, vflag, comm_fd,
                              "+OK " + to_string(count) + " " + to_string(total) + "\r\n");
                }
                else if (cmd == "LIST")
                {
                    if (status != 2)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Wrong state\r\n");
                    }
                    if (arg.size() == 0)
                    {
                        int count = 0;
                        size_t total = 0;
                        for (size_t i = 0; i < msgs.size(); i++)
                        {
                            if (!deleted[i])
                            {
                                count++;
                                total += msgs[i].content_size;
                            }
                        }

                        send_line(comm_fd, vflag, comm_fd,
                                  "+OK " + to_string(count) + " messages (" + to_string(total) + " octets)\r\n");

                        for (size_t i = 0; i < msgs.size(); i++)
                        {
                            if (deleted[i])
                                continue;
                            // indexes are 1-based
                            string line2 = to_string(i + 1) + " " + to_string(msgs[i].content_size) + "\r\n";
                            send_line(comm_fd, 0, comm_fd, line2);
                        }
                        send_line(comm_fd, vflag, comm_fd, ".\r\n");
                    }
                    else
                    {
                        int index = atoi(arg.c_str());
                        if (index <= 0 || (size_t)index > msgs.size())
                        {
                            send_line(comm_fd, vflag, comm_fd, "-ERR No such message\r\n");
                        }
                        else if (deleted[(size_t)index - 1])
                        {
                            send_line(comm_fd, vflag, comm_fd, "-ERR Message deleted\r\n");
                        }
                        else
                        {
                            size_t size = msgs[(size_t)index - 1].content_size;
                            send_line(comm_fd, vflag, comm_fd,
                                      "+OK " + to_string(index) + " " + to_string(size) + "\r\n");
                        }
                    }
                }
                else if (cmd == "UIDL")
                {
                    if (arg.size() == 0)
                    {
                        send_line(comm_fd, vflag, comm_fd, "+OK\r\n");
                        for (size_t i = 0; i < msgs.size(); i++)
                        {
                            if (deleted[i])
                                continue;
                            string line2 = to_string(i + 1) + " " + msgs[i].uidl + "\r\n";
                            send_line(comm_fd, 0, comm_fd, line2);
                        }
                        send_line(comm_fd, vflag, comm_fd, ".\r\n");
                    }
                    else
                    {
                        int index = atoi(arg.c_str());
                        if (index <= 0 || (size_t)index > msgs.size())
                        {
                            send_line(comm_fd, vflag, comm_fd, "-ERR No such message\r\n");
                        }
                        else if (deleted[(size_t)index - 1])
                        {
                            send_line(comm_fd, vflag, comm_fd, "-ERR Message deleted\r\n");
                        }
                        else
                        {
                            send_line(comm_fd, vflag, comm_fd,
                                      "+OK " + to_string(index) + " " + msgs[(size_t)index - 1].uidl + "\r\n");
                        }
                    }
                }
                else if (cmd == "RETR")
                {
                    if (status != 2)
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Wrong state\r\n");
                    }
                    int index = atoi(arg.c_str());
                    if (index <= 0 || (size_t)index > msgs.size())
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR No such message\r\n");
                    }
                    else if (deleted[(size_t)index - 1])
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Message deleted\r\n");
                    }
                    else
                    {
                        MsgMeta &m = msgs[(size_t)index - 1];

                        // +OK first
                        send_line(comm_fd, vflag, comm_fd,
                                  "+OK " + to_string(m.content_size) + " octets\r\n");

                        // send content
                        send_retr_content(comm_fd, vflag, mbox_fd, m);

                        // termination
                        send_line(comm_fd, 0, comm_fd, ".\r\n");
                    }
                }
                else if (cmd == "DELE")
                {
                    int index = atoi(arg.c_str());
                    if (index <= 0 || (size_t)index > msgs.size())
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR No such message\r\n");
                    }
                    else if (deleted[(size_t)index - 1])
                    {
                        send_line(comm_fd, vflag, comm_fd, "-ERR Message already deleted\r\n");
                    }
                    else
                    {
                        deleted[(size_t)index - 1] = 1;
                        send_line(comm_fd, vflag, comm_fd, "+OK Message deleted\r\n");
                    }
                }
                else if (cmd == "RSET")
                {
                    for (size_t i = 0; i < deleted.size(); i++)
                        deleted[i] = 0;
                    send_line(comm_fd, vflag, comm_fd, "+OK\r\n");
                }
                else if (cmd == "NOOP")
                {
                    send_line(comm_fd, vflag, comm_fd, "+OK\r\n");
                }
                else if (cmd == "QUIT")
                {
                    // UPDATE
                    status = 3;

                    // rewrite mailbox excluding deleted
                    int ret = rewrite_mailbox_without_deleted(mbox_fd, mbox_path, msgs, deleted);
                    if (ret != 0)
                    {
                        // even if update fails, need to unlock/close
                        send_line(comm_fd, vflag, comm_fd, "-ERR Update failed\r\n");
                    }
                    else
                    {
                        send_line(comm_fd, vflag, comm_fd, "+OK Goodbye!\r\n");
                    }

                    flock(mbox_fd, LOCK_UN);
                    if (mutex)
                        pthread_mutex_unlock(mutex);
                    close(mbox_fd);
                    mbox_fd = -1;

                    close(comm_fd);
                    if (vflag)
                        fprintf(stderr, "[%d] Connection closed\n", comm_fd);
                    return NULL;
                }
                else
                {
                    send_line(comm_fd, vflag, comm_fd, "-ERR Not supported\r\n");
                }

                CRLF = acc.find("\r\n");
                continue;
            }

            CRLF = acc.find("\r\n");
        }
    }

    // cleanup on disconnect
    if (mbox_fd != -1)
    {
        flock(mbox_fd, LOCK_UN);
        if (mutex)
            pthread_mutex_unlock(mutex);
        close(mbox_fd);
    }

    close(comm_fd);
    if (vflag)
        fprintf(stderr, "[%d] Connection closed\n", comm_fd);

    return NULL;
}