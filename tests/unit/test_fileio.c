/*
 * Unit tests for object/fileio.c.
 *
 * With HAVE_MMAP, a FileIO from FIOopenUFS() reads from a memory map and one
 * from FIOopenfd() reads through a buffer, so we compare the two.
 */
#include <sys/time.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "unit.h"
#include "boolean.h"
#include "STRstring.h"
#include "Malloc.h"
#include "BUFcopy.h"
#include "fileio.h"
#include "util.h"

#define MAXFILE 10000

static char path[] = "tests/unit/bin/fileio.tmp";
static char data[MAXFILE];

/* Create the test file from the first size bytes of data */
static void
make_file(int size)
{
     int fd = open(path, O_WRONLY|O_CREAT|O_TRUNC, 0600);

     ck_assert_int_ge(fd, 0);
     ck_assert_int_eq(write(fd, data, size), size);
     close(fd);
}

static void
setup(void)
{
     int i;

     for (i = 0; i < MAXFILE; i++)
          data[i] = (i % 61 == 60) ? '\n' : 'a' + i % 26;
}

static void
teardown(void)
{
     unlink(path);
}

/* Read fio to the end, chunk bytes at a time, and compare with data */
static void
check_read(FileIO *fio, int size, int chunk)
{
     static char buf[MAXFILE * 2];
     int total = 0;
     int len;

     ck_assert_ptr_ne(fio, NULL);
     while ((len = FIOreadbuf(fio, buf + total, chunk)) > 0) {
          ck_assert_int_le(len, chunk);
          total += len;
          ck_assert_int_le(total, size);
     }
     ck_assert_int_eq(len, 0);
     ck_assert_int_eq(total, size);
     ck_assert_int_eq(memcmp(buf, data, size), 0);
     /* Reading past the end returns 0 again */
     ck_assert_int_eq(FIOreadbuf(fio, buf, chunk), 0);
     ck_assert_int_eq(FIOclose(fio), 0);
}

START_TEST(test_readbuf)
{
     static int sizes[] = {0, 1, 2, 4095, 4096, 4097, 8192, MAXFILE};
     static int chunks[] = {1, 7, 4096, MAXFILE};
     unsigned int i, j;

     for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
          make_file(sizes[i]);
          for (j = 0; j < sizeof(chunks) / sizeof(chunks[0]); j++) {
               check_read(FIOopenUFS(path, O_RDONLY, 0), sizes[i],
                          chunks[j]);
               check_read(FIOopenfd(open(path, O_RDONLY), FALSE), sizes[i],
                          chunks[j]);
          }
     }
}
END_TEST

/*
 * A length of 0 reads nothing, and a negative one fails with EINVAL.  Neither
 * moves the position in the file.  Loop index 0 uses a memory map, and 1 uses
 * the buffer.
 */
START_TEST(test_read_length)
{
     char buf[16];
     FileIO *fio;

     make_file(100);
     if (_i == 0)
          fio = FIOopenUFS(path, O_RDONLY, 0);
     else
          fio = FIOopenfd(open(path, O_RDONLY), FALSE);
     ck_assert_ptr_ne(fio, NULL);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 0), 0);
     errno = 0;
     ck_assert_int_eq(FIOreadbuf(fio, buf, -1), -1);
     ck_assert_int_eq(errno, EINVAL);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 10), 10);
     ck_assert_int_eq(memcmp(buf, data, 10), 0);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 0), 0);
     ck_assert_int_eq(FIOreadbuf(fio, buf, INT_MIN), -1);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 10), 10);
     ck_assert_int_eq(memcmp(buf, data + 10, 10), 0);
     ck_assert_int_eq(FIOclose(fio), 0);
}
END_TEST

/*
 * Read a sparse file of size bytes from FIOopenUFS(), 1 MiB at a time, and
 * return the number of bytes read.  The last 5 bytes are "tail\n".
 */
