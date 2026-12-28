/*
 * Unit tests for links, local files, URLs, dates, merged items, and
 * GStransmit() in object/GSgopherobj.c, and for readreset() in object/util.c.
 */
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "unit.h"
#include "GSgopherobj.h"
#include "compatible.h"
#include "fileio.h"
#include "util.h"
#include "BUFcopy.h"
#include "STRstring.h"

static char got[8192];

/* Return an open temporary file with text in it */
static int
file_fd(char *text)
{
     char name[] = "/tmp/gopher-unitXXXXXX";
     int  fd = mkstemp(name);
     int  len = strlen(text);

     ck_assert_int_ge(fd, 0);
     unlink(name);
     ck_assert_int_eq((int) write(fd, text, len), len);
     ck_assert_int_eq((int) lseek(fd, 0, SEEK_SET), 0);
     return fd;
}

/* Like strlen(), but fails the test if s is NULL */
static int
length(const char *s)
{
     ck_assert_ptr_nonnull(s);
     return (int) strlen(s);
}

/* Fail the test if s is NULL or doesn't contain sub */
static void
contains(const char *s, const char *sub)
{
     ck_assert_ptr_nonnull(s);
     ck_assert_ptr_nonnull(strstr(s, sub));
}

/* Read the whole file into got and close it */
static char *
contents(int fd)
{
     int len;

     ck_assert_int_eq((int) lseek(fd, 0, SEEK_SET), 0);
     len = read(fd, got, sizeof(got) - 1);
     ck_assert_int_ge(len, 0);
     got[len] = '\0';
     close(fd);
     return got;
}

/* Return length copies of c */
static char *
repeat(char c, int length)
{
     static char text[4096];

     memset(text, c, length);
     text[length] = '\0';
     return text;
}

static GopherObj *
item(char *title, char *path)
{
     GopherObj *gs = GSnew();

     GSsetType(gs, '0');
     GSsetTitle(gs, title);
     GSsetPath(gs, path);
     GSsetHost(gs, "h");
     GSsetPort(gs, 70);
     return gs;
}

/* Read a link and return the result of GSfromLink() */
static int
from_link(GopherObj *gs, char *text)
{
     FileIO *fio = FIOopenfd(file_fd(text), FALSE);
     int    result = GSfromLink(gs, fio, "server", 7070);

     FIOclose(fio);
     return result;
}

/* A path such as "~/x" stays as it is */
START_TEST(test_relative_path)
{
     static char *paths[] = {
	  "~/x", "./x", "", NULL
     };
     char      text[64];
     GopherObj *gs;
     int       i;

     for (i = 0; paths[i] != NULL; i++) {
	  gs = GSnew();
	  snprintf(text, sizeof(text), "Type=0\nPath=%s\n", paths[i]);
	  from_link(gs, text);
	  ck_assert_str_eq(GSgetPath(gs), paths[i]);
	  GSdestroy(gs);
     }
}
END_TEST

/*
 * A link with no Name= line gets an empty title, but one with no Path= line
 * isn't an item.
 */
START_TEST(test_link_no_name)
{
     GopherObj *gs = GSnew();

     ck_assert_int_eq(from_link(gs, "Type=0\nPath=/f\nHost=h\nPort=70\n"),
		      FOUNDEOF);
     ck_assert_ptr_nonnull(GSgetTitle(gs));
     ck_assert_str_eq(GSgetTitle(gs), "");
     GSinit(gs);
     ck_assert_int_eq(from_link(gs, "Type=0\nName=t\nPath=/f\n#\n"
				"Type=1\nPath=/g\n"), MORECOMING);
     ck_assert_str_eq(GSgetTitle(gs), "t");
     GSinit(gs);
     ck_assert_int_eq(from_link(gs, "Type=0\nName=t\nHost=h\n"),
		      HARDERROR);
     GSdestroy(gs);
}
END_TEST

