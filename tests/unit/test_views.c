/*
 * Unit tests for object/VIews.c and for GSisText() in object/GSgopherobj.c.
 */
#include "unit.h"
#include "VIews.h"
#include "GSgopherobj.h"

/* Check both names of the view in text */
static void
check_names(char *text, char *name, char *pretty)
{
     VIewobj *vi = VInew();
     char line[256];
     char *copy = strdup(text);

     VIfromLine(vi, copy);
     free(copy);
     ck_assert_str_eq(VIgetViewnLang(vi, line, sizeof(line)), name);
     ck_assert_str_eq(VIgetPrettyView(vi, line, sizeof(line)), pretty);
     VIdestroy(vi);
}

START_TEST(test_names)
{
     check_names("text/plain: <1k>", "text/plain", "text/plain [1k]");
     check_names("text/plain En_US: <1k>", "text/plain En_US",
		 "text/plain English (USA) [1k]");
     check_names("text/plain En_US:", "text/plain En_US",
		 "text/plain English (USA)");
     check_names("text/plain unknown: <>", "text/plain unknown",
		 "text/plain");
     check_names("", "", "");
     check_names("text/plain", "text/plain", "text/plain");
     check_names("text/plain:", "text/plain", "text/plain");
     check_names("text/plain ", "text/plain", "text/plain");
     check_names("text/plain En_US", "text/plain En_US",
		 "text/plain English (USA)");
     check_names("text/plain En_US: <1k", "text/plain En_US",
		 "text/plain English (USA) [1k]");
     check_names("text/plain: <", "text/plain", "text/plain");
}
END_TEST

START_TEST(test_no_type)
{
     VIewobj *vi = VInew();
     char line[4];

     memset(line, '#', sizeof(line));
     ck_assert_ptr_eq(VIgetViewnLang(vi, line, sizeof(line)), line);
     ck_assert_str_eq(line, "");
     memset(line, '#', sizeof(line));
     ck_assert_ptr_eq(VIgetPrettyView(vi, line, sizeof(line)), line);
     ck_assert_str_eq(line, "");
     ck_assert_str_eq(VIgetViewnLang(vi, line, 0), "");
     ck_assert_str_eq(VIgetPrettyView(vi, line, 0), "");
     VIdestroy(vi);
}
END_TEST

/* The functions never write more than size bytes */
START_TEST(test_size)
{
     VIewobj *vi = VInew();
     char text[] = "a/b cd: <12>";
     char line[16];
     size_t size;

     VIfromLine(vi, text);
     for (size = 1; size < sizeof(line); size++) {
	  memset(line, '#', sizeof(line));
	  VIgetViewnLang(vi, line, size);
	  ck_assert_int_eq(strncmp(line, "a/b cd", size - 1), 0);
	  ck_assert_int_eq(line[size], '#');
	  ck_assert_uint_lt(strlen(line), size);

	  memset(line, '#', sizeof(line));
	  VIgetPrettyView(vi, line, size);
	  ck_assert_int_eq(strncmp(line, "a/b [12]", size - 1), 0);
	  ck_assert_int_eq(line[size], '#');
	  ck_assert_uint_lt(strlen(line), size);
     }
     VIdestroy(vi);
}
END_TEST

START_TEST(test_is_text)
{
     GopherObj *gs = GSnew();
     char view[300];

     ck_assert(GSisText(gs, "text/plain"));
     ck_assert(GSisText(gs, "Text/plain En_US"));
     ck_assert(GSisText(gs, "application/rtf En_US"));
     ck_assert(!GSisText(gs, "application/octet-stream"));
     ck_assert(!GSisText(gs, "image/gif text"));
     ck_assert(!GSisText(gs, "tex t"));
     ck_assert(!GSisText(gs, ""));
     memset(view, 'L', sizeof(view) - 1);
     view[sizeof(view) - 1] = '\0';
     ck_assert(!GSisText(gs, view));
     memcpy(view, "text/plain ", 11);
     ck_assert(GSisText(gs, view));
     GSdestroy(gs);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("VIews");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_names);
     tcase_add_test(tc, test_no_type);
     tcase_add_test(tc, test_size);
     tcase_add_test(tc, test_is_text);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
