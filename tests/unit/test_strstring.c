/*
 * Unit tests for object/STRstring.c.
 */
#include "unit.h"
#include "STRstring.h"

START_TEST(test_set)
{
     String *s = STRnew();

     ck_assert_ptr_eq(STRget(s), NULL);
     STRset(s, "");
     ck_assert_str_eq(STRget(s), "");
     STRset(s, "a longer string");
     ck_assert_str_eq(STRget(s), "a longer string");
     STRset(s, "short");
     ck_assert_str_eq(STRget(s), "short");
     STRset(s, NULL);
     ck_assert_ptr_eq(STRget(s), NULL);
     STRset(s, "again");
     ck_assert_str_eq(STRget(s), "again");
     STRdestroy(s);
}
END_TEST

/* The new value can be the old value, or the end of it */
START_TEST(test_set_overlap)
{
     String *s = STRnew();
     char   *end;

     STRset(s, "0123456789abcdefghijklmnopqrstuvwxyz");
     STRset(s, STRget(s));
     ck_assert_str_eq(STRget(s), "0123456789abcdefghijklmnopqrstuvwxyz");
     STRset(s, STRget(s) + 1);
     ck_assert_str_eq(STRget(s), "123456789abcdefghijklmnopqrstuvwxyz");
     end = STRget(s);
     ck_assert_ptr_nonnull(end);
     STRset(s, end + strlen(end));
     ck_assert_str_eq(STRget(s), "");
     STRset(s, STRget(s));
     ck_assert_str_eq(STRget(s), "");
     STRdestroy(s);
}
END_TEST

START_TEST(test_cat)
{
     String *s = STRnew();

     ck_assert_ptr_eq(STRcat(s, NULL), NULL);
     STRcat(s, "one");
     ck_assert_str_eq(STRget(s), "one");
     STRcat(s, "");
     ck_assert_str_eq(STRget(s), "one");
     STRcat(s, " two");
     ck_assert_str_eq(STRget(s), "one two");
     STRdestroy(s);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("STRstring");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_set);
     tcase_add_test(tc, test_set_overlap);
     tcase_add_test(tc, test_cat);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