static off_t
read_large(off_t size)
{
     static char buf[1024 * 1024];
     int    fd = open(path, O_WRONLY|O_CREAT|O_TRUNC, 0600);
     FileIO *fio;
     off_t  total = 0;
     int    len;

     ck_assert_int_ge(fd, 0);
     ck_assert_int_eq(pwrite(fd, "tail\n", 5, size - 5), 5);
     close(fd);
     fio = FIOopenUFS(path, O_RDONLY, 0);
     ck_assert_ptr_ne(fio, NULL);
     while ((len = FIOreadbuf(fio, buf, sizeof(buf))) > 0) {
          total += len;
          ck_assert(total <= size);
     }
     ck_assert_int_eq(len, 0);
     ck_assert_int_eq(memcmp(buf + (size % sizeof(buf) ? size % sizeof(buf)
				    : sizeof(buf)) - 5, "tail\n", 5), 0);
     ck_assert_int_eq(FIOclose(fio), 0);
     return total;
}

/*
 * Read a file that's larger than INT_MAX.  This needs a 64-bit address space
 * for the memory map.
 */
START_TEST(test_read_large)
{
     off_t sizes[] = { (off_t) 0x7fffffff, (off_t) 0x80000005 };
     int   i;

     if (sizeof(void *) < 8 || sizeof(off_t) < 8)
          return;
     for (i = 0; i < 2; i++)
          ck_assert(read_large(sizes[i]) == sizes[i]);
}
END_TEST

/*
 * Make read() fail with EBADF by opening the descriptor for writing.  Every
 * call returns -1 and stores nothing.
 */
START_TEST(test_read_error)
{
     char buf[16];
     FileIO *fio;
     int chunk, fd;

     for (chunk = 1; chunk <= (int) sizeof(buf); chunk *= 4) {
          fd = open("/dev/null", O_WRONLY);
          ck_assert_int_ge(fd, 0);
          fio = FIOopenfd(fd, FALSE);
          memset(buf, 'x', sizeof(buf));
          ck_assert_int_eq(FIOreadbuf(fio, buf, chunk), -1);
          ck_assert_int_eq(FIOreadbuf(fio, buf, chunk), -1);
          ck_assert_int_eq(buf[0], 'x');
          ck_assert_int_lt(FIOreadline(fio, buf, sizeof(buf)), 0);
          ck_assert_int_eq(buf[0], 'x');
          FIOclose(fio);
     }
}
END_TEST

/*
 * Connect a TCP socket on 127.0.0.1 to a peer, which goes in *peer.  Returns
 * the socket.
 */
static int
tcp_pair(int *peer)
{
     struct sockaddr_in addr;
     socklen_t len = sizeof(addr);
     int lsock, csock;

     memset(&addr, 0, sizeof(addr));
     addr.sin_family = AF_INET;
     addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
     lsock = socket(AF_INET, SOCK_STREAM, 0);
     ck_assert_int_ge(lsock, 0);
     ck_assert_int_eq(bind(lsock, (struct sockaddr *) &addr, sizeof(addr)),
                      0);
     ck_assert_int_eq(listen(lsock, 1), 0);
     ck_assert_int_eq(getsockname(lsock, (struct sockaddr *) &addr, &len),
                      0);
     csock = socket(AF_INET, SOCK_STREAM, 0);
     ck_assert_int_ge(csock, 0);
     ck_assert_int_eq(connect(csock, (struct sockaddr *) &addr,
                              sizeof(addr)), 0);
     *peer = accept(lsock, NULL, NULL);
     ck_assert_int_ge(*peer, 0);
     close(lsock);
     return csock;
}

/*
 * The peer resets the connection after FIOreadbuf() has buffered some data,
 * so refilling the buffer fails.  We should get the bytes that were copied
 * before that, and nothing afterwards.
 */
START_TEST(test_read_reset)
{
     struct linger lg;
     char buf[16];
     FileIO *fio;
     int peer, sock;

     sock = tcp_pair(&peer);
     fio = FIOopenfd(sock, FALSE);
     ck_assert_int_eq((int) write(peer, "abc", 3), 3);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 2), 2);
     ck_assert_int_eq(memcmp(buf, "ab", 2), 0);
     lg.l_onoff = 1;
     lg.l_linger = 0;
     ck_assert_int_eq(setsockopt(peer, SOL_SOCKET, SO_LINGER, &lg,
                                 sizeof(lg)), 0);
     close(peer);
     usleep(200000);
     ck_assert_int_eq(FIOreadbuf(fio, buf, 4), 1);
     ck_assert_int_eq(buf[0], 'c');
     memset(buf, 'x', sizeof(buf));
     ck_assert_int_le(FIOreadbuf(fio, buf, 4), 0);
     ck_assert_int_eq(buf[0], 'x');
     ck_assert_int_le(FIOreadbuf(fio, buf, 4), 0);
     ck_assert_int_eq(buf[0], 'x');
     FIOclose(fio);
}
END_TEST

