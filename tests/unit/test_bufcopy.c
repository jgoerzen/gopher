/*
 * Unit tests for object/BUFcopy.c.
 */
#include "unit.h"
#include "BUFcopy.h"

#define MAXSIZE 8

/* A byte that must not be touched */
#define GUARD '#'

/* Make a buffer with a guard byte after size bytes */
static char *
new_buffer(size_t size, char *text)
{
     char *buffer = (char *) malloc(size + 1);

     memset(buffer, GUARD, size + 1);
     if (size > strlen(text))
	  memcpy(buffer, text, strlen(text) + 1);
     return(buffer);
}

/* Check the result of a function that should have written the string full */
static void
check_result(char *buffer, size_t size, char *full, boolean result)
{
     ck_assert_int_eq(buffer[size], GUARD);
     ck_assert_int_eq(result, strlen(full) < size);
     if (size > 0) {
	  ck_assert_ptr_ne(memchr(buffer, '\0', size), NULL);
	  ck_assert_uint_eq(strlen(buffer),
			    strlen(full) < size ? strlen(full) : size - 1);
	  ck_assert_int_eq(strncmp(buffer, full, strlen(buffer)), 0);
     }
     free(buffer);
}

/* Try every length of text in every size of buffer */
START_TEST(test_sizes)
{
     char *text = "abcdefghij";
     char src[16], full[32];
     char *buffer;
     size_t size, len, start;
     boolean result;

     for (size = 0; size <= MAXSIZE; size++)
	  for (len = 0; len <= strlen(text); len++) {
	       memcpy(src, text, len);
	       src[len] = '\0';

	       buffer = new_buffer(size, "");
	       result = BUFcopy(buffer, size, src);
	       check_result(buffer, size, src, result);

	       buffer = new_buffer(size, "");
	       result = BUFprintf(buffer, size, "%s", src);
	       check_result(buffer, size, src, result);

	       snprintf(full, sizeof(full), "%d-%s", 42, src);
	       buffer = new_buffer(size, "");
	       result = BUFprintf(buffer, size, "%d-%s", 42, src);
	       check_result(buffer, size, full, result);

	       for (start = 0; start < size; start++) {
		    snprintf(full, sizeof(full), "%.*s%s", (int) start,
			     "1234567890", src);
		    buffer = new_buffer(size, "");
		    memcpy(buffer, "1234567890", start);
		    buffer[start] = '\0';
		    result = BUFcat(buffer, size, src);
		    check_result(buffer, size, full, result);
	       }
	  }
}
END_TEST

START_TEST(test_null)
{
     char buffer[4] = "abc";

     ck_assert(BUFcat(buffer, sizeof(buffer), NULL));
     ck_assert_str_eq(buffer, "abc");
     ck_assert(BUFcopy(buffer, sizeof(buffer), NULL));
     ck_assert_str_eq(buffer, "");
     ck_assert(!BUFcopy(NULL, 0, "a"));
     ck_assert(!BUFcat(NULL, 0, "a"));
     ck_assert(!BUFprintf(NULL, 0, "a"));
}
END_TEST

/* BUFcat() terminates a buffer that has no terminator */
START_TEST(test_cat_unterminated)
{
     char buffer[5];

     memcpy(buffer, "abcd#", 5);
     ck_assert(!BUFcat(buffer, 4, ""));
     ck_assert_str_eq(buffer, "abc");
     ck_assert_int_eq(buffer[4], GUARD);
}
END_TEST

START_TEST(test_copy_overlap)
{
     char buffer[8] = "abcdef";

     ck_assert(BUFcopy(buffer, sizeof(buffer), buffer));
     ck_assert_str_eq(buffer, "abcdef");
     ck_assert(BUFcopy(buffer, sizeof(buffer), buffer + 2));
     ck_assert_str_eq(buffer, "cdef");
     ck_assert(BUFcopy(buffer + 1, sizeof(buffer) - 1, buffer));
     ck_assert_str_eq(buffer, "ccdef");
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("BUFcopy");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_sizes);
     tcase_add_test(tc, test_null);
     tcase_add_test(tc, test_cat_unterminated);
     tcase_add_test(tc, test_copy_overlap);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
