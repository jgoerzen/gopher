/*
 * Unit tests for GDfromNet() and GDplusfromNet() in object/GDgopherdir.c,
 * and for BLcpy() in object/BLblock.c.
 */
#include <fcntl.h>
#include <unistd.h>
#include "unit.h"
#include "GSgopherobj.h"
#include "GDgopherdir.h"
#include "VIews.h"
#include "BLblock.h"
#include "util.h"

static int calls = 0;

static int
count_item(void)
{
     calls++;
     return 0;
}

static char *
title(GopherDirObj *gd, int i)
{
     return GSgetTitle(GDgetEntry(gd, i));
}

/* Return a descriptor that reads text and then gets to the end of file */
static int
text_fd(char *text)
{
     int fds[2];
     int len = strlen(text);

     ck_assert_int_eq(pipe(fds), 0);
     ck_assert_int_eq((int) write(fds[1], text, len), len);
     close(fds[1]);
     return fds[0];
}

START_TEST(test_fromnet_callback)
{
     GopherDirObj *gd = GDnew(1);
     char *menu = "0one\t0/1\tlocalhost\t70\r\n"
          "1two\t1/2\tlocalhost\t70\r\n.\r\n";
     int fd = text_fd(menu);

     GDfromNet(gd, fd, count_item);
     close(fd);
     ck_assert_int_eq(GDgetNumitems(gd), 2);
     ck_assert_int_eq(calls, 2);
     ck_assert_str_eq(title(gd, 0), "one");
     ck_assert_str_eq(title(gd, 1), "two");
     GDdestroy(gd);
}
END_TEST

/* GDfromNet() takes a NULL callback and a menu with no final "." line */
START_TEST(test_fromnet_eof)
{
     GopherDirObj *gd = GDnew(1);
     int fd = text_fd("0one\t0/1\tlocalhost\t70\r\n");

     GDfromNet(gd, fd, NULL);
     close(fd);
     ck_assert_int_eq(GDgetNumitems(gd), 1);
     ck_assert_str_eq(title(gd, 0), "one");
     GDdestroy(gd);
}
END_TEST

START_TEST(test_fromnet_nothing)
{
     GopherDirObj *gd = GDnew(1);
     int fd = text_fd("");

     GDfromNet(gd, fd, count_item);
     close(fd);
     fd = text_fd(".\r\n");
     GDfromNet(gd, fd, count_item);
     close(fd);
     ck_assert_int_eq(GDgetNumitems(gd), 0);
     ck_assert_int_eq(calls, 0);
     GDdestroy(gd);
}
END_TEST

/* The last item ends with "." and returns without a callback */
START_TEST(test_plusfromnet_callback)
{
     GopherDirObj *gd = GDnew(1);
     int fd = text_fd("+INFO: 0one\t0/1\tlocalhost\t70\t+\r\n"
                      "+INFO: 0two\t0/2\tlocalhost\t70\t+\r\n.\r\n");

     ck_assert_int_eq(GDplusfromNet(gd, fd, count_item), 2);
     close(fd);
     ck_assert_int_eq(GDgetNumitems(gd), 2);
     ck_assert_int_eq(calls, 1);
     ck_assert_str_eq(title(gd, 0), "one");
     ck_assert_str_eq(title(gd, 1), "two");
     GDdestroy(gd);
}
END_TEST

START_TEST(test_plusfromnet_bad)
{
     static char *bad[] = {"", ".\r\n", "x", "+ADMIN: x\r\n"};
     GopherDirObj *gd = GDnew(1);
     int i, fd;

     for (i = 0; i < 4; i++) {
          fd = text_fd(bad[i]);
          ck_assert_int_le(GDplusfromNet(gd, fd, count_item), 0);
          close(fd);
     }
     ck_assert_int_eq(GDgetNumitems(gd), 0);
     ck_assert_int_eq(calls, 0);
     GDdestroy(gd);
}
END_TEST

/*
 * Malformed menus, most of which lack the final "." line
 */
static char *bad_menus[] = {
     "",
     "0",
     "0\r\n",
     "0title",
     "0title\r\n",
     "0title\tpath",
     "0title\tpath\r\n",
     "0title\tpath\thost",
     "0title\tpath\thost\r\n",
     "0\t\t\t\r\n",
     "0\t\t\t\t\t\t\r\n",
     "\t\t\t\r\n",
     "\r\n",
     "3\r\n",
     "3error\r\n",
     "3error\tx\r\n.\r\n",
     "i\t\t\t\r\n",
     "itext\r\n",
     "x\tunknown\th\t70\r\n",
     "1t\tp\th\t70\t+\r\n",
     "1t\tp\th\t70\t?\r\n",
     "7t\tp\th\tnot a port\r\n",
     "0t\tp\th\t70\r\n0\r\n0t2\t",
     ".",
     ".\r",
};

/*
 * Malformed Gopher+ directories.  Each "#" becomes a line of 600 bytes.
 */