/*
 * read() fails after part of a line.  We get that part, and then the error.
 * After Control-C we only get the error.
 */
START_TEST(test_readline_partial)
{
     struct timeval tv;
     char   buf[16];
     FileIO *fio;
     int    peer, sock;

     tv.tv_sec = 0;
     tv.tv_usec = 100000;
     sock = tcp_pair(&peer);
     ck_assert_int_eq(setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv,
                                 sizeof(tv)), 0);
     fio = FIOopenfd(sock, FALSE);
     ck_assert_int_eq((int) write(peer, "ab\ncd", 5), 5);
     ck_assert_int_eq(FIOreadline(fio, buf, sizeof(buf)), 3);
     ck_assert_int_eq(FIOreadline(fio, buf, sizeof(buf)), 2);
     ck_assert_str_eq(buf, "cd");
     ck_assert_int_lt(FIOreadline(fio, buf, sizeof(buf)), 0);
     ck_assert_int_eq((int) write(peer, "ef:g", 4), 4);
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 3);
     ck_assert_str_eq(buf, "ef");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 1);
     ck_assert_str_eq(buf, "g");
     ck_assert_int_eq((int) write(peer, "h", 1), 1);
     ControlCpressed = TRUE;
     ck_assert_int_lt(FIOreadline(fio, buf, sizeof(buf)), 0);
     ControlCpressed = FALSE;
     FIOclose(fio);
     close(peer);
}
END_TEST

/* The last line of a file might not have a newline */
START_TEST(test_readlinezap)
{
     static int sizes[] = {0, 1, 61, 62, 4096, MAXFILE};
     char line1[100], line2[100];
     unsigned int i;
     int len1, len2;

     for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
          FileIO *map, *buffered;

          make_file(sizes[i]);
          map = FIOopenUFS(path, O_RDONLY, 0);
          buffered = FIOopenfd(open(path, O_RDONLY), FALSE);
          do {
               line1[0] = line2[0] = '\0';
               len1 = FIOreadlinezap(map, line1, sizeof(line1));
               len2 = FIOreadlinezap(buffered, line2, sizeof(line2));
               ck_assert_int_eq(len1, len2);
               ck_assert_str_eq(line1, line2);
          } while (len1 > 0);
          FIOclose(map);
          FIOclose(buffered);
     }
}
END_TEST

/* Open the test file with text in it */
static FileIO *
open_text(const char *text)
{
     int fd = open(path, O_WRONLY|O_CREAT|O_TRUNC, 0600);

     ck_assert_int_ge(fd, 0);
     ck_assert_int_eq(write(fd, text, strlen(text)), (int) strlen(text));
     close(fd);
     return FIOopenfd(open(path, O_RDONLY), FALSE);
}

/* FIOreadline() returns the length of the string that it stores */
START_TEST(test_readline_length)
{
     static const char *want[] = {"ab\n", "\n", "1234567", "89\n", "xyz"};
     char buf[8];
     unsigned int i;
     FileIO *fio = open_text("ab\n\n123456789\nxyz");

     for (i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
          ck_assert_int_eq(FIOreadline(fio, buf, sizeof(buf)),
                           (int) strlen(want[i]));
          ck_assert_str_eq(buf, want[i]);
     }
     ck_assert_int_eq(FIOreadline(fio, buf, sizeof(buf)), 0);
     FIOclose(fio);

     /* A buffer of one byte only has room for the end of the string */
     fio = open_text("x\n");
     ck_assert_int_eq(FIOreadline(fio, buf, 1), 0);
     ck_assert_str_eq(buf, "");
     ck_assert_int_eq(FIOreadline(fio, buf, 2), 1);
     ck_assert_str_eq(buf, "x");
     FIOclose(fio);
}
END_TEST

/*
 * FIOreadtoken() counts the token in what it returns, so it's only 0 at the
 * end of the file or for a buffer of one byte.
 */