/* The lines that limit which clients a server shows a link to are skipped */
START_TEST(test_link_domain)
{
     static char *lines[] = {
	  "Domain=.example.com", "Domain=!.example.com", "Domain=",
	  "Domaindef=no", "Domain_pat=.*example", "Domain_pat=[",
	  "Domain=a\nDomain=b", NULL
     };
     char      text[128];
     GopherObj *gs = GSnew();
     int       i;

     for (i = 0; lines[i] != NULL; i++) {
	  snprintf(text, sizeof(text), "%s\nType=1\nName=t\n%s\nPath=/f\n"
		   "%s\nHost=h\nPort=71\n", lines[i], lines[i], lines[i]);
	  GSinit(gs);
	  ck_assert_int_eq(from_link(gs, text), FOUNDEOF);
	  ck_assert_int_eq(GSgetType(gs), '1');
	  ck_assert_str_eq(GSgetTitle(gs), "t");
	  ck_assert_str_eq(GSgetPath(gs), "/f");
	  ck_assert_str_eq(GSgetHost(gs), "h");
	  ck_assert_int_eq(GSgetPort(gs), 71);
     }
     GSinit(gs);
     ck_assert_int_eq(from_link(gs, "Domain=h\n"), HARDERROR);
     GSdestroy(gs);
}
END_TEST

/* Return a new empty file in /tmp.  The caller frees the name. */
static char *
temp_name(void)
{
     char name[] = "/tmp/gopher-unitXXXXXX";
     int  fd = mkstemp(name);

     ck_assert_int_ge(fd, 0);
     close(fd);
     return strdup(name);
}

/*
 * GSunlinkLocalFile() removes the local file but keeps its name.  GSinit()
 * and GSdestroy() remove the file too.
 */
START_TEST(test_unlink_local)
{
     GopherObj *gs = GSnew();
     char      *name = temp_name();

     GSunlinkLocalFile(gs);
     GSsetLocalFile(gs, "");
     GSunlinkLocalFile(gs);
     GSsetLocalFile(gs, name);
     GSunlinkLocalFile(gs);
     ck_assert_int_ne(access(name, F_OK), 0);
     ck_assert_str_eq(GSgetLocalFile(gs), name);
     GSunlinkLocalFile(gs);
     free(name);

     name = temp_name();
     GSsetLocalFile(gs, name);
     GSinit(gs);
     ck_assert_int_ne(access(name, F_OK), 0);
     ck_assert_ptr_null(GSgetLocalFile(gs));
     free(name);

     name = temp_name();
     GSsetLocalFile(gs, name);
     GSdestroy(gs);
     ck_assert_int_ne(access(name, F_OK), 0);
     free(name);
}
END_TEST

START_TEST(test_abstract)
{
     static char *texts[] = {
	  "Path=x\nAbstract=a\nHost=h\n",
	  "Path=x\nAbstract=a\\\nb\nHost=h\n",
	  "Path=x\nAbstract=a\\\n\nHost=h\n",
	  "Path=x\nAbstract=\nHost=h\n",
	  "Path=x\nAbstract=\\\n\\\n\nHost=h\n",
	  "Path=x\nHost=h\nAbstract=a\\",
	  "Path=x\nHost=h\nAbstract=a\\\n",
	  NULL
     };
     GopherObj *gs;
     int       i;

     for (i = 0; texts[i] != NULL; i++) {
	  gs = GSnew();
	  from_link(gs, texts[i]);
	  ck_assert_str_eq(GSgetPath(gs), "x");
	  ck_assert_str_eq(GSgetHost(gs), "h");
	  GSdestroy(gs);
     }
}
END_TEST

/* A newline in text from a server doesn't add a line to a link */
START_TEST(test_to_link)
{
     GopherObj *gs = item("a\nType=1\r\nName=b", "/p\n\nHost=evil\r");
     int       fd = file_fd("");

     GStoLink(gs, fd, FALSE);
     ck_assert_str_eq(contents(fd), "#\nType=0\nName=a Type=1  Name=b\n"
		      "Path=/p  Host=evil \nHost=h\nPort=70\n");
     GSdestroy(gs);
}
END_TEST