static char *bad_plus[] = {
     "+INFO: \r\n",
     "+INFO: 0\r\n",
     "+INFO: 0t\r\n",
     "+INFO: 0t\tp\r\n",
     "+INFO: 0t\tp\th\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+",
     "+INFO: 0t\tp\th\t70\t+\r\n+:",
     "+INFO: 0t\tp\th\t70\t+\r\n+:\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+VIEWS:",
     "+INFO: 0t\tp\th\t70\t+\r\n+VIEWS:\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+VIEWS:\r\n \r\n :\r\n <>\r\n"
          " text/plain\r\n text/plain :\r\n text/plain En_US: <\r\n"
          " :::: <1k> x\r\n #\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ADMIN:\r\n Admin:\r\n Mod-Date:\r\n"
          " Mod-Date: <\r\n Mod-Date: <2000\r\n TTL:\r\n x\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ADMIN:\r\n Mod-Date: <99999999999999>\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ADMIN:\r\n Admin: x\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+URL:\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+URL:\r\n \r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+URL:\r\n gopher://\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ABSTRACT:\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ABSTRACT: 0g\tp\th\t70\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+ASK:\r\n Ask:\r\n Choose: x\r\n"
          " Select: \r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+X:\r\n.\r\n+INFO: \r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n+INFO: 0u\r\n",
     "+INFO: 3err\r\n+INFO: 0t\tp\th\t70\t+\r\n",
     "+INFO: 0t\tp\th\t70\t+\r\n#",
};

/* Return text with each "#" replaced by 600 "a"s */
static char *
expand(char *text)
{
     static char out[8192];
     size_t n = 0;

     for (; *text != '\0'; text++) {
          if (*text == '#') {
               ck_assert_uint_lt(n + 600, sizeof(out));
               memset(out + n, 'a', 600);
               n += 600;
          } else {
               ck_assert_uint_lt(n + 1, sizeof(out));
               out[n++] = *text;
          }
     }
     out[n] = '\0';
     return out;
}

/*
 * Check the fields that the client uses without testing for NULL in each item
 * of gd, and then try the functions that print or send an item.
 */
static void
check_items(GopherDirObj *gd, char *input)
{
     int i, j;
     int devnull = open("/dev/null", O_WRONLY);
     GopherObj *gs;
     char line[256];

     ck_assert_int_ge(devnull, 0);
     for (i = 0; i < GDgetNumitems(gd); i++) {
          gs = GDgetEntry(gd, i);
          ck_assert_msg(GSgetTitle(gs) != NULL, "no title: %s", input);
          ck_assert_msg(GSgetPath(gs) != NULL, "no path: %s", input);
          ck_assert_msg(GSgetHost(gs) != NULL, "no host: %s", input);
          for (j = 0; j < GSgetNumViews(gs); j++) {
               VIewobj *vi = GSgetView(gs, j);

               ck_assert_msg(VIgetType(vi) != NULL, "no view type: %s",
                             input);
               (void) VIgetViewnLang(vi, line, sizeof(line));
               (void) VIgetPrettyView(vi, line, sizeof(line));
          }
          for (j = 0; j < GSgetNumBlocks(gs); j++)
               ck_assert_msg(BLgetName(GSgetBlock(gs, j)) != NULL,
                             "no block name: %s", input);
          (void) GSgetModDate(gs);
          (void) GSgetURL(gs, "");
          GStoNet(gs, devnull);
          GStoLink(gs, devnull, TRUE);
     }
     close(devnull);
}

/* Read text with GDfromNet() and check the items */
static void
check_menu(char *text)
{
     GopherDirObj *gd = GDnew(1);
     int fd = text_fd(text);

     GDfromNet(gd, fd, NULL);
     close(fd);
     readreset();
     check_items(gd, text);
     GDdestroy(gd);
}

/* Read text with GDplusfromNet() and check the items */
static void
check_plus(char *text)
{
     GopherDirObj *gd = GDnew(1);
     int fd = text_fd(text);

     (void) GDplusfromNet(gd, fd, NULL);
     close(fd);
     readreset();
     check_items(gd, text);
     GDdestroy(gd);
}

/*
 * BLcpy() copies the gopher reference of a block, so that we can destroy both
 * blocks.
 */
START_TEST(test_block_gref_copy)
{
     Blockobj *orig = BLnew();
     Blockobj *copy = BLnew();
     GopherObj *gs = GSnew();

     GSsetType(gs, '0');
     GSsetTitle(gs, "ref");
     GSsetPath(gs, "p");
     GSsetHost(gs, "h");
     BLsetName(orig, "ABSTRACT");
     BLsetGref(orig, gs);
     BLcpy(copy, orig);
     ck_assert_str_eq(GSgetTitle(orig->data.gs), "ref");
     ck_assert_str_eq(GSgetTitle(copy->data.gs), "ref");
     ck_assert_ptr_ne(orig->data.gs, copy->data.gs);
     BLdestroy(orig);
     ck_assert_str_eq(GSgetTitle(copy->data.gs), "ref");
     BLdestroy(copy);
}
END_TEST

/*
 * Even in a malformed menu, every item has a title, a path, and a host, every
 * view has a type, and every block has a name.
 */
START_TEST(test_fromnet_malformed)
{
     size_t i;

     for (i = 0; i < sizeof(bad_menus) / sizeof(bad_menus[0]); i++) {
          check_menu(bad_menus[i]);
          check_plus(bad_menus[i]);
     }
     for (i = 0; i < sizeof(bad_plus) / sizeof(bad_plus[0]); i++) {
          check_plus(expand(bad_plus[i]));
          check_menu(expand(bad_plus[i]));
     }
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("GDgopherdir");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_fromnet_callback);
     tcase_add_test(tc, test_fromnet_eof);
     tcase_add_test(tc, test_fromnet_nothing);
     tcase_add_test(tc, test_plusfromnet_callback);
     tcase_add_test(tc, test_plusfromnet_bad);
     tcase_add_test(tc, test_block_gref_copy);
     tcase_add_test(tc, test_fromnet_malformed);
     suite_add_tcase(s, tc);
     return run_suite(s);
}
