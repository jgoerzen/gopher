/*
 * Unit tests for object/url.c, and for GSsetURL(), GSgetURL(), and
 * GSgetURLhtml() in object/GSgopherobj.c.
 */
#include "unit.h"
#include "url.h"
#include "GSgopherobj.h"

static UrlServiceType
service(char *text)
{
     Url *url = URLnew();
     UrlServiceType st;

     URLset(url, text);
     st = URLgetService(url);
     URLdestroy(url);
     return st;
}

START_TEST(test_service)
{
     ck_assert_int_eq(service("gopher://h/"), gopher);
     ck_assert_int_eq(service("http://h/"), http);
     ck_assert_int_eq(service("ftp://h/"), ftp);
     ck_assert_int_eq(service("telnet://h/"), telnet);
     ck_assert_int_eq(service("tn3270://h/"), tn3270);
     ck_assert_int_eq(service("GOPHER://h/"), gopher);
     ck_assert_int_eq(service("gopher:"), gopher);
}
END_TEST

START_TEST(test_service_unknown)
{
     ck_assert_int_eq(service(""), unknown);
     ck_assert_int_eq(service("g"), unknown);
     ck_assert_int_eq(service("gopher"), unknown);
     ck_assert_int_eq(service("https://h/"), unknown);
     ck_assert_int_eq(service(" gopher://h/"), unknown);
     ck_assert_int_eq(service(NULL), unknown);
}
END_TEST

/* URLgetService() keeps the first result, but not if the URL is empty */
START_TEST(test_service_cache)
{
     Url *url = URLnew();

     ck_assert_int_eq(url->service, unset);
     ck_assert_int_eq(URLgetService(url), unknown);
     ck_assert_int_eq(url->service, unset);
     URLset(url, "http://h/");
     ck_assert_int_eq(URLgetService(url), http);
     URLset(url, "ftp://h/");
     ck_assert_int_eq(URLgetService(url), http);
     URLsetService(url, unset);
     ck_assert_int_eq(URLgetService(url), ftp);
     URLdestroy(url);
}
END_TEST

START_TEST(test_set_url)
{
     GopherObj *gs = GSnew();
     char text[3000];

     ck_assert(gs->url == NULL);
     GSsetURL(gs, "http://h/");
     ck_assert_str_eq(URLget(gs->url), "http://h/");
     GSsetURL(gs, "");
     ck_assert_str_eq(URLget(gs->url), "");
     GSsetURL(gs, NULL);
     ck_assert(URLget(gs->url) == NULL);
     memset(text, 'a', sizeof(text) - 1);
     text[sizeof(text) - 1] = '\0';
     GSsetURL(gs, text);
     ck_assert_str_eq(URLget(gs->url), text);
     GSdestroy(gs);
}
END_TEST

/* Check the URL of an item */
static void
check_url(char type, char *host, char *path, char *ticket, char *expected)
{
     GopherObj *gs = GSnew();

     GSsetType(gs, type);
     GSsetHost(gs, host);
     GSsetPort(gs, 70);
     GSsetPath(gs, path);
     ck_assert_str_eq(GSgetURL(gs, ticket), expected);
     GSdestroy(gs);
}

START_TEST(test_get_url)
{
     check_url('0', "h", "", "", "gopher://h:70/0");
     check_url('0', "h", "/a b\"c", NULL, "gopher://h:70/0/a%20b%22c");
     check_url('0', "h", "/a", "t t", "gopher://h:70/0t%20t/a");
     check_url('h', "h", "GET /a b", "", "http://h:70/a%20b");
     check_url('1', "h", "ftp:f@/a b", "", "ftp://f/a%20b");
     check_url('1', "h", "ftp:f/a", "", "ftp://f/a");
     check_url('1', "h", "ftp://f/a", "", "ftp://f/a");
     check_url('8', "h", "", "", "telnet://h:70");
     check_url('8', "h", "me", "", "telnet://h@me:70");
     check_url('T', "h", "me", "", "tn3270://h@me:70");
     check_url('0', "h", "\xc3\xa9", "", "gopher://h:70/0%c3%a9");
}
END_TEST

