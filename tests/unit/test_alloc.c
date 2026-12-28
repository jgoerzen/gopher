/*
 * Unit tests for allocation in the library.
 *
 * This includes the source files so that it can replace malloc(), realloc(),
 * strdup(), and free().  It checks that every constructor ends the program
 * through STRnomem when there's no memory, and that nothing leaks when an
 * operation is repeated.
 */
#include <fcntl.h>
#include <unistd.h>
#include "unit.h"

/* How many calls succeed before they all start to fail */
static int allocations = 0;

/* How many allocations haven't been freed */
static long live = 0;

static void *
test_malloc(size_t size)
{
     void *p = (allocations-- > 0) ? malloc(size) : NULL;

     if (p != NULL)
	  live++;
     return p;
}

static void *
test_realloc(void *old, size_t size)
{
     void *p = (allocations-- > 0) ? realloc(old, size) : NULL;

     if (p != NULL && old == NULL)
	  live++;
     return p;
}

static char *
test_strdup(const char *s)
{
     char *p = test_malloc(strlen(s) + 1);

     if (p != NULL)
	  memcpy(p, s, strlen(s) + 1);
     return p;
}

static void
test_free(void *p)
{
     if (p != NULL)
	  live--;
     free(p);
}

#define malloc test_malloc
#define realloc test_realloc
#define strdup test_strdup
#define free test_free
#include "../../object/STRstring.c"
#include "../../object/BLblock.c"
#include "../../object/DAarray.c"
#include "../../object/GDgopherdir.c"
#include "../../object/VIews.c"
#include "../../object/url.c"
#include "../../object/GSgopherobj.c"
#include "../../object/fileio.c"
#include "../../object/util.c"
#undef malloc
#undef realloc
#undef strdup
#undef free

/* The exit status shows that STRnomem was called */
static void
nomem(void)
{
     _exit(42);
}

static void
setup(void)
{
     STRnomem = nomem;
}

/* Without STRnomem, the program exits with status 1 */
START_TEST(test_no_handler)
{
     STRnomem = NULL;
     allocations = 0;
     STRnew();
}
END_TEST

START_TEST(test_set_first)
{
     allocations = 1;
     STRset(STRnew(), "text");
}
END_TEST

START_TEST(test_set_longer)
{
     String *s;

     allocations = 2;
     s = STRnew();
     STRset(s, "text");
     STRset(s, "longer text");
}
END_TEST

START_TEST(test_cat)
{
     String *s;

     allocations = 2;
     s = STRnew();
     STRset(s, "text");
     STRcat(s, "longer text");
}
END_TEST

/* A value that fits needs no memory */
START_TEST(test_set_fits)
{
     String *s;

     allocations = 2;
     s = STRnew();
     STRset(s, "text");
     STRset(s, "new");
     STRset(s, NULL);
     STRset(s, "old");
     ck_assert_str_eq(STRget(s), "old");
     STRdestroy(s);
}
END_TEST

/* The loop index of each test says which allocation fails */
START_TEST(test_blnew)
{
     allocations = _i;
     BLnew();
}
END_TEST

START_TEST(test_danew)
{
     allocations = _i;
     DAnew(4, NULL, NULL, NULL, BLcpyDA);
}
END_TEST

START_TEST(test_dagrow)
{
     DynArray *da;

     allocations = 2;
     da = DAnew(4, NULL, NULL, NULL, BLcpyDA);
     allocations = 0;
     DAgrow(da, 100);
}
END_TEST

/*
 * A size that's too large has to fail like any other allocation.  With 32-bit
 * pointers, the size of 1 << 30 pointers doesn't fit in size_t.
 */
START_TEST(test_dagrow_limit)
{
     DynArray *da;

     allocations = 10;
     da = DAnew(4, NULL, NULL, NULL, BLcpyDA);
     DAgrow(da, 1 << 30);
}
END_TEST

START_TEST(test_gdnew)
{
     allocations = _i;
     GDnew(4);
}
END_TEST

START_TEST(test_vinew)
{
     allocations = _i;
     VInew();
}
END_TEST

START_TEST(test_urlnew)
{
     allocations = _i;
     URLnew();
}
END_TEST

START_TEST(test_gsnew)
{
     allocations = _i;
     GSnew();
}
END_TEST

START_TEST(test_gsplusnew)
{
     GopherObj *gs;

     allocations = 10;
     gs = GSnew();
     allocations = _i;
     GSplusnew(gs);
}
END_TEST

START_TEST(test_fioopenfd)
{
     allocations = _i;
     FIOopenfd(0, FALSE);
}
END_TEST

/* The first FIOreadbuf() allocates the buffer */
START_TEST(test_fioreadbuf)
{
     FileIO *fio;
     char   buf[16];

     allocations = 10;
     fio = FIOopenfd(open("/dev/null", O_RDONLY), FALSE);
     allocations = 0;
     FIOreadbuf(fio, buf, sizeof(buf));
}
END_TEST

/* The first Tohexstr() allocates the table of plain bytes */
START_TEST(test_tohexstr)
{
     char out[16];

     allocations = 0;
     Tohexstr("a b", out);
}
END_TEST

/* Destroying a URL frees everything that parsing it allocated */
START_TEST(test_url_parse)
{
     char *urls[] = { "gopher://host:7070/1/x", "gopher:x", "ftp://u:p@h/",
		      "http://h" };
     long before;
     int  i;
     Url  *url;

     allocations = 1000000;
     for (i = 0; i < 4; i++) {
	  before = live;
	  url = URLnew();
	  URLset(url, urls[i]);
	  (void) URLgetHost(url);
	  URLdestroy(url);
	  ck_assert_msg(live == before, "%s: %ld", urls[i], live - before);
     }
}
END_TEST

/*
 * Open, read, and close a FileIO many times and check for leaks.  FIOclose()
 * keeps closed FileIO objects for reuse, so we start counting after the first
 * round.
 */
START_TEST(test_fio_cycle)
{
     long   after_first = 0;
     char   buf[16];
     FileIO *fio;
     int    i;

     allocations = 1000000;
     for (i = 0; i < 200; i++) {
	  fio = FIOopenfd(open("/dev/null", O_RDONLY), FALSE);
	  ck_assert_int_eq(FIOreadbuf(fio, buf, sizeof(buf)), 0);
	  FIOclose(fio);
	  if (i == FIOMAXOFILES)
	       after_first = live;
     }
     ck_assert_int_eq(live, after_first);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("alloc");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_checked_fixture(tc, setup, NULL);
     tcase_add_exit_test(tc, test_no_handler, 1);
     tcase_add_exit_test(tc, test_set_first, 42);
     tcase_add_exit_test(tc, test_set_longer, 42);
     tcase_add_exit_test(tc, test_cat, 42);
     tcase_add_test(tc, test_set_fits);
     tcase_add_loop_exit_test(tc, test_blnew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_danew, 42, 0, 2);
     tcase_add_exit_test(tc, test_dagrow, 42);
     tcase_add_exit_test(tc, test_dagrow_limit, 42);
     tcase_add_loop_exit_test(tc, test_gdnew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_vinew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_urlnew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_gsnew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_gsplusnew, 42, 0, 1);
     tcase_add_loop_exit_test(tc, test_fioopenfd, 42, 0, 1);
     tcase_add_exit_test(tc, test_fioreadbuf, 42);
     tcase_add_exit_test(tc, test_tohexstr, 42);
     tcase_add_test(tc, test_url_parse);
     tcase_add_test(tc, test_fio_cycle);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