START_TEST(test_readtoken_length)
{
     char buf[8];
     FileIO *fio = open_text("ab::1234567:xyz");

     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 3);
     ck_assert_str_eq(buf, "ab");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 1);
     ck_assert_str_eq(buf, "");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 7);
     ck_assert_str_eq(buf, "1234567");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 1);
     ck_assert_str_eq(buf, "");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 3);
     ck_assert_str_eq(buf, "xyz");
     ck_assert_int_eq(FIOreadtoken(fio, buf, sizeof(buf), ':'), 0);
     FIOclose(fio);
     fio = open_text("x");
     ck_assert_int_eq(FIOreadtoken(fio, buf, 1, ':'), 0);
     ck_assert_str_eq(buf, "");
     FIOclose(fio);
}
END_TEST

/* FIOreadlinezap() removes a line end of LF or CR LF */
START_TEST(test_readlinezap_cr)
{
     static const char *want[] = {"ab", "", "", "c\rd", "1234567", "x"};
     char buf[8];
     unsigned int i;
     FileIO *fio = open_text("ab\r\n\r\n\nc\rd\n1234567x\r");

     for (i = 0; i < sizeof(want) / sizeof(want[0]); i++) {
          ck_assert_int_gt(FIOreadlinezap(fio, buf, sizeof(buf)), 0);
          ck_assert_str_eq(buf, want[i]);
     }
     ck_assert_int_eq(FIOreadlinezap(fio, buf, sizeof(buf)), 0);
     FIOclose(fio);
}
END_TEST

START_TEST(test_open_errors)
{
     ck_assert_ptr_eq(FIOopenUFS(NULL, O_RDONLY, 0), NULL);
     ck_assert_ptr_eq(FIOopenUFS("tests/unit/bin/missing", O_RDONLY, 0),
                      NULL);
     ck_assert_int_eq(FIOclose(NULL), 0);
}
END_TEST

START_TEST(test_write)
{
     FileIO *fio = FIOopenUFS(path, O_WRONLY|O_CREAT|O_TRUNC, 0600);

     ck_assert_ptr_ne(fio, NULL);
     ck_assert_int_eq(FIOwriten(fio, data, 5000), 5000);
     ck_assert_int_eq(FIOclose(fio), 0);
     check_read(FIOopenUFS(path, O_RDONLY, 0), 5000, 4096);
}
END_TEST

START_TEST(test_process_read)
{
     char line[20];
     FileIO *fio = FIOopenCmdline("echo hello", "r");

     ck_assert_ptr_ne(fio, NULL);
     ck_assert_int_gt(FIOreadlinezap(fio, line, sizeof(line)), 0);
     ck_assert_str_eq(line, "hello");
     ck_assert_int_eq(FIOclose(fio), 0);
}
END_TEST

START_TEST(test_process_write)
{
     FileIO *fio = FIOopenCmdline("sh -c 'read x; test \"$x\" = hello'",
                                  "w");

     ck_assert_ptr_ne(fio, NULL);
     ck_assert_int_eq(FIOwriten(fio, "hello\n", 6), 6);
     ck_assert_int_eq(FIOclose(fio), 0);
}
END_TEST

START_TEST(test_system)
{
     ck_assert_int_eq(FIOsystem(NULL), -1);
     ck_assert_int_eq(FIOsystem(""), -1);
     ck_assert_int_eq(FIOsystem("true"), 0);
     ck_assert_int_eq(FIOsystem("sh -c 'exit 3'"), 3);
     ck_assert_int_eq(FIOsystem("/nonexistent/program"), 1);
     ck_assert_int_eq(FIOsystem("gopher-nonexistent-program"), 1);
}
END_TEST

/* FIOsystem() returns the whole exit status, or the signal number */
START_TEST(test_exit_status)
{
     static int statuses[] = {0, 1, 15, 16, 17, 32, 127, 128, 240, 255};
     char cmd[64];
     unsigned int i;

     for (i = 0; i < sizeof(statuses) / sizeof(statuses[0]); i++) {
          snprintf(cmd, sizeof(cmd), "sh -c 'exit %d'", statuses[i]);
          ck_assert_int_eq(FIOsystem(cmd), statuses[i]);
     }
     ck_assert_int_eq(FIOsystem("sh -c 'kill -9 $$'"), 9);
     ck_assert_int_eq(FIOsystem("sh -c 'kill -14 $$'"), 14);
}
END_TEST