/* A long link survives GStoLink() and GSfromLink() */
START_TEST(test_link_long)
{
     GopherObj *gs = item(repeat('t', 1021), "");
     GopherObj *copy = GSnew();
     int       fd = file_fd("");
     char      *text;

     GSsetPath(gs, repeat('s', 1023));
     GSplusnew(gs);
     GSsetGplus(gs, TRUE);
     GStoLink(gs, fd, TRUE);
     text = contents(fd);
     ck_assert_ptr_nonnull(strstr(text, "Port=70\nAdmin=\nModDate=\n"));
     from_link(copy, strstr(text, "Type="));
     ck_assert_str_eq(GSgetTitle(copy), GSgetTitle(gs));
     ck_assert_str_eq(GSgetPath(copy), GSgetPath(gs));
     ck_assert_str_eq(GSgetHost(copy), "h");
     GSdestroy(gs);
     GSdestroy(copy);
}
END_TEST

/* GSfromURL() keeps long paths, and parts can be missing */
START_TEST(test_from_url)
{
     static char *urls[][2] = {
	  {"http://h/p", "GET /p"},
	  {"http://h/", "GET /"},
	  {"http://h", "GET /"},
	  {"ftp://h/d/f", "ftp:h@/d/f"},
	  {"ftp://h/", "ftp:h@/"},
	  {"ftp://h", "ftp:h@/"},
	  {"http://h//p", "GET //p"},
	  {"ftp://h//d", "ftp:h@//d"},
	  /* A URL without "://" has no host and no path */
	  {"http:", "GET /"},
	  {"http:p", "GET /"},
	  {"ftp:", "ftp:@/"},
	  {"ftp:d", "ftp:@/"},
	  {NULL, NULL}
     };
     static int lengths[] = {247, 248, 249, 250, 251, 252, 255, 1000, 0};
     GopherObj *gs;
     char      url[1100];
     int       i;

     for (i = 0; urls[i][0] != NULL; i++) {
	  gs = GSnew();
	  GSfromURL(gs, urls[i][0], "gate", 70, 0);
	  ck_assert_str_eq(GSgetPath(gs), urls[i][1]);
	  GSdestroy(gs);
     }

     for (i = 0; lengths[i] != 0; i++) {
	  gs = GSnew();
	  snprintf(url, sizeof(url), "http://h/%s", repeat('p', lengths[i]));
	  GSfromURL(gs, url, "gate", 70, 0);
	  ck_assert_int_eq(length(GSgetPath(gs)), 5 + lengths[i]);
	  GSdestroy(gs);

	  gs = GSnew();
	  snprintf(url, sizeof(url), "ftp://h/%s", repeat('p', lengths[i]));
	  GSfromURL(gs, url, "gate", 70, 0);
	  ck_assert_int_eq(length(GSgetPath(gs)), 7 + lengths[i]);
	  GSdestroy(gs);
     }
}
END_TEST

START_TEST(test_url_html)
{
     static char *urls[] = {
	  "gopher://h:70/hhalidate%201", "gopher://h/hhalidate%201",
	  "gopher://h:70/1validate%201", "gopher://h/1validate%201",
	  "gopher:///hhalidate%201", "gopher:///1validate%201",
	  "gopher://h:70/hhalidate%20123", "gopher://h:70/1validate%20123",
	  "gopher://h", "gopher://", NULL
     };
     GopherObj *gs;
     int       i;

     for (i = 0; urls[i] != NULL; i++) {
	  gs = GSnew();
	  GSsetURL(gs, urls[i]);
	  ck_assert_int_eq((int) strlen(GSgetURLhtml(gs, "")),
			   (int) strlen(urls[i]));
	  GSdestroy(gs);
     }
}
END_TEST

START_TEST(test_mod_date)
{
     static char *bad[] = {"", "<", "<1", "<2005", "<2005010203040", "x",
	  "<2005010203040x>", "<-2005010203040>", NULL};
     char      date[32];
     GopherObj *gs = GSnew();
     struct tm *tm;
     int       i;

     ck_assert_ptr_null(GSgetModDateTM(gs));
     for (i = 0; bad[i] != NULL; i++) {
	  GSsetModDate(gs, bad[i]);
	  ck_assert_ptr_null(GSgetModDateTM(gs));
	  ck_assert_str_eq(GSgetModDate(gs), bad[i]);
     }

     GSsetModDate(gs, "Sun <20050102030405>");
     tm = GSgetModDateTM(gs);
     ck_assert_ptr_nonnull(tm);
     strftime(date, sizeof(date), "%Y%m%d%H%M%S", tm);
     ck_assert_str_eq(date, "20050102030405");
     for (i = 0; i < 20; i++)
	  contains(GSgetModDate(gs), "<20050102030405>");
     GSdestroy(gs);
}
END_TEST