/* Each byte of a name can need three bytes in the URL */
START_TEST(test_get_url_long)
{
     static char *prefixes[] = {
	  "", "GET /", "ftp:f@", "ftp://", NULL
     };
     static char types[] = "0hT8";
     char path[5001], host[5001], decoded[sizeof(path)];
     GopherObj *gs;
     int i, j;

     for (i = 0; prefixes[i] != NULL; i++)
	  for (j = 0; types[j] != '\0'; j++) {
	       memset(path, '"', sizeof(path) - 1);
	       path[sizeof(path) - 1] = '\0';
	       memcpy(path, prefixes[i], strlen(prefixes[i]));
	       memset(host, ' ', sizeof(host) - 1);
	       host[sizeof(host) - 1] = '\0';
	       gs = GSnew();
	       GSsetType(gs, types[j]);
	       GSsetHost(gs, host);
	       GSsetPath(gs, path);
	       ck_assert_uint_ge(strlen(GSgetURL(gs, path)),
				 strlen(path) - 6);
	       GSdestroy(gs);
	  }

     /* The selector isn't changed */
     memset(path, '"', sizeof(path) - 1);
     gs = GSnew();
     GSsetType(gs, '0');
     GSsetHost(gs, "h");
     GSsetPort(gs, 70);
     GSsetPath(gs, path);
     Fromhexstr(GSgetURL(gs, "") + strlen("gopher://h:70/0"), decoded);
     ck_assert_str_eq(decoded, path);
     GSdestroy(gs);
}
END_TEST

/* Check the parts of a URL */
static void
check_parse(char *text, char *host, int port, char *path, char type)
{
     Url *url = URLnew();

     URLset(url, text);
     ck_assert_str_eq(URLgetHost(url), host);
     ck_assert_int_eq(URLgetPort(url), port);
     ck_assert_str_eq(URLgetPath(url), path);
     if (type != '\0')
	  ck_assert_int_eq(URLgetGophType(url), type);
     URLdestroy(url);
}

START_TEST(test_parse)
{
     check_parse("gopher://h", "h", 70, "/", '1');
     check_parse("gopher://h/", "h", 70, "/", '1');
     check_parse("gopher://h:71", "h", 71, "/", '1');
     check_parse("gopher://h:71/0/a", "h", 71, "/a", '0');
     check_parse("gopher://h/0/a%20b", "h", 70, "/a b", '0');
     check_parse("gopher://h/0/a%", "h", 70, "/a", '0');
     check_parse("telnet://u:p@h", "h", 23, "/", '\0');
     check_parse("telnet://u:%@h:24", "h", 24, "/", '\0');
}
END_TEST

/* GSgetURLhtml() changes the type of an item that has an HTML view */
START_TEST(test_get_url_html)
{
     static char *urls[][2] = {
	  {"gopher://h:70/0/a", "gopher://h:70/hha"},
	  {"gopher://h:70/0", "gopher://h:70/h"},
	  {"gopher://h:70/", "gopher://h:70/"},
	  {"gopher://h:70", "gopher://h:70"},
	  {"http://h/0/a", "http://h/0/a"},
	  {NULL, NULL}
     };
     GopherObj *gs;
     char *url;
     int i;

     for (i = 0; urls[i][0] != NULL; i++) {
	  gs = GSnew();
	  GSplusnew(gs);
	  GSaddView(gs, "text/html", "", 0);
	  GSsetPath(gs, "");
	  GSsetURL(gs, urls[i][0]);
	  url = GSgetURLhtml(gs, "");
	  ck_assert_str_eq(url, urls[i][1]);
	  GSdestroy(gs);
     }
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("url");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_service);
     tcase_add_test(tc, test_service_unknown);
     tcase_add_test(tc, test_service_cache);
     tcase_add_test(tc, test_set_url);
     tcase_add_test(tc, test_get_url);
     tcase_add_test(tc, test_parse);
     tcase_add_test(tc, test_get_url_long);
     tcase_add_test(tc, test_get_url_html);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