/*
 * With SIGCHLD ignored the system throws away the exit status, and
 * FIOsystem() returns -1.  alarm() ends the test if FIOwaitpid() loops.
 */
START_TEST(test_sigchld_ignored)
{
     ck_assert(signal(SIGCHLD, SIG_IGN) != SIG_ERR);
     alarm(10);
     ck_assert_int_eq(FIOsystem("true"), -1);
     ck_assert_int_eq(FIOsystem("false"), -1);
     alarm(0);
}
END_TEST

static void
ignore_alarm(int sig)
{
     (void) sig;
}

/* A signal that interrupts waitpid() doesn't end the wait */
START_TEST(test_wait_interrupted)
{
     struct sigaction action;
     struct itimerval timer;

     memset(&action, 0, sizeof(action));
     action.sa_handler = ignore_alarm;
     ck_assert_int_eq(sigaction(SIGALRM, &action, NULL), 0);
     memset(&timer, 0, sizeof(timer));
     timer.it_value.tv_usec = timer.it_interval.tv_usec = 50000;
     ck_assert_int_eq(setitimer(ITIMER_REAL, &timer, NULL), 0);
     ck_assert_int_eq(FIOsystem("sh -c 'sleep 1; exit 3'"), 3);
     memset(&timer, 0, sizeof(timer));
     ck_assert_int_eq(setitimer(ITIMER_REAL, &timer, NULL), 0);
}
END_TEST

#define MAXCMD 5000

/* Return the output of the command in a static buffer */
static char *
command_output(char *cmd)
{
     static char out[MAXCMD];
     FileIO *fio = FIOopenCmdline(cmd, "r");
     int total = 0;
     int len;

     ck_assert_ptr_ne(fio, NULL);
     while ((len = FIOreadbuf(fio, out + total, sizeof(out) - 1 - total)) > 0)
          total += len;
     ck_assert_int_eq(len, 0);
     out[total] = '\0';
     FIOclose(fio);
     return out;
}

/* Return a copy of s that ends right where its allocation does */
static char *
exact_copy(char *s)
{
     char *copy = malloc(strlen(s) + 1);

     ck_assert_ptr_ne(copy, NULL);
     memcpy(copy, s, strlen(s) + 1);
     return copy;
}

START_TEST(test_arguments)
{
     static struct {
          char *args;
          char *expected;
     } cases[] = {
          {"a b", "[a][b]"},
          {"a \t  b", "[a][b]"},
          {"a b ", "[a][b]"},
          {"'' a \"\"", "[][a][]"},
          {"'a b' \"c d\"", "[a b][c d]"},
          {"a'b c'd", "[ab cd]"},
          {"\"it's\"", "[it's]"},
          {"'say \"x\"'", "[say \"x\"]"},
          {"a\\ b", "[a b]"},
          {"\\'a", "['a]"},
          {"a\\\\b", "[a\\b]"},
          {"'a\\b'", "[a\\b]"},
          /* A backslash at the end is an ordinary character */
          {"a\\", "[a\\]"},
          {"a \\", "[a][\\]"},
          {"a\\\\", "[a\\]"},
          /* A quote that isn't closed goes on to the end of the command */
          {"'a b", "[a b]"}
     };
     unsigned int i;
     char cmd[100];

     for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
          char *copy;

          snprintf(cmd, sizeof(cmd), "printf '[%%s]' %s", cases[i].args);
          copy = exact_copy(cmd);
          ck_assert_str_eq(command_output(copy), cases[i].expected);
          free(copy);
     }
}
END_TEST

/*
 * The value and the added arguments stay whole, whatever is in them.  The
 * program test compares the two.
 */