/* A merge keeps the size and the comments of the first view */
START_TEST(test_merge)
{
     static int lengths[] = {0, 1, 63, 64, 255, 256, 1000, 0};
     GopherObj *gs, *overlay;
     VIewobj   *view;
     int       i;

     for (i = 0; i < 7; i++) {
	  gs = item("t", "0/x");
	  GSplusnew(gs);
	  GSaddView(gs, "Text/plain", "En_US", 1);
	  view = GSgetView(gs, 0);
	  VIsetSize(view, lengths[i] ? repeat('s', lengths[i]) : NULL);
	  VIsetComments(view, lengths[i] ? repeat('c', lengths[i]) : NULL);

	  overlay = GSnew();
	  GSsetType(overlay, '9');
	  GSsetHost(overlay, "h2");
	  GSmerge(gs, overlay);
	  ck_assert_str_eq(GSgetPath(gs), "9/x");
	  ck_assert_str_eq(GSgetHost(gs), "h2");
	  ck_assert_int_eq(GSgetNumViews(gs), 1);
	  view = GSgetView(gs, 0);
	  if (lengths[i] == 0) {
	       ck_assert_ptr_null(VIgetSize(view));
	       ck_assert_ptr_null(VIgetComments(view));
	  }
	  else {
	       ck_assert_int_eq(length(VIgetSize(view)), lengths[i]);
	       ck_assert_int_eq(length(VIgetComments(view)), lengths[i]);
	  }
	  GSdestroy(gs);
	  GSdestroy(overlay);
     }

     /* An item without a path, and views in both items */
     gs = GSnew();
     overlay = item(NULL, NULL);
     GSsetType(overlay, '9');
     GSplusnew(overlay);
     GSaddView(overlay, "image/gif", "", 1);
     GSmerge(gs, overlay);
     ck_assert_ptr_null(GSgetPath(gs));
     ck_assert_int_eq(GSgetNumViews(gs), 1);
     ck_assert_str_eq(VIgetType(GSgetView(gs, 0)), "image/gif");
     GSsetPath(gs, "");
     GSmerge(gs, overlay);
     ck_assert_str_eq(GSgetPath(gs), "");
     GSdestroy(gs);
     GSdestroy(overlay);
}
END_TEST

/* readreset() throws away the data of a closed descriptor */
START_TEST(test_readreset)
{
     char line[16];
     int  fd, other;

     readreset();
     fd = file_fd("one\ntwo\n");
     ck_assert_int_gt(readline(fd, line, sizeof(line)), 0);
     ck_assert_str_eq(line, "one\n");
     other = file_fd("three\n");
     ck_assert_int_eq(dup2(other, fd), fd);
     close(other);
     readreset();
     ck_assert_int_gt(readline(fd, line, sizeof(line)), 0);
     ck_assert_str_eq(line, "three\n");
     ck_assert_int_eq(readline(fd, line, sizeof(line)), 0);
     close(fd);
}
END_TEST

/* Return an open, empty temporary file */
static int
empty_fd(void)
{
     char name[] = "/tmp/gopher-unitXXXXXX";
     int  fd = mkstemp(name);

     ck_assert_int_ge(fd, 0);
     unlink(name);
     return fd;
}

/*
 * Return what GStransmit() writes for gs and the arguments.  The caller frees
 * it.
 */
