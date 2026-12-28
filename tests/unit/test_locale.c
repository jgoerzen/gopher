/*
 * Unit tests for object/Locale.c.
 *
 * Without --enable-locale, Gtxt() is a macro that returns the default string,
 * so only test_default runs.
 */
/* Include Locale.h first like Locale.c does, since system headers can change
   which kind of message catalog it selects */
#include "Locale.h"
#include <unistd.h>
#include "unit.h"

START_TEST(test_default)
{
     char *empty = "";

     ck_assert_str_eq(Gtxt("default", 1), "default");
     ck_assert(Gtxt(empty, 1000) == empty);
}
END_TEST

#ifdef GINTERNATIONAL

START_TEST(test_open_missing)
{
     ck_assert(Gtxtopen("/nonexistent/gopher.cat", 0) == (nl_catd) -1);
     ck_assert_str_eq(Gtxt("default", 1), "default");
}
END_TEST

START_TEST(test_locale)
{
     ck_assert_str_eq(Gtxtlocale(LC_ALL, "C"), "C");
}
END_TEST

/*
 * Write text to a file and open it as a message catalog, running it through
 * gencat if Locale.c uses catopen()
 */
static nl_catd
open_catalog(char *text)
{
     char source[] = "/tmp/test_locale.XXXXXX";
     char name[64];
     nl_catd result;
     FILE *f;
     int fd = mkstemp(source);

     ck_assert_int_ge(fd, 0);
     f = fdopen(fd, "w");
     ck_assert_ptr_nonnull(f);
#ifdef NO_XPGCAT
     fputs(text, f);
     fclose(f);
     snprintf(name, sizeof(name), "%s", source);
#else
     {
          char command[160];

          fprintf(f, "$set 1\n%s", text);
          fclose(f);
          snprintf(name, sizeof(name), "%s.cat", source);
          snprintf(command, sizeof(command), "gencat %s %s", name, source);
          ck_assert_int_eq(system(command), 0);
     }
#endif
     result = Gtxtopen(name, 0);
     unlink(name);
     unlink(source);
     return result;
}

/* Gtxt() returns the default if the catalog doesn't have the message.  The
   array of messages starts with 10 entries. */
START_TEST(test_quoted)
{
     ck_assert(open_catalog("$quote \"\n1 \"one\"\n3 \"three words\"\n"
                            "4 \"\"\n10 \"ten\"\n50 \"fifty\"\n")
               != (nl_catd) -1);
     ck_assert_str_eq(Gtxt("d", 1), "one");
     ck_assert_str_eq(Gtxt("d", 2), "d");
     ck_assert_str_eq(Gtxt("d", 3), "three words");
     ck_assert_str_eq(Gtxt("d", 4), "");
     ck_assert_str_eq(Gtxt("d", 10), "ten");
     ck_assert_str_eq(Gtxt("d", 11), "d");
     ck_assert_str_eq(Gtxt("d", 50), "fifty");
     ck_assert_str_eq(Gtxt("d", 51), "d");
     ck_assert_str_eq(Gtxt("d", 500), "d");
     ck_assert_str_eq(Gtxt("d", 1), "one");
}
END_TEST

/* An unquoted message ends at the end of the line */
START_TEST(test_unquoted)
{
     ck_assert(open_catalog("1 one\n3 three words\n") != (nl_catd) -1);
     ck_assert_str_eq(Gtxt("d", 1), "one");
     ck_assert_str_eq(Gtxt("d", 2), "d");
     ck_assert_str_eq(Gtxt("d", 3), "three words");
}
END_TEST

#ifdef NO_XPGCAT
/* Gtxtopen() can handle CR LF, a missing message, and no final newline */
START_TEST(test_line_ends)
{
     ck_assert(open_catalog("1 one\r\n2\n3 \n4 four") != (nl_catd) -1);
     ck_assert_str_eq(Gtxt("d", 1), "one");
     ck_assert_str_eq(Gtxt("d", 2), "");
     ck_assert_str_eq(Gtxt("d", 3), "");
     ck_assert_str_eq(Gtxt("d", 4), "four");
     ck_assert(open_catalog("1 one\n2") != (nl_catd) -1);
     ck_assert_str_eq(Gtxt("d", 1), "one");
     ck_assert_str_eq(Gtxt("d", 2), "");
}
END_TEST
#endif

/* A second catalog replaces the messages of the first */
START_TEST(test_reopen)
{
     open_catalog("$quote \"\n1 \"one\"\n2 \"two\"\n");
     open_catalog("$quote \"\n1 \"uno\"\n");
     ck_assert_str_eq(Gtxt("d", 1), "uno");
     ck_assert_str_eq(Gtxt("d", 2), "d");
}
END_TEST

#endif /* GINTERNATIONAL */

int
main(void)
{
     Suite *s = suite_create("Locale");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_default);
#ifdef GINTERNATIONAL
     tcase_add_test(tc, test_open_missing);
     tcase_add_test(tc, test_locale);
     tcase_add_test(tc, test_unquoted);
#ifdef NO_XPGCAT
     tcase_add_test(tc, test_line_ends);
#endif
     tcase_add_test(tc, test_quoted);
     tcase_add_test(tc, test_reopen);
#endif
     suite_add_tcase(s, tc);
     return run_suite(s);
}