START_TEST(test_systemargs)
{
     static char *values[] = {"", "a", "a b", " a ", "a\tb", "-n /tmp/x h",
                              "\"", "a\" \"b", "'", "\\", "a\\", "\\ b",
                              "a\nb",
                              ";exit 3", "$HOME", "`id`", "$(id)", "|cat",
                              "a>b", "*", "%s", "%", "%%s", "\351"};
     char *more[3], *copy, long_value[MAXCMD];
     unsigned int i;

     more[1] = NULL;
     for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
          more[0] = copy = exact_copy(values[i]);
          ck_assert_int_eq(FIOsystemargs("test %s =", copy, more), 0);
          ck_assert_int_eq(FIOsystemargs("test '%s' =", copy, more), 0);
          free(copy);
     }

     memset(long_value, 'x', sizeof(long_value) - 1);
     long_value[sizeof(long_value) - 1] = '\0';
     more[0] = long_value;
     ck_assert_int_eq(FIOsystemargs("test %s =", long_value, more), 0);

     /* More than one %s, and one that is only part of an argument */
     more[0] = "a b-a b";
     ck_assert_int_eq(FIOsystemargs("test %s-%s =", "a b", more), 0);
     more[0] = "%a b%";
     ck_assert_int_eq(FIOsystemargs("test %%s% =", "a b", more), 0);

     /* Without a value, a %s stays as it is */
     more[0] = "%s";
     ck_assert_int_eq(FIOsystemargs("test %s =", NULL, more), 0);
     more[0] = "=";
     more[1] = "b c";
     more[2] = NULL;
     ck_assert_int_eq(FIOsystemargs("test 'b c'", NULL, more), 0);
     ck_assert_int_eq(FIOsystemargs("test x", NULL, NULL), 0);

     /* No program.  The value never becomes the name of one. */
     more[0] = "true";
     more[1] = NULL;
     ck_assert_int_eq(FIOsystemargs(NULL, "true", more), -1);
     ck_assert_int_eq(FIOsystemargs("", "true", more), -1);
     ck_assert_int_eq(FIOsystemargs(" ", "true", more), -1);
     ck_assert_int_ne(FIOsystemargs("%s", "true", NULL), 0);
     ck_assert_int_eq(FIOsystemargs("sh -c 'exit 3'", "x", NULL), 3);
}
END_TEST

/* Compare with sh for commands that mean the same to both */
START_TEST(test_arguments_sh)
{
     static char *parts[] = {"a", "bc", " ", "  ", "\\ ", "\\\\", "\\'",
                             "\\\"", "'d e'", "\"f  g\"", "'\\'",
                             "'\"'", "\"'\"", "''"};
     unsigned long seed = 12345;
     int i, j;

     for (i = 0; i < 200; i++) {
          char cmd[400] = "printf '[%s]' x";
          char expected[400];
          char *copy;
          FILE *f;
          size_t len;

          for (j = 0; j < 20; j++) {
               seed = (seed * 1103515245UL + 12345UL) & 0x7fffffffUL;
               ck_assert(BUFcat(cmd, sizeof(cmd),
                                parts[(seed >> 16) %
                                      (sizeof(parts) / sizeof(parts[0]))]));
          }
          f = popen(cmd, "r");
          ck_assert_ptr_ne(f, NULL);
          len = fread(expected, 1, sizeof(expected) - 1, f);
          expected[len] = '\0';
          pclose(f);

          copy = exact_copy(cmd);
          ck_assert_str_eq(command_output(copy), expected);
          free(copy);
     }
}
END_TEST

/* Commands and arguments can be any length */
START_TEST(test_long_command)
{
     static int lengths[] = {243, 244, 245, 246, 255, 256, 257, 4000};
     char cmd[MAXCMD];
     unsigned int i;

     for (i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
          char *copy;
          int start;

          start = snprintf(cmd, sizeof(cmd), "printf %%s ");
          memset(cmd + start, 'x', lengths[i] - start);
          cmd[lengths[i]] = '\0';
          copy = exact_copy(cmd);
          ck_assert_str_eq(command_output(copy), cmd + start);
          free(copy);

          start = snprintf(cmd, sizeof(cmd), "true ");
          memset(cmd + start, 'x', lengths[i] - start);
          cmd[lengths[i]] = '\0';
          ck_assert_int_eq(FIOsystem(cmd), 0);
     }
}
END_TEST

/* There's no limit on the number of arguments */
START_TEST(test_many_arguments)
{
     static int counts[] = {1, 125, 254, 255, 256, 257, 1000};
     char cmd[MAXCMD], expected[MAXCMD];
     unsigned int i;
     int j;

     for (i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
          int len = snprintf(cmd, sizeof(cmd), "printf %%s");

          for (j = 0; j < counts[i]; j++) {
               cmd[len++] = ' ';
               cmd[len++] = 'x';
               expected[j] = 'x';
          }
          cmd[len] = expected[j] = '\0';
          ck_assert_str_eq(command_output(cmd), expected);
     }
}
END_TEST