static char *
transmit(GopherObj *gs, char *search, char *command, char *view)
{
     int   fd = empty_fd();
     off_t size;
     char  *text;

     GStransmit(gs, fd, search, command, view);
     size = lseek(fd, 0, SEEK_END);
     ck_assert_int_ge((int) size, 0);
     ck_assert_int_eq((int) lseek(fd, 0, SEEK_SET), 0);
     text = malloc((size_t) size + 1);
     ck_assert_ptr_nonnull(text);
     ck_assert_int_eq((int) read(fd, text, (size_t) size), (int) size);
     text[size] = '\0';
     close(fd);
     return text;
}

/* Check that GStransmit() writes wanted for gs and the arguments */
static void
check_transmit(GopherObj *gs, char *search, char *command, char *view,
	       char *wanted)
{
     char *text = transmit(gs, search, command, view);

     ck_assert_str_eq(text, wanted);
     free(text);
}

/* Return a NULL-terminated array of copies of the lines for GSsetAskdata() */
static char **
askdata(int count, char *line)
{
     char **ask = malloc(sizeof(char *) * (count + 1));
     int  i;

     ck_assert_ptr_nonnull(ask);
     for (i = 0; i < count; i++) {
	  ask[i] = STRdupl(line);
     }
     ask[count] = NULL;
     return ask;
}

/* A plain Gopher request has the selector and the search words */
START_TEST(test_transmit_gopher)
{
     GopherObj *gs = item("t", "1/x");

     check_transmit(gs, NULL, NULL, NULL, "1/x\r\n");
     check_transmit(gs, "q w", NULL, NULL, "1/x\tq w\r\n");
     check_transmit(gs, "", NULL, NULL, "1/x\t\r\n");
     /* A plain Gopher request has no command, view, or form */
     check_transmit(gs, NULL, "$", "text/plain", "1/x\r\n");
     check_transmit(gs, "q", "+", "text/plain", "1/x\tq\r\n");
     GSplusnew(gs);
     GSsetAskdata(gs, askdata(2, "a"));
     check_transmit(gs, NULL, NULL, NULL, "1/x\r\n");

     /* The selector isn't changed */
     GSsetPath(gs, "a\tb\r\nc");
     check_transmit(gs, NULL, NULL, NULL, "a\tb\r\nc\r\n");
     GSsetPath(gs, "");
     check_transmit(gs, NULL, NULL, NULL, "\r\n");
     GSdestroy(gs);

     gs = GSnew();
     ck_assert_ptr_null(GSgetPath(gs));
     check_transmit(gs, NULL, NULL, NULL, "\r\n");
     check_transmit(gs, "q", NULL, NULL, "\tq\r\n");
     GSdestroy(gs);
}
END_TEST

/* A Gopher+ request adds the command and the view */
START_TEST(test_transmit_gplus)
{
     GopherObj *gs = item("t", "1/x");

     GSsetGplus(gs, TRUE);
     check_transmit(gs, NULL, NULL, NULL, "1/x\r\n");
     check_transmit(gs, NULL, "$", NULL, "1/x\t$\r\n");
     check_transmit(gs, NULL, "!", NULL, "1/x\t!\r\n");
     check_transmit(gs, NULL, "+", "text/plain En_US",
		    "1/x\t+text/plain En_US\r\n");
     check_transmit(gs, "q", "$", NULL, "1/x\tq\t$\r\n");
     check_transmit(gs, "", "", "", "1/x\t\t\r\n");
     check_transmit(gs, NULL, NULL, "text/plain", "1/xtext/plain\r\n");

     /* An item without Gopher+ attributes has no form */
     ck_assert_ptr_null(GSgetAskdata(gs));
     GSplusnew(gs);
     ck_assert_ptr_null(GSgetAskdata(gs));
     check_transmit(gs, NULL, "+", NULL, "1/x\t+\r\n");
     GSdestroy(gs);

     gs = GSnew();
     GSsetGplus(gs, TRUE);
     check_transmit(gs, NULL, NULL, NULL, "\r\n");
     check_transmit(gs, "q", "$", "v", "\tq\t$v\r\n");
     GSdestroy(gs);
}
END_TEST

