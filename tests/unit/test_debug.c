/*
 * Unit tests for Debugf() in object/Debug.c.
 */
#include <stdio.h>
#include <unistd.h>
#include "unit.h"
#include "Debug.h"

/*
 * Call Debugf() with stderr on a pipe, and put what it wrote in buf
 */
static char *
capture(char *buf, size_t size, int number, char *text)
{
     int fds[2], saved;
     ssize_t len;

     ck_assert_int_eq(pipe(fds), 0);
     fflush(stderr);
     saved = dup(2);
     ck_assert_int_ge(saved, 0);
     ck_assert_int_eq(dup2(fds[1], 2), 2);
     Debugf("%d-%s|", number, text);
     Debugf("%%|");
     fflush(stderr);
     ck_assert_int_eq(dup2(saved, 2), 2);
     close(saved);
     close(fds[1]);
     len = read(fds[0], buf, size - 1);
     ck_assert_int_ge((int) len, 0);
     buf[len] = '\0';
     close(fds[0]);
     return buf;
}

/* Debugf() formats its arguments like fprintf() */
START_TEST(test_debugf)
{
     char buf[64];

     ck_assert_str_eq(capture(buf, sizeof(buf), 5, "x"), "5-x|%|");
     ck_assert_str_eq(capture(buf, sizeof(buf), -1, ""), "-1-|%|");
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("Debug");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_debugf);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
