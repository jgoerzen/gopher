/*
 * Unit tests for object/DAarray.c.
 */
#include <limits.h>
#include "unit.h"
#include "DAarray.h"

/* The array elements */
struct item {
     char text[16];
};

static int live = 0;            /* How many are created and not destroyed */
static int inits = 0;           /* Calls to item_init() */

static void *
item_new(void)
{
     struct item *it = (struct item *) malloc(sizeof(struct item));

     it->text[0] = '\0';
     live++;
     return it;
}

static void
item_init(void *p)
{
     ((struct item *) p)->text[0] = '\0';
     inits++;
}

static void
item_destroy(void *p)
{
     free(p);
     live--;
}

static void
item_copy(void *dest, void *src)
{
     memcpy(dest, src, sizeof(struct item));
}

/* Calls to other_copy() */
static int other_copies = 0;

static void
other_copy(void *dest, void *src)
{
     item_copy(dest, src);
     other_copies++;
}

static DynArray *
make(int size)
{
     return DAnew(size, item_new, item_init, item_destroy, item_copy);
}

static void
push(DynArray *da, int n)
{
     struct item it;

     memset(&it, 0, sizeof(it));
     snprintf(it.text, sizeof(it.text), "%06d", n);
     DApush(da, (char *) &it);
}

static int
value(DynArray *da, int i)
{
     return atoi(((struct item *) DAgetEntry(da, i))->text);
}

START_TEST(test_new_destroy)
{
     /* A size of 0 gives 1 entry */
     static int sizes[] = {0, 1, 2, 100};
     static int entries[] = {1, 1, 2, 100};
     DynArray *da;
     int i;

     for (i = 0; i < 4; i++) {
          da = make(sizes[i]);
          ck_assert_int_eq(DAgetNumitems(da), 0);
          ck_assert_int_eq(da->maxsize, entries[i]);
          ck_assert_int_eq(live, entries[i]);
          DAdestroy(da);
          ck_assert_int_eq(live, 0);
     }
}
END_TEST

/* RCMAnew() passes a NULL initfn */
START_TEST(test_null_callbacks)
{
     DynArray *da = DAnew(2, item_new, NULL, item_destroy, item_copy);

     push(da, 1);
     DAinit(da);
     ck_assert_int_eq(DAgetNumitems(da), 0);
     DAdestroy(da);
     ck_assert_int_eq(live, 0);

     da = DAnew(2, item_new, NULL, NULL, item_copy);
     DAdestroy(da);
     ck_assert_int_eq(live, 2);
}
END_TEST

/* The array doubles when a push finds it full */
START_TEST(test_push_grow)
{
     DynArray *da = make(1);
     int i;

     push(da, 0);
     ck_assert_int_eq(da->maxsize, 1);
     push(da, 1);
     ck_assert_int_eq(da->maxsize, 2);
     for (i = 2; i < 1000; i++)
          push(da, i);
     ck_assert_int_eq(DAgetNumitems(da), 1000);
     ck_assert_int_eq(da->maxsize, 1024);
     ck_assert_int_eq(live, 1024);
     for (i = 0; i < 1000; i++)
          ck_assert_int_eq(value(da, i), i);
     DAdestroy(da);
     ck_assert_int_eq(live, 0);
}
END_TEST

/* A size of 0 or less starts with at least 1 entry and still grows */
static const int small_sizes[] = { 0, -1, INT_MIN };

START_TEST(test_small_sizes)
{
     DynArray *da = make(small_sizes[_i]);
     int i;

     ck_assert_int_ge(da->maxsize, 1);
     for (i = 0; i < 5; i++)
	  push(da, i);
     ck_assert_int_eq(DAgetNumitems(da), 5);
     for (i = 0; i < 5; i++)
	  ck_assert_int_eq(value(da, i), i);
     DAdestroy(da);
     ck_assert_int_eq(live, 0);
}
END_TEST

START_TEST(test_grow_sizes)
{
     DynArray *da = make(4);

     push(da, 7);
     DAgrow(da, 3);
     ck_assert_int_eq(da->maxsize, 4);
     DAgrow(da, 0);
     ck_assert_int_eq(da->maxsize, 4);
     DAgrow(da, -1);
     ck_assert_int_eq(da->maxsize, 4);
     DAgrow(da, 4);
     ck_assert_int_eq(da->maxsize, 4);
     ck_assert_int_eq(live, 4);
     DAgrow(da, 5);
     ck_assert_int_eq(da->maxsize, 5);
     ck_assert_int_eq(live, 5);
     ck_assert_int_eq(DAgetNumitems(da), 1);
     ck_assert_int_eq(value(da, 0), 7);
     DAdestroy(da);
}
END_TEST

/* DAinit() runs initfn on every allocated element, used or not */
START_TEST(test_init)
{
     DynArray *da = make(3);

     push(da, 1);
     DAinit(da);
     ck_assert_int_eq(inits, 3);
     ck_assert_int_eq(DAgetNumitems(da), 0);
     ck_assert_int_eq(da->maxsize, 3);
     DAdestroy(da);
}
END_TEST

START_TEST(test_copy)
{
     DynArray *a = make(2);
     DynArray *b = make(1);
     int i;

     push(b, 99);
     DAcpy(b, a);
     ck_assert_int_eq(DAgetNumitems(b), 0);
     for (i = 0; i < 5; i++)
          push(a, i);
     DAcpy(b, a);
     ck_assert_int_eq(DAgetNumitems(b), 5);
     push(a, 5);
     ck_assert_int_eq(DAgetNumitems(b), 5);
     for (i = 0; i < 5; i++)
          ck_assert_int_eq(value(b, i), i);
     DAdestroy(a);
     DAdestroy(b);
     ck_assert_int_eq(live, 0);
}
END_TEST

/* DAcpy() gives the destination the callbacks of the origin */
START_TEST(test_copy_callbacks)
{
     DynArray *a = make(2);
     DynArray *b = DAnew(2, item_new, item_init, item_destroy, other_copy);

     push(a, 1);
     DAcpy(b, a);
     other_copies = 0;
     push(b, 2);
     ck_assert_int_eq(other_copies, 0);
     ck_assert_int_eq(value(b, 1), 2);
     DAdestroy(a);
     DAdestroy(b);
     ck_assert_int_eq(live, 0);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("DAarray");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_new_destroy);
     tcase_add_test(tc, test_null_callbacks);
     tcase_add_test(tc, test_push_grow);
     tcase_add_test(tc, test_grow_sizes);
     tcase_add_loop_test(tc, test_small_sizes, 0,
			 (int) (sizeof(small_sizes) / sizeof(small_sizes[0])));
     tcase_add_test(tc, test_init);
     tcase_add_test(tc, test_copy);
     tcase_add_test(tc, test_copy_callbacks);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
