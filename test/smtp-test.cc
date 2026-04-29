#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

#include "test.h"

void test_given(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Specify the sender and the receipient (with one incorrect recipient)

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<nonexistent.mailbox@localhost>\r\n");
  expectToRead(&conn1, "550 *");
  expectNoMoreData(&conn1);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);
  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_quit_after_helo(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_quit_before_helo(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  // Close the connection
  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_helo_first(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "503 Bad sequence of commands");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "503 Bad sequence of commands");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  closeConnection(&conn1);
  freeBuffers(&conn1);
}

void test_domain(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<benjamin.franklin@blahblah>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  closeConnection(&conn1);
  freeBuffers(&conn1);
}

// test that these work: MAIL    Mail    mail    MaIl    mAIl
void test_cmd_case(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "helo tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "heLO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "Helo tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HeLo tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QuIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

// Once started a mail transaction consists of
//             one of the transaction beginning commands, one or more RCPT
//             commands, and a DATA command, in that order.  A mail
//             transaction may be aborted by the RSET command.  There may
//             be zero or more transactions in a session.
void test_transaction_order(char *argv[])
{
  // Initialize the buffers
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // // Specify the sender and the receipient (with one incorrect recipient)

  // writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  // expectToRead(&conn1, "250 OK");
  // expectNoMoreData(&conn1);

  // writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  // expectToRead(&conn1, "250 OK");
  // expectNoMoreData(&conn1);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_rset(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  closeConnection(&conn1);
  freeBuffers(&conn1);
}

// Helper: do greeting + HELO once
static void smtp_greet(struct connection *c, int port)
{
  initializeBuffers(c, 5000);
  connectToPort(c, port);
  expectToRead(c, "220 localhost *");
  expectNoMoreData(c);

  writeString(c, "HELO tester\r\n");
  expectToRead(c, "250 localhost");
  expectNoMoreData(c);
}

static void smtp_quit(struct connection *c)
{
  writeString(c, "QUIT\r\n");
  expectToRead(c, "221 *");
  expectRemoteClose(c);
  closeConnection(c);
  freeBuffers(c);
}

void test_503_rcpt_before_mail(char *argv[])
{
  struct connection c;
  smtp_greet(&c, atoi(argv[1]));

  writeString(&c, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "DATA\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

void test_503_begin_data(char *argv[])
{
  struct connection c;
  smtp_greet(&c, atoi(argv[1]));

  writeString(&c, "MAIL FROM:<linhphan@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

void test_rset_aborts_transaction(char *argv[])
{
  struct connection c;
  smtp_greet(&c, atoi(argv[1]));

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "RSET\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "DATA\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  // New transaction should work again
  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

void test_multiple_recipients(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Specify the sender and the receipient (with one incorrect recipient)

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<bcpierce@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);
  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_multiple_recipients_reset(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<bcpierce@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // RSET
  writeString(&conn1, "RSET\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<zives@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);
  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_interleaved_connections(char *argv[])
{
  struct connection conn1, conn2;
  initializeBuffers(&conn1, 5000);
  initializeBuffers(&conn2, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  connectToPort(&conn2, atoi(argv[1]));
  expectToRead(&conn2, "220 localhost *");
  expectNoMoreData(&conn2);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn2, "HELO tester\r\n");
  expectToRead(&conn2, "250 localhost");
  expectNoMoreData(&conn2);

  // Specify the sender and the receipient (with one incorrect recipient)

  writeString(&conn2, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn2, "250 OK");
  expectNoMoreData(&conn2);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn2, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn2, "250 OK");
  expectNoMoreData(&conn2);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn2, "RCPT TO:<nonexistent.mailbox@localhost>\r\n");
  expectToRead(&conn2, "550 *");
  expectNoMoreData(&conn2);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn2, "DATA\r\n");
  expectToRead(&conn2, "354 *");
  expectNoMoreData(&conn2);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");

  writeString(&conn2, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn2, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn2, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn2, "Subject: Testing my new email account\r\n");
  writeString(&conn2, "\r\n");

  writeString(&conn2, "Linh,\r\n");
  writeString(&conn2, "\r\n");
  writeString(&conn2, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn2, "\r\n");
  writeString(&conn2, "        - Ben\r\n");
  expectNoMoreData(&conn2);

  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);

  writeString(&conn2, ".\r\n");
  expectToRead(&conn2, "250 OK");

  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");

  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  writeString(&conn2, "QUIT\r\n");
  expectToRead(&conn2, "221 *");
  expectRemoteClose(&conn2);
  closeConnection(&conn2);

  freeBuffers(&conn1);
  freeBuffers(&conn2);
}

void test_noops(char *argv[])
{
  struct connection conn1, conn2;
  initializeBuffers(&conn1, 5000);
  initializeBuffers(&conn2, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  connectToPort(&conn2, atoi(argv[1]));
  expectToRead(&conn2, "220 localhost *");
  expectNoMoreData(&conn2);

  // NOOP BEFORE HELLO
  writeString(&conn1, "NOOP\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  // RSET BEFORE HELLO
  writeString(&conn1, "RSET\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn2, "HELO tester\r\n");
  expectToRead(&conn2, "250 localhost");
  expectNoMoreData(&conn2);

  writeString(&conn1, "NOOP\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Specify the sender and the receipient (with one incorrect recipient)

  writeString(&conn2, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn2, "250 OK");
  expectNoMoreData(&conn2);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "NOOP\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn2, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn2, "250 OK");
  expectNoMoreData(&conn2);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "NOOP\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn2, "RCPT TO:<nonexistent.mailbox@localhost>\r\n");
  expectToRead(&conn2, "550 *");
  expectNoMoreData(&conn2);

  // // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn2, "DATA\r\n");
  expectToRead(&conn2, "354 *");
  expectNoMoreData(&conn2);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");

  writeString(&conn2, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn2, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn2, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn2, "Subject: Testing my new email account\r\n");
  writeString(&conn2, "\r\n");

  writeString(&conn2, "Linh,\r\n");
  writeString(&conn2, "\r\n");
  writeString(&conn2, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn2, "\r\n");
  writeString(&conn2, "        - Ben\r\n");
  expectNoMoreData(&conn2);

  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);

  writeString(&conn2, ".\r\n");
  expectToRead(&conn2, "250 OK");

  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");

  writeString(&conn1, "NOOP\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  writeString(&conn2, "NOOP\r\n");
  expectToRead(&conn2, "250 OK");
  expectNoMoreData(&conn2);

  writeString(&conn2, "QUIT\r\n");
  expectToRead(&conn2, "221 *");
  expectRemoteClose(&conn2);
  closeConnection(&conn2);

  freeBuffers(&conn1);
  freeBuffers(&conn2);
}

void test_helo_allowed(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RSET\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  closeConnection(&conn1);
  freeBuffers(&conn1);
}

void test_data(char *argv[])
{
  struct connection conn1;
  smtp_greet(&conn1, atoi(argv[1]));

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "here is the data\r\n.\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "503 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  smtp_quit(&conn1);
}

void test_mail_order(char *argv[])
{
  struct connection c;
  smtp_greet(&c, atoi(argv[1]));

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "DATA\r\n");
  expectToRead(&c, "354 *");
  expectNoMoreData(&c);

  writeString(&c, "hiii\r\n.\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

void test_first_command(char *argv[])
{

  struct connection c;
  initializeBuffers(&c, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&c, atoi(argv[1]));
  expectToRead(&c, "220 localhost *");
  expectNoMoreData(&c);

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "DATA\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "NOOP\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "RSET\r\n");
  expectToRead(&c, "503 *");
  expectNoMoreData(&c);

  writeString(&c, "HELO localhost\r\n");
  expectToRead(&c, "*");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

/**
 * DELETE linh MBOX FILE FIRST
 */
void test_no_mbox(char *argv[])
{
  struct connection c;
  smtp_greet(&c, atoi(argv[1]));

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&c, "250 OK");
  expectNoMoreData(&c);

  writeString(&c, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "550 *");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

void test_arguments(char *argv[])
{
  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO \r\n");
  expectToRead(&conn1, "501 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO localhost\r\n");
  expectToRead(&conn1, "250 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:hihihih\r\n");
  expectToRead(&conn1, "501 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "mail from:<meow@localhost\r\n");
  expectToRead(&conn1, "501 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "MAIL FROM:<meow@localhost>\r\n");
  expectToRead(&conn1, "250 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "rcpt to:hihihih\r\n");
  expectToRead(&conn1, "501 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "rcpt    to:<meow@localhost\r\n");
  expectToRead(&conn1, "501 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "     rcpt      to:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "EHLO \r\n");
  expectToRead(&conn1, "500 *");
  expectNoMoreData(&conn1);

  smtp_quit(&conn1);
}

void test_long(char *argv[])
{
  // Initialize the buffers

  struct connection conn1;
  initializeBuffers(&conn1, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&conn1, atoi(argv[1]));
  expectToRead(&conn1, "220 localhost *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "HELO tester\r\n");
  expectToRead(&conn1, "250 localhost");
  expectNoMoreData(&conn1);

  // Specify the sender and the receipient (with one incorrect recipient)

  writeString(&conn1, "MAIL FROM:<benjamin.franklin@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  writeString(&conn1, "RCPT TO:<nonexistent.mailbox@localhost>\r\n");
  expectToRead(&conn1, "550 *");
  expectNoMoreData(&conn1);

  // Send the actual data

  writeString(&conn1, "DATA\r\n");
  expectToRead(&conn1, "354 *");
  expectNoMoreData(&conn1);

  writeString(&conn1, "From: Benjamin Franklin <benjamin.franklin@localhost>\r\n");
  writeString(&conn1, "To: Linh Thi Xuan Phan <linhphan@localhost>\r\n");
  writeString(&conn1, "Date: Fri, 21 Oct 2016 18:29:11 -0400\r\n");
  writeString(&conn1, "Subject: Testing my new email account\r\n");
  writeString(&conn1, "\r\n");
  writeString(&conn1, "Linh,\r\n");
  writeString(&conn1, "\r\n");
  for (int i = 0; i < 2000; i++)
  {
    writeString(&conn1, "I just wanted to see whether my new email account works.\r\n");
  }
  writeString(&conn1, "\r\n");
  writeString(&conn1, "        - Ben\r\n");
  expectNoMoreData(&conn1);
  writeString(&conn1, ".\r\n");
  expectToRead(&conn1, "250 OK");
  expectNoMoreData(&conn1);

  // Close the connection

  writeString(&conn1, "QUIT\r\n");
  expectToRead(&conn1, "221 *");
  expectRemoteClose(&conn1);
  closeConnection(&conn1);

  freeBuffers(&conn1);
}

void test_multiline(char *argv[])
{

  struct connection c;
  initializeBuffers(&c, 5000);

  // Open a connection and exchange greeting messages

  connectToPort(&c, atoi(argv[1]));
  expectToRead(&c, "220 localhost *");
  expectNoMoreData(&c);

  writeString(&c, "HELO tester\r\n");
  expectToRead(&c, "250 *");
  expectNoMoreData(&c);

  writeString(&c, "MAIL FROM:<benjamin.franklin@localhost>\r\nRCPT TO:<linhphan@localhost>\r\n");
  expectToRead(&c, "250 *");
  expectToRead(&c, "250 *");
  expectNoMoreData(&c);

  smtp_quit(&c);
}

int main(int argc, char *argv[])
{
  if (argc != 2)
    panic("Syntax: %s <port>", argv[0]);
  // test_long(argv);

  test_given(argv);
  // test_multiple_recipients(argv);
  // test_multiple_recipients_reset(argv);
  // test_rset_aborts_transaction(argv);
  // test_503_begin_data(argv);
  // test_503_rcpt_before_mail(argv);
  // test_noops(argv);
  // test_helo_allowed(argv);
  // test_data(argv);
  // test_mail_order(argv);
  // test_no_mbox(argv);
  // test_long(argv);
  // test_interleaved_connections(argv);
  // test_arguments(argv);
  // test_multiline(argv);
  return 0;
}