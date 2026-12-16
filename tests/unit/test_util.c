/*
 * Unit tests for object/util.c.
 */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "unit.h"
#include "util.h"

START_TEST(test_controlc)
{
     reprimeControlc();
     ck_assert(!ControlCpressed);
     raise(SIGINT);
     ck_assert(ControlCpressed);
     ControlCpressed = FALSE;
     /* The handler stays installed */
     raise(SIGINT);
     ck_assert(ControlCpressed);
}
END_TEST

/* A length of 0 reads nothing, and a negative one fails with EINVAL */
START_TEST(test_read_length)
{
     char buf[8];
     int fds[2];

     ck_assert_int_eq(pipe(fds), 0);
     ck_assert_int_eq((int) write(fds[1], "abc", 3), 3);
     ck_assert_int_eq(interruptable_read(fds[0], buf, 0), 0);
     errno = 0;
     ck_assert_int_eq(interruptable_read(fds[0], buf, -1), -1);
     ck_assert_int_eq(errno, EINVAL);
     ck_assert_int_eq(interruptable_read(fds[0], buf, INT_MIN), -1);
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), 3);
     ck_assert_int_eq(memcmp(buf, "abc", 3), 0);
     close(fds[0]);
     close(fds[1]);
     ck_assert(!ControlCpressed);
}
END_TEST

START_TEST(test_read)
{
     char buf[8];
     int fds[2];

     ck_assert_int_eq(pipe(fds), 0);
     ck_assert_int_eq((int) write(fds[1], "abc", 3), 3);
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), 3);
     ck_assert_int_eq(memcmp(buf, "abc", 3), 0);
     close(fds[1]);
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), 0);
     close(fds[0]);
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), -1);
     ck_assert(!ControlCpressed);
}
END_TEST

/* If the flag is set, interruptable_read() returns 1 and reads nothing */
START_TEST(test_read_already)
{
     char buf[8] = "x";

     ControlCpressed = TRUE;
     ck_assert_int_eq(interruptable_read(-1, buf, sizeof(buf)), 1);
     ck_assert_int_eq(buf[0], 'x');
}
END_TEST

/* SIGINT isn't left blocked after an interrupted read */
static void
check_unblocked(void)
{
     sigset_t set;

     ck_assert_int_eq(sigprocmask(SIG_BLOCK, NULL, &set), 0);
     ck_assert_msg(!sigismember(&set, SIGINT), "SIGINT is blocked");
}

/*
 * Interrupt a blocked read twice.  If the second SIGINT does nothing, a child
 * writes "x" after 4 seconds, and the read returns 1 instead of -1.
 */
START_TEST(test_read_interrupted_twice)
{
     char buf[8];
     int fds[2];
     pid_t pid;

     ck_assert_int_eq(pipe(fds), 0);
     reprimeControlc();
     pid = fork();
     ck_assert_int_ge((int) pid, 0);
     if (pid == 0) {
          sleep(1);
          kill(getppid(), SIGINT);
          sleep(1);
          kill(getppid(), SIGINT);
          sleep(2);
          (void) write(fds[1], "x", 1);
          _exit(0);
     }
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), -1);
     ck_assert(ControlCpressed);
     check_unblocked();
     ControlCpressed = FALSE;
     ck_assert_int_eq(interruptable_read(fds[0], buf, sizeof(buf)), -1);
     ck_assert(ControlCpressed);
     check_unblocked();
     waitpid(pid, NULL, 0);
}
END_TEST

static void
alarm_handler(int sig)
{
     (void) sig;
}

/*
 * When a signal interrupts readn() partway, it returns what it has so far,
 * and the next call returns -1.
 */
START_TEST(test_readn_interrupted)
{
     struct sigaction sa;
     char buf[16];
     int fds[2];

     memset(&sa, 0, sizeof(sa));
     sa.sa_handler = alarm_handler;
     sigemptyset(&sa.sa_mask);
     ck_assert_int_eq(sigaction(SIGALRM, &sa, NULL), 0);
     ck_assert_int_eq(pipe(fds), 0);
     ck_assert_int_eq((int) write(fds[1], "abc", 3), 3);
     alarm(1);
     ck_assert_int_eq(readn(fds[0], buf, sizeof(buf)), 3);
     ck_assert_int_eq(memcmp(buf, "abc", 3), 0);
     alarm(1);
     ck_assert_int_eq(readn(fds[0], buf, sizeof(buf)), -1);
     close(fds[1]);
     ck_assert_int_eq(readn(fds[0], buf, sizeof(buf)), 0);
     close(fds[0]);
}
END_TEST

/*
 * skip_whitespace() has to pass an unsigned char to isspace(), since a byte
 * of 0x80 or more is a negative char on most systems.
 */
START_TEST(test_skip_whitespace)
{
     char buf[3];
     int c;

     for (c = 1; c < 256; c++) {
	  buf[0] = (char) c;
	  buf[1] = 'x';
	  buf[2] = '\0';
	  ck_assert_ptr_eq(skip_whitespace(buf),
			   isspace(c) ? buf + 1 : buf);
     }
     buf[0] = '\0';
     ck_assert_ptr_eq(skip_whitespace(buf), buf);
     ck_assert_str_eq(skip_whitespace(" \t\n\r\f\vx"), "x");
}
END_TEST

/* Decode text into a buffer the size of the input, and in place */
static void
check_decoded(char *text, char *expected)
{
     char *input = strdup(text);
     char *output = (char *) malloc(strlen(text) + 1);

     Fromhexstr(input, output);
     ck_assert_str_eq(output, expected);
     Fromhexstr(input, input);
     ck_assert_str_eq(input, expected);
     free(input);
     free(output);
}

START_TEST(test_fromhex)
{
     check_decoded("", "");
     check_decoded("abc", "abc");
     check_decoded("%41%6a%6A", "Ajj");
     check_decoded("a%20b", "a b");
     check_decoded("%25", "%");
     check_decoded("%2541", "%41");
     check_decoded("%c3%A9", "\xc3\xa9");
     check_decoded("a%00b", "a");
}
END_TEST

/* An escape sequence that's cut off ends the text */
START_TEST(test_fromhex_incomplete)
{
     check_decoded("%", "");
     check_decoded("%4", "");
     check_decoded("a%", "a");
     check_decoded("a%4", "a");
     check_decoded("a%41%", "aA");
     check_decoded("%%", "");
}
END_TEST

/* Fromhexstr() gets back every byte that Tohexstr() encodes */
START_TEST(test_hex_bytes)
{
     char input[2], encoded[4], decoded[4];
     int i;

     for (i = 1; i < 256; i++) {
	  input[0] = (char) i;
	  input[1] = '\0';
	  Tohexstr(input, encoded);
	  Fromhexstr(encoded, decoded);
	  ck_assert_str_eq(decoded, input);
     }
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("util");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_controlc);
     tcase_add_test(tc, test_read);
     tcase_add_test(tc, test_read_length);
     tcase_add_test(tc, test_read_already);
     tcase_add_test(tc, test_read_interrupted_twice);
     tcase_add_test(tc, test_readn_interrupted);
     tcase_add_test(tc, test_skip_whitespace);
     tcase_add_test(tc, test_fromhex);
     tcase_add_test(tc, test_fromhex_incomplete);
     tcase_add_test(tc, test_hex_bytes);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