/* With a form, the answers go after a header */
START_TEST(test_transmit_form)
{
     GopherObj *gs = item("t", "1/x");
     char      **ask;

     GSsetGplus(gs, TRUE);
     GSplusnew(gs);
     GSsetAskdata(gs, askdata(0, NULL));
     check_transmit(gs, NULL, NULL, NULL, "1/x\t1\r\n+-1\r\n.\r\n");

     ask = askdata(3, "");
     free(ask[0]);
     ask[0] = STRdupl("one");
     free(ask[2]);
     ask[2] = STRdupl("a\tb");
     GSsetAskdata(gs, ask);
     check_transmit(gs, NULL, NULL, NULL,
		    "1/x\t1\r\n+-1\r\none\r\n\r\na\tb\r\n.\r\n");
     check_transmit(gs, "q", "+", "text/plain",
		    "1/x\tq\t+text/plain\t1\r\n+-1\r\none\r\n\r\na\tb\r\n"
		    ".\r\n");
     GSdestroy(gs);
}
END_TEST

/* Long fields and large forms aren't cut */
START_TEST(test_transmit_long)
{
     static int lengths[] = {1, 255, 256, 1023, 1024, 4096, 100000};
     GopherObj *gs;
     char      *text, *wanted, *path, *search;
     size_t    size;
     int       i;

     for (i = 0; i < 7; i++) {
	  path = STRdupl(repeat('p', lengths[i] < 4000 ? lengths[i] : 4000));
	  search = STRdupl(repeat('s', lengths[i] < 3000 ? lengths[i] : 3000));
	  gs = item("t", path);
	  GSsetGplus(gs, TRUE);
	  GSplusnew(gs);
	  GSsetAskdata(gs, askdata(lengths[i], repeat('a', 100)));

	  size = strlen(path) + strlen(search) + 20 +
	       (size_t) lengths[i] * 102;
	  wanted = malloc(size);
	  ck_assert_ptr_nonnull(wanted);
	  ck_assert(BUFprintf(wanted, size, "%s\t%s\t+\t1\r\n+-1\r\n",
			      path, search));
	  text = transmit(gs, search, "+", NULL);
	  ck_assert_int_eq((int) strlen(text),
			   (int) (strlen(wanted) + lengths[i] * 102 + 3));
	  ck_assert_mem_eq(text, wanted, strlen(wanted));
	  ck_assert_str_eq(text + strlen(text) - 3, ".\r\n");
	  ck_assert_mem_eq(text + strlen(wanted), repeat('a', 100), 100);
	  ck_assert_mem_eq(text + strlen(text) - 105, repeat('a', 100), 100);
	  ck_assert_mem_eq(text + strlen(text) - 5, "\r\n", 2);
	  free(text);
	  free(wanted);
	  free(path);
	  free(search);
	  GSdestroy(gs);
     }
}
END_TEST

/* Sending to a closed descriptor fails without a crash */
START_TEST(test_transmit_bad_fd)
{
     GopherObj *gs = item("t", "1/x");
     int       fd = empty_fd();

     close(fd);
     GStransmit(gs, fd, "q", NULL, NULL);
     GSsetGplus(gs, TRUE);
     GSplusnew(gs);
     GSsetAskdata(gs, askdata(3, "a"));
     GStransmit(gs, fd, "q", "+", "v");
     GStransmit(gs, -1, NULL, NULL, NULL);
     GSdestroy(gs);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("GSgopherobj");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_relative_path);
     tcase_add_test(tc, test_link_no_name);
     tcase_add_test(tc, test_link_domain);
     tcase_add_test(tc, test_unlink_local);
     tcase_add_test(tc, test_abstract);
     tcase_add_test(tc, test_to_link);
     tcase_add_test(tc, test_link_long);
     tcase_add_test(tc, test_from_url);
     tcase_add_test(tc, test_url_html);
     tcase_add_test(tc, test_mod_date);
     tcase_add_test(tc, test_merge);
     tcase_add_test(tc, test_readreset);
     tcase_add_test(tc, test_transmit_gopher);
     tcase_add_test(tc, test_transmit_gplus);
     tcase_add_test(tc, test_transmit_form);
     tcase_add_test(tc, test_transmit_long);
     tcase_add_test(tc, test_transmit_bad_fd);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
