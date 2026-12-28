/*
 * Unit tests for object/Sockets.c, with our own connect() and poll()
 */

#include "config.h"
#include "unit.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include "boolean.h"
#include "compatible.h"
#include "Debug.h"
#include "util.h"
#include "Sockets.h"
#include "Malloc.h"

static int Connecterr;		/* errno from connect(), or 0 if it works */
static int Finalerr;		/* SO_ERROR once the connection is decided */
static int Waits;		/* poll() calls that see no result */
static int Pollerr;		/* errno from these, or 0 for a timeout */
static int Interrupt;		/* Hit Control-C in this call of poll() */
static int Connects, Polls;	/* The number of calls */

/*
 * Never waits, but on OpenBSD a blocking connect() might do so forever
 */
static int
fake_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
     (void) addr;
     (void) len;
     Connects++;
     ck_assert_int_ne(fcntl(fd, F_GETFL, 0) & O_NONBLOCK, 0);
     if (Connecterr == 0)
	  return(0);
     errno = Connecterr;
     return(-1);
}

static int
fake_poll(struct pollfd *fds, nfds_t count, int timeout)
{
     ck_assert_int_eq((int) count, 1);
     ck_assert_int_eq(fds->events, POLLOUT);
     /* It has to look again even if nothing wakes it up */
     ck_assert_int_gt(timeout, 0);
     ck_assert_int_le(timeout, 1000);
     if (++Polls == Interrupt)
	  raise(SIGINT);
     if (Polls <= Waits) {
	  errno = Pollerr;
	  return(Pollerr == 0 ? 0 : -1);
     }
     fds->revents = POLLOUT;
     return(1);
}

static int
fake_getsockopt(int fd, int level, int name, void *value, socklen_t *len)
{
     (void) fd;
     ck_assert_int_eq(level, SOL_SOCKET);
     ck_assert_int_eq(name, SO_ERROR);
     ck_assert_int_eq((int) *len, (int) sizeof(int));
     memcpy(value, &Finalerr, sizeof(int));
     return(0);
}

#define connect fake_connect
#define poll fake_poll
#define getsockopt fake_getsockopt
#include "../../object/Sockets.c"
#undef connect
#undef poll
#undef getsockopt

static char Host[] = "127.0.0.1";

static void
setup(void)
{
     Connecterr = Finalerr = Waits = Pollerr = Interrupt = 0;
     Connects = Polls = 0;
     ControlCpressed = 0;
}

/*
 * Connect, and check that we get a socket that blocks
 */
static void
check_connects(void)
{
     int fd = SOCKconnect(Host, 70);

     ck_assert_int_ge(fd, 0);
     ck_assert_int_eq(Connects, 1);
     ck_assert_int_eq(fcntl(fd, F_GETFL, 0) & O_NONBLOCK, 0);
     close(fd);
}

/*
 * Connect, and check that it fails and closes the socket
 */
static void
check_fails(int result, int error)
{
     int fd = dup(0);

     close(fd);
     ck_assert_int_eq(SOCKconnect(Host, 70), result);
     if (error != 0)
	  ck_assert_int_eq(errno, error);
     ck_assert_int_eq(fcntl(fd, F_GETFD, 0), -1);
}

START_TEST(test_at_once)
{
     check_connects();
     ck_assert_int_eq(Polls, 0);
}
END_TEST

START_TEST(test_pending)
{
     static const int waits[] = {0, 1, 5};

     Connecterr = EINPROGRESS;
     Waits = waits[_i];
     check_connects();
     ck_assert_int_eq(Polls, Waits + 1);
}
END_TEST

/* A signal such as SIGWINCH doesn't stop the connection */
START_TEST(test_signal)
{
     Connecterr = (_i == 0) ? EINTR : EINPROGRESS;
     Waits = 2;
     Pollerr = EINTR;
     check_connects();
     ck_assert_int_eq(Polls, 3);
}
END_TEST

START_TEST(test_fails_at_once)
{
     Connecterr = ENETUNREACH;
     check_fails(ErrSocketConnect, ENETUNREACH);
     ck_assert_int_eq(Polls, 0);
}
END_TEST

START_TEST(test_fails_later)
{
     static const int errors[] = {ECONNREFUSED, ETIMEDOUT};

     Connecterr = EINPROGRESS;
     Finalerr = errors[_i];
     Waits = 1;
     check_fails(ErrSocketConnect, errors[_i]);
}
END_TEST

START_TEST(test_poll_fails)
{
     Connecterr = EINPROGRESS;
     Waits = 1;
     Pollerr = ENOMEM;
     check_fails(ErrSocketConnect, ENOMEM);
     ck_assert_int_eq(Polls, 1);
}
END_TEST

START_TEST(test_interrupt)
{
     Connecterr = EINPROGRESS;
     Waits = 10;
     Interrupt = _i;
     check_fails(ErrSocketInterrupted, 0);
     ck_assert_int_eq(Polls, _i);
     ck_assert_int_ne(ControlCpressed, 0);
}
END_TEST

START_TEST(test_already_interrupted)
{
     ControlCpressed = 1;
     check_fails(ErrSocketInterrupted, 0);
     ck_assert_int_eq(Connects, 0);
}
END_TEST

START_TEST(test_bad_arguments)
{
     char empty[] = "";

     ck_assert_int_eq(SOCKconnect(NULL, 70), ErrSocketNullHost);
     ck_assert_int_eq(SOCKconnect(empty, 70), ErrSocketNullHost);
     ck_assert_int_eq(SOCKconnect(Host, -1), ErrSocketConnect);
     ck_assert_int_eq(SOCKconnect(Host, 65536), ErrSocketConnect);
     ck_assert_int_eq(Connects, 0);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("sockets");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_checked_fixture(tc, setup, NULL);
     tcase_add_test(tc, test_at_once);
     tcase_add_loop_test(tc, test_pending, 0, 3);
     tcase_add_loop_test(tc, test_signal, 0, 2);
     tcase_add_test(tc, test_fails_at_once);
     tcase_add_loop_test(tc, test_fails_later, 0, 2);
     tcase_add_test(tc, test_poll_fails);
     tcase_add_loop_test(tc, test_interrupt, 1, 3);
     tcase_add_test(tc, test_already_interrupted);
     tcase_add_test(tc, test_bad_arguments);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