/* Closing the FileIO of a command closes all of its descriptors */
START_TEST(test_descriptors)
{
     int before, after, i;

     before = dup(0);
     ck_assert_int_ge(before, 0);
     close(before);
     for (i = 0; i < 10; i++) {
          ck_assert_int_eq(FIOclose(FIOopenCmdline("true", "r")), 0);
          ck_assert_int_eq(FIOclose(FIOopenCmdline("true", "w")), 0);
          ck_assert_int_eq(FIOsystem("true"), 0);
     }
     after = dup(0);
     ck_assert_int_eq(after, before);
     close(after);
}
END_TEST

/* A command with no program in it doesn't run */
START_TEST(test_no_program)
{
     ck_assert_ptr_eq(FIOopenCmdline(NULL, "r"), NULL);
     ck_assert_ptr_eq(FIOopenCmdline("", "r"), NULL);
     ck_assert_ptr_eq(FIOopenCmdline("|", "r"), NULL);
     ck_assert_ptr_eq(FIOopenCmdline(" \t", "r"), NULL);
     ck_assert_int_eq(FIOsystem(" "), -1);
     ck_assert_int_ne(FIOsystem("''"), 0);
     ck_assert_int_ne(FIOsystem("\\"), 0);
}
END_TEST

/*
 * Set the soft limit of resource to value, and save the old one in old.
 * Returns 0 if that worked.
 */
static int
lower_limit(int resource, rlim_t value, struct rlimit *old)
{
     struct rlimit rl;

     if (getrlimit(resource, old) != 0)
          return -1;
     rl = *old;
     rl.rlim_cur = value;
     return setrlimit(resource, &rl);
}

/*
 * Check that FIOopenCmdline() and FIOsystem() both fail when we can't get a
 * new process or descriptor, and that they don't leak descriptors or close
 * one that isn't theirs.
 */
static void
check_start_failure(void)
{
     int marker, probe;
     FileIO *fio;

     /* marker stands for a file that the client has open */
     marker = open("/dev/null", O_RDONLY);
     ck_assert_int_ge(marker, 0);

     fio = FIOopenCmdline("true", "r");
     ck_assert_ptr_eq(fio, NULL);
     fio = FIOopenCmdline("true", "w");
     ck_assert_ptr_eq(fio, NULL);
     ck_assert_int_eq(FIOsystem("true"), -1);

     /* marker is still open */
     ck_assert_int_ne(fcntl(marker, F_GETFD), -1);
     close(marker);

     /* We get the same descriptor again, so nothing leaked */
     probe = open("/dev/null", O_RDONLY);
     ck_assert_int_eq(probe, marker);
     close(probe);
}

/*
 * When vfork() fails, FIOopenProcess() returns NULL and closes the pipe once.
 * RLIMIT_NPROC doesn't apply to root, so skip this for root.
 */
START_TEST(test_fork_failure)
{
     struct rlimit old;

     if (geteuid() == 0)
          return;
     ck_assert_int_eq(lower_limit(RLIMIT_NPROC, 0, &old), 0);
     check_start_failure();
     ck_assert_int_eq(setrlimit(RLIMIT_NPROC, &old), 0);
}
END_TEST

/*
 * When pipe() fails, FIOsystem() returns -1 and not success.  We allow one
 * more descriptor than there are now, which the marker in
 * check_start_failure() uses up.
 */
START_TEST(test_pipe_failure)
{
     struct rlimit old;
     int next;

     next = dup(0);
     ck_assert_int_ge(next, 0);
     close(next);
     ck_assert_int_eq(lower_limit(RLIMIT_NOFILE, (rlim_t) next + 1, &old),
                      0);
     check_start_failure();
     ck_assert_int_eq(setrlimit(RLIMIT_NOFILE, &old), 0);
}
END_TEST

#ifdef HAVE_MKSTEMP
/* Return the lowest free descriptor */
static int
free_fd(void)
{
     int fd = dup(0);

     ck_assert_int_ge(fd, 0);
     close(fd);
     return fd;
}
#endif

/* FIOmktemp() creates a new file that only the owner can read */
START_TEST(test_mktemp)
{
     char        dir[] = "tests/unit/bin/mktemp.XXXXXX";
     char        *name1, *name2;
     FILE        *f1, *f2;
     struct stat st;
     char        buf[8];
     int         fd;

     ck_assert_ptr_ne(mkdtemp(dir), NULL);
     f1 = FIOmktemp(dir, &name1);
     ck_assert_ptr_ne(f1, NULL);
     f2 = FIOmktemp(dir, &name2);
     ck_assert_ptr_ne(f2, NULL);
     ck_assert_str_ne(name1, name2);
     ck_assert_int_eq(strncmp(strrchr(name1, '/'), "/gophe", 6), 0);
#ifdef HAVE_MKSTEMP
     /* tempnam() uses TMPDIR instead of dir if it's set */
     ck_assert_int_eq(strncmp(name1, dir, strlen(dir)), 0);
     ck_assert_int_eq(strncmp(name1 + strlen(dir), "/gopher-", 8), 0);
#endif
     ck_assert_int_eq(stat(name1, &st), 0);
     ck_assert_int_eq(st.st_mode & 0777, 0600);
     ck_assert_int_ge(fputs("text", f1), 0);
     ck_assert_int_eq(fclose(f1), 0);
     fd = open(name1, O_RDONLY);
     ck_assert_int_ge(fd, 0);
     ck_assert_int_eq(read(fd, buf, sizeof(buf)), 4);
     ck_assert_int_eq(memcmp(buf, "text", 4), 0);
     close(fd);
     ck_assert_int_eq(fclose(f2), 0);
     ck_assert_int_eq(unlink(name1), 0);
     ck_assert_int_eq(unlink(name2), 0);
     free(name1);
     free(name2);
     ck_assert_int_eq(rmdir(dir), 0);
}
END_TEST

/*
 * FIOmktemp() returns NULL, without leaking a descriptor, when the directory
 * doesn't exist or the name is too long.  tempnam() would just pick another
 * directory, so this needs mkstemp().
 */
START_TEST(test_mktemp_errors)
{
#ifdef HAVE_MKSTEMP
     static char long_dir[PATH_MAX + 2];
     char        *name = "unchanged";
     int         before = free_fd();

     ck_assert_ptr_eq(FIOmktemp("tests/unit/bin/no-such-dir", &name),
		      NULL);
     ck_assert_ptr_eq(name, NULL);
     memset(long_dir, 'd', sizeof(long_dir) - 1);
     name = "unchanged";
     ck_assert_ptr_eq(FIOmktemp(long_dir, &name), NULL);
     ck_assert_ptr_eq(name, NULL);
     ck_assert_int_eq(free_fd(), before);
#endif
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("fileio");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_checked_fixture(tc, setup, teardown);
     tcase_add_test(tc, test_readbuf);
     tcase_add_loop_test(tc, test_read_length, 0, 2);
     tcase_add_test(tc, test_mktemp);
     tcase_add_test(tc, test_mktemp_errors);
     tcase_add_test(tc, test_read_large);
     tcase_add_test(tc, test_read_error);
     tcase_add_test(tc, test_read_reset);
     tcase_add_test(tc, test_readline_partial);
     tcase_add_test(tc, test_readlinezap);
     tcase_add_test(tc, test_readline_length);
     tcase_add_test(tc, test_readtoken_length);
     tcase_add_test(tc, test_readlinezap_cr);
     tcase_add_test(tc, test_open_errors);
     tcase_add_test(tc, test_write);
     tcase_add_test(tc, test_process_read);
     tcase_add_test(tc, test_process_write);
     tcase_add_test(tc, test_system);
     tcase_add_test(tc, test_exit_status);
     tcase_add_test(tc, test_sigchld_ignored);
     tcase_add_test(tc, test_wait_interrupted);
     tcase_add_test(tc, test_arguments);
     tcase_add_test(tc, test_systemargs);
     tcase_add_test(tc, test_arguments_sh);
     tcase_add_test(tc, test_long_command);
     tcase_add_test(tc, test_many_arguments);
     tcase_add_test(tc, test_no_program);
     tcase_add_test(tc, test_descriptors);
     tcase_add_test(tc, test_fork_failure);
     tcase_add_test(tc, test_pipe_failure);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
