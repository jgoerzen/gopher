/*
 * Unit tests for object/CHRset.c.
 *
 * CHRinit() takes any name, so most of this doesn't depend on the locale.
 * The width of characters in UTF-8 mode comes from wcwidth(), so those tests
 * only run if there's a UTF-8 locale.
 */
#include "config.h"
#include "unit.h"
#include <locale.h>
#include <time.h>
#ifdef HAVE_WCHAR_H
#include <wctype.h>
#endif
#include "CHRset.h"
#include "STRstring.h"
#include "util.h"

#define BAD "\xEF\xBF\xBD"

/* Select UTF-8 mode.  Returns FALSE if this system can't do it. */
static boolean
use_utf8(void)
{
     CHRinit("UTF-8", TRUE);
     return(CHRgetmode() == CHR_UTF8 &&
	    (setlocale(LC_CTYPE, "C.UTF-8") != NULL ||
	     setlocale(LC_CTYPE, "en_US.UTF-8") != NULL));
}

/* Check a string that we have to free */
static void
check_free(char *got, const char *wanted)
{
     ck_assert_str_eq(got, wanted);
     free(got);
}

static void
check_display(const char *text, const CHRset *set, const char *wanted)
{
     check_free(CHRtodisplay(text, set), wanted);
}

/* Does c come back from UTF-8, or fail if it's not a character? */
static boolean
code_point_ok(unsigned long c)
{
     char       text[5];
     const char *cp = text;
     size_t     len = CHRencode(c, text);

     text[len] = '\0';
     if (c > 0x10FFFFUL || (c >= 0xD800 && c <= 0xDFFF))
	  return(!CHRisutf8(text, len, FALSE) && CHRnext(&cp) == CHRBAD &&
		 cp == text + 1);

     if (!CHRisutf8(text, len, FALSE) || CHRnext(&cp) != c ||
	 cp != text + len || CHRnext(&cp) != 0 || cp != text + len)
	  return(FALSE);
     if (len == 1)
	  return(TRUE);

     /* Without the last byte it's only fine if it can be cut */
     if (CHRisutf8(text, len - 1, FALSE) || !CHRisutf8(text, len - 1, TRUE))
	  return(FALSE);
     text[len - 1] = '\0';
     cp = text;
     return(CHRnext(&cp) == CHRBAD);
}

/* An assertion for each one would take too long */
START_TEST(test_code_points)
{
     unsigned long c;

     for (c = 1; c < 0x120000UL && code_point_ok(c); c++)
	  ;
     ck_assert_msg(c == 0x120000UL, "U+%04lX", c);
}
END_TEST

/*
 * Get the length of the valid character at text, or 0.  Decode it without
 * looking at the values, and see if it encodes to the same bytes.
 */
static size_t
plain_length(const char *text)
{
     unsigned char first = (unsigned char) *text;
     unsigned long c;
     char          again[5];
     size_t        len, i;

     if (first < 0x80)
	  return(1);
     for (len = 0; len < 8 && (first & (0x80 >> len)); len++)
	  ;
     if (len < 2 || len > 4)
	  return(0);

     c = first & (0x7FUL >> len);
     for (i = 1; i < len; i++) {
	  if ((text[i] & 0xC0) != 0x80)
	       return(0);
	  c = (c << 6) | (unsigned long) (text[i] & 0x3F);
     }
     if (c > 0x10FFFFUL || (c >= 0xD800 && c <= 0xDFFF))
	  return(0);
     if (CHRencode(c, again) != len || memcmp(text, again, len) != 0)
	  return(0);
     return(len);
}

/* Does CHRnext() go through text like plain_length() does? */
static boolean
text_ok(const char *text)
{
     const char *cp, *start;
     size_t     len;
     boolean    valid = TRUE;

     for (cp = text; *cp != '\0'; ) {
	  start = cp;
	  len   = plain_length(cp);
	  if (len == 0)
	       valid = FALSE;
	  if ((CHRnext(&cp) == CHRBAD) != (len == 0) ||
	      cp != start + (len == 0 ? 1 : len))
	       return(FALSE);
     }
     return(CHRisutf8(text, strlen(text), FALSE) == valid);
}

/* Random bytes that are often the edge of a range */
START_TEST(test_random)
{
     static const unsigned char edges[] = {
	  0x01, 0x41, 0x7F, 0x80, 0x8F, 0x90, 0x9F, 0xA0, 0xBF, 0xC0, 0xC1,
	  0xC2, 0xDF, 0xE0, 0xE1, 0xEC, 0xED, 0xEE, 0xEF, 0xF0, 0xF1, 0xF3,
	  0xF4, 0xF5, 0xFF
     };
     unsigned long seed = 1;
     char          text[12];
     size_t        i;
     int           run;

     for (run = 0; run < 300000; run++) {
	  for (i = 0; i < sizeof(text) - 1; i++) {
	       seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
	       text[i] = (char) edges[(seed >> 16) % sizeof(edges)];
	  }
	  text[(seed >> 8) % sizeof(text)] = '\0';
	  text[sizeof(text) - 1] = '\0';

	  if (!text_ok(text))
	       ck_abort_msg("run %d", run);
     }
}
END_TEST

/* Raw mode leaves everything alone */
START_TEST(test_raw)
{
     char   all[256];
     int    i, used;
     size_t len;

     for (i = 0; i < 255; i++)
	  all[i] = (char) (i + 1);
     all[255] = '\0';

     CHRinit(NULL, TRUE);
     ck_assert_int_eq(CHRgetmode(), CHR_RAW);
     check_display(all, NULL, all);
     check_display(all, CHRlookup("iso-8859-1"), all);
     check_display(NULL, NULL, "");
     check_free(CHRtolocal(all), all);
     check_free(CHRlocaltodisplay(all), all);
     check_free(CHRtoserver(all, CHRlookup("iso-8859-1")), all);
     /* Bytes from 0x80 to 0x9F show as ~X */
     ck_assert_int_eq(CHRwidth("a\xE9\x80"), 4);
     ck_assert_int_eq(CHRwidth("\x7F\x80\x9F\xA0\xFF"), 8);
     ck_assert_uint_eq(CHRfit("a\xE9\x80", NULL, 0, 2, &used), 2);
     ck_assert_int_eq(used, 2);
     ck_assert_uint_eq(CHRfit("a\xE9\x80", NULL, 0, 3, &used), 2);
     ck_assert_int_eq(used, 2);
     ck_assert_uint_eq(CHRfit("a\xE9\x80", NULL, 0, 4, &used), 3);
     ck_assert_int_eq(used, 4);
     ck_assert_str_eq(CHRcasestr("caf\xE9 AU", " au", &len), " AU");
     ck_assert_uint_eq(len, 3);
}
END_TEST

START_TEST(test_lookup)
{
     static const char *const latin1[] = {
	  "ISO-8859-1", "iso_8859-1", "ISO8859-1", "latin1", "Latin-1",
	  "windows-1252", "CP1252"
     };
     static const char *const bad[] = {
	  "", "-", "no-such-set", "iso-8859-", "iso-8859-1x", "../x", "C"
     };
     size_t i;

     ck_assert_ptr_eq(CHRlookup("UTF-8"), CHRutf8);
     ck_assert_ptr_eq(CHRlookup("utf8"), CHRutf8);
     for (i = 0; i < sizeof(latin1) / sizeof(latin1[0]); i++) {
	  ck_assert_ptr_ne(CHRlookup(latin1[i]), NULL);
	  ck_assert_ptr_eq(CHRlookup(latin1[i]), CHRlookup(latin1[i]));
     }
     ck_assert_str_eq(CHRname(CHRlookup("windows-1252")), "windows-1252");
     ck_assert_ptr_eq(CHRlookup(NULL), NULL);
     for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	  ck_assert_ptr_eq(CHRlookup(bad[i]), NULL);
}
END_TEST

START_TEST(test_modes)
{
     CHRinit("ANSI_X3.4-1968", TRUE);
     ck_assert_int_eq(CHRgetmode(), CHR_ASCII);
     CHRinit("no-such-set", TRUE);
     ck_assert_int_eq(CHRgetmode(), CHR_ASCII);
     CHRinit("", TRUE);
     ck_assert_int_eq(CHRgetmode(), CHR_ASCII);
     CHRinit("utf-8", FALSE);
     ck_assert_int_eq(CHRgetmode(), CHR_ASCII);
     CHRinit("ISO8859-1", FALSE);
     ck_assert_int_eq(CHRgetmode(), CHR_8BIT);
}
END_TEST

/* The C locale gets ASCII, and a question mark for the rest */
START_TEST(test_ascii)
{
     CHRinit("US-ASCII", TRUE);
     check_display(NULL, NULL, "");
     check_display("", NULL, "");
     check_display("plain", NULL, "plain");
     check_display("caf\xC3\xA9", NULL, "caf?");
     check_display("caf\xE9", NULL, "caf?");
     check_display("\xE2\x80\x9Cq\xE2\x80\x9D \xE2\x80\x99\xE2\x80\x94"
		   "\xE2\x80\xA6", NULL, "\"q\" '-...");
     check_display("\x93q\x94 \x92\x97\x85", NULL, "\"q\" '-...");
     check_display("e\xCC\x81.", NULL, "e.");
     check_display("\xE2\x94\x8C\xE2\x94\x80\xE2\x94\x82\xE2\x96\x88", NULL,
		   "+-|#");
     check_display("\xE6\x97\xA5", NULL, "?");
     check_display("\xC2\x9B" "31m", NULL, "?31m");
     check_display("\x1B[m\x7F", NULL, "^[[m^?");
     check_display("a\xE9", CHRutf8, "a?");
     check_free(CHRtolocal("a\xC3\xA9"), "a?");
     check_free(CHRtolocal(NULL), "");
     ck_assert_int_eq(CHRwidth("\xE2\x80\xA6"), 3);
}
END_TEST

/* A Latin-1 terminal gets its own characters, but no control characters */
START_TEST(test_latin1)
{
     CHRinit("ISO-8859-1", TRUE);
     check_display("caf\xE9", NULL, "caf\xC3\xA9");
     check_display("caf\xC3\xA9 \xC5\x93", NULL, "caf\xC3\xA9 ?");
     check_display("\x93\x80\x9B", NULL, "\"?>");
     check_display("\xC2\xA0\xC3\xBF", NULL, "\xC2\xA0\xC3\xBF");
     check_display("\xC2\x80\xC2\x9F", NULL, "??");
     check_free(CHRtolocal("caf\xC3\xA9\xC3\xBF"), "caf\xE9\xFF");
     check_free(CHRtolocal("\xE2\x82\xAC"), "?");
     check_free(CHRlocaltodisplay("caf\xE9"), "caf\xC3\xA9");
     check_free(CHRlocaltodisplay("caf\xC3\xA9"), "caf\xC3\xA9");
     check_free(CHRlocaltodisplay(NULL), "");

     /* Typed text goes out in UTF-8, or in the set of the server */
     check_free(CHRtoserver("caf\xE9", NULL), "caf\xC3\xA9");
     check_free(CHRtoserver("caf\xE9", CHRutf8), "caf\xC3\xA9");
     check_free(CHRtoserver("caf\xE9", CHRlookup("latin1")), "caf\xE9");
     check_free(CHRtoserver(NULL, NULL), "");
     ck_assert_ptr_eq(CHRtoserver("\x93", NULL), NULL);
}
END_TEST

/* Some bytes that only windows-1252 has, and all those that are the same in
   ISO-8859-1 */
START_TEST(test_windows1252)
{
     const CHRset *set = CHRlookup("iso-8859-1");
     char         text[2], utf8[5];
     int          i;

     CHRinit("windows-1252", TRUE);
     check_display("\x80 \x93\x94 \x9F", set,
		   "\xE2\x82\xAC \xE2\x80\x9C\xE2\x80\x9D \xC5\xB8");
     check_free(CHRtolocal("\xE2\x82\xAC\xC5\xB8"), "\x80\x9F");
     /* Not assigned */
     check_display("\x81\x8D\x8F\x90\x9D", set, "?????");

     text[1] = '\0';
     for (i = 0xA0; i <= 0xFF; i++) {
	  text[0] = (char) i;
	  utf8[CHRencode((unsigned long) i, utf8)] = '\0';
	  check_display(text, set, utf8);
	  check_free(CHRtolocal(utf8), text);
     }
}
END_TEST

START_TEST(test_utf8)
{
     char *marks;

     if (!use_utf8())
	  return;

     check_display("\xC3\xA9 \xE6\x97\xA5 \xF0\x9F\x98\x80", NULL,
		   "\xC3\xA9 \xE6\x97\xA5 \xF0\x9F\x98\x80");
     check_display("caf\xE9 \x93q\x94", NULL,
		   "caf\xC3\xA9 \xE2\x80\x9Cq\xE2\x80\x9D");
     /* One bad byte makes it the fallback, unless it has to be UTF-8 */
     check_display("\xC3\xA9\xE9x", NULL, "\xC3\x83\xC2\xA9\xC3\xA9x");
     check_display("\xC3\xA9\xE9", CHRutf8, "\xC3\xA9" BAD);
     check_display("\xE6\x97", CHRutf8, BAD BAD);

     /* Control characters, in both forms */
     check_display("\xC2\x80\xC2\x9B\xC2\x9F", NULL, BAD BAD BAD);
     check_display("\x81\x9D", CHRlookup("iso-8859-1"), BAD BAD);
     check_display("\x1B]0;x\x07\r\n", NULL, "^[]0;x^G^M^J");
     /* Direction overrides, and marks that we don't need */
     check_display("a\xE2\x80\xAE\xE2\x80\xAA\xE2\x81\xA6\xE2\x81\xA9", NULL,
		   "a" BAD BAD BAD BAD);
     check_display("\xEF\xBB\xBF" "a\xE2\x80\x8F", NULL, "a");
     /* Not a character */
     check_display("\xEF\xBF\xBF", NULL, BAD);

     /* A mark needs something to go on, and there can't be too many */
     check_display("\xCC\x81", NULL, " \xCC\x81");
     check_display("\t\xCC\x81", NULL, "\t \xCC\x81");
     marks = CHRtodisplay("e\xCC\x81\xCC\x82\xCC\x83\xCC\x84\xCC\x85\xCC\x86x",
			  NULL);
     ck_assert_str_eq(marks, "e\xCC\x81\xCC\x82\xCC\x83\xCC\x84x");
     ck_assert_int_eq(CHRwidth(marks), 2);
     /* It's the same when we do it again */
     check_display(marks, NULL, marks);
     free(marks);
     check_display(" \xCC\x81", NULL, " \xCC\x81");

     check_free(CHRtolocal("\xC3\xA9"), "\xC3\xA9");
     check_free(CHRtoserver("\xC3\xA9", NULL), "\xC3\xA9");
     check_free(CHRtoserver("\xC3\xA9", CHRlookup("latin1")), "\xE9");
     check_free(CHRtoserver("", CHRlookup("latin1")), "");
     ck_assert_ptr_eq(CHRtoserver("a\xE6\x97\xA5", CHRlookup("latin1")),
		      NULL);
     ck_assert_ptr_eq(CHRtoserver("\xE9", CHRlookup("latin1")), NULL);
}
END_TEST

#ifdef HAVE_ICONV
START_TEST(test_iconv)
{
     static const char *const bad[] = {
	  "Shift_JIS", "EUC-JP", "GBK", "Big5", "EUC-KR", "UTF-16",
	  "UTF-16LE", "UTF-7", "ISO-2022-JP", "ISO-8859-2//TRANSLIT",
	  "US-ASCII", "KOI8-R/", " ", "no-such-set"
     };
     size_t i;

     for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	  ck_assert_msg(CHRlookup(bad[i]) == NULL, "%s", bad[i]);

     CHRinit("KOI8-R", TRUE);
     ck_assert_int_eq(CHRgetmode(), CHR_8BIT);
     check_display("\xC1\xC2 \xC3\xA9", CHRlookup("KOI8-R"),
		   "\xD0\xB0\xD0\xB1 \xD1\x86\xE2\x95\x98");
     check_free(CHRtolocal("\xD0\xB0"), "\xC1");

     if (!use_utf8())
	  return;
     check_display("\xB1\xA0\x80", CHRlookup("ISO-8859-2"),
		   "\xC4\x85\xC2\xA0" BAD);
     check_display("\xC1\xFF", CHRlookup("KOI8-R"), "\xD0\xB0\xD0\xAA");
     check_free(CHRtoserver("\xC4\x85", CHRlookup("ISO-8859-2")), "\xB1");
     ck_assert_ptr_eq(CHRlookup("KOI8-R"), CHRlookup("koi8r"));
}
END_TEST
#endif

static void
check_textset(const char *text, boolean whole, const CHRset *set)
{
     ck_assert_ptr_eq(CHRtextset(text, strlen(text), whole), set);
}

START_TEST(test_textset)
{
     const CHRset *other = CHRgetfallback();

     check_textset("", TRUE, CHRutf8);
     check_textset("abc", TRUE, CHRutf8);
     check_textset("\xC3\xA9", TRUE, CHRutf8);
     check_textset("\xC3\xA9 \xFF", TRUE, other);
     check_textset("caf\xE9", TRUE, other);
     check_textset("\xE9", TRUE, other);
     check_textset("\xE6\x97", TRUE, other);
     check_textset("\xC3\xA9\xE6\x97", TRUE, CHRutf8);
     check_textset("\xC3\xA9 \xF0", TRUE, CHRutf8);
     check_textset("\xC3\xA9\x97", TRUE, other);
     /* More can follow */
     check_textset("\xE6\x97", FALSE, CHRutf8);
     check_textset("\xE9 ", FALSE, other);

     if (use_utf8())
	  check_display("\xC3\xA9\xE6\x97", NULL, "\xC3\xA9" BAD BAD);
}
END_TEST

START_TEST(test_charlen)
{
     CHRinit(NULL, TRUE);
     ck_assert_uint_eq(CHRcharlen(""), 0);
     ck_assert_uint_eq(CHRcharlen("\xC3\xA9"), 1);
     CHRinit("ISO-8859-1", TRUE);
     ck_assert_uint_eq(CHRcharlen("\xC3\xA9"), 1);

     if (!use_utf8())
	  return;
     ck_assert_uint_eq(CHRcharlen(""), 0);
     ck_assert_uint_eq(CHRcharlen("ab"), 1);
     ck_assert_uint_eq(CHRcharlen("\xC3\xA9x"), 2);
     ck_assert_uint_eq(CHRcharlen("\xF0\x9F\x98\x80"), 4);
     /* Marks belong to the character */
     ck_assert_uint_eq(CHRcharlen("e\xCC\x81\xCC\x82x"), 5);
     ck_assert_uint_eq(CHRcharlen("\xCC\x81x"), 2);
     /* A byte that isn't valid is one character */
     ck_assert_uint_eq(CHRcharlen("\xFF\xFF"), 1);
     ck_assert_uint_eq(CHRcharlen("\xE6\x97"), 1);
}
END_TEST

static void
check_fit(const char *text, int start, int columns, size_t wanted, int width)
{
     int used;

     ck_assert_uint_eq(CHRfit(text, NULL, start, columns, &used), wanted);
     ck_assert_int_eq(used, width);
     ck_assert_uint_eq(CHRfit(text, NULL, start, columns, NULL), wanted);
}

START_TEST(test_fit)
{
     CHRinit("C", TRUE);
     check_fit(NULL, 0, 5, 0, 0);
     check_fit("", 0, 5, 0, 0);
     check_fit("abc", 0, -1, 0, 0);
     check_fit("abc", 0, 0, 0, 0);
     check_fit("abc", 0, 2, 2, 2);
     check_fit("abc", 0, 3, 3, 3);
     check_fit("abc", 0, 4, 3, 3);
     /* Tabs depend on the column */
     check_fit("a\tb", 0, 8, 2, 8);
     check_fit("a\tb", 0, 7, 1, 1);
     check_fit("a\tb", 3, 5, 2, 5);
     /* Both columns of ^X have to fit */
     check_fit("a\001", 0, 2, 1, 1);
     check_fit("a\001", 0, 3, 2, 3);
     check_fit("_\bx", 0, 1, 3, 1);
     check_fit("\bx", 0, 1, 2, 1);

     if (!use_utf8())
	  return;
     ck_assert_int_eq(CHRwidth(NULL), 0);
     ck_assert_int_eq(CHRwidth("\xC3\xA9\xE6\x97\xA5" "e\xCC\x81"), 4);
     check_fit("\xE6\x97\xA5x", 0, 1, 0, 0);
     check_fit("\xE6\x97\xA5x", 0, 2, 3, 2);
     check_fit("\xE6\x97\xA5x", 0, 3, 4, 3);
     /* A mark stays with its character */
     check_fit("e\xCC\x81x", 0, 1, 3, 1);
     check_fit("\xE9x", 0, 1, 1, 1);
}
END_TEST

static void
check_case(const char *text, const char *match, int offset, size_t wanted)
{
     size_t     len = 0;
     const char *got = CHRcasestr(text, match, &len);

     if (offset < 0)
	  ck_assert_ptr_eq(got, NULL);
     else {
	  ck_assert_ptr_eq(got, text + offset);
	  ck_assert_uint_eq(len, wanted);
     }
}

START_TEST(test_casestr)
{
     CHRinit("C", TRUE);
     check_case("A Title", "TITLE", 2, 5);
     check_case("A Title", "", 0, 0);
     check_case("", "", 0, 0);
     check_case("", "x", -1, 0);
     check_case("aab", "AB", 1, 2);
     check_case("ab", "abc", -1, 0);

     if (!use_utf8())
	  return;
     check_case("caf\xC3\xA9s", "CAF\xC3\x89", 0, 5);
     check_case("x\xD0\x96x", "\xD0\xB6", 1, 2);
     check_case("\xC3\x97", "\xC3\xB7", -1, 0);
     /* U+023A is 2 bytes and its lower case U+2C65 is 3 */
#ifdef HAVE_WCHAR_H
     if (towlower(0x023A) == 0x2C65)
	  check_case("a\xC8\xBA" "b", "\xE2\xB1\xA5", 1, 2);
#endif
     /* It includes the marks on the last character */
     check_case("ae\xCC\x81\xCC\x82x", "E", 1, 5);
     check_case("a", "", 0, 0);
     /* A match can't start inside a character */
     check_case("\xC3\xA9", "\xA9", -1, 0);

     if (setlocale(LC_CTYPE, "tr_TR.UTF-8") != NULL)
	  check_case("A TITLE", "title", 2, 5);
}
END_TEST

START_TEST(test_fallback)
{
     if (!use_utf8())
	  return;
     ck_assert_ptr_eq(CHRgetfallback(), CHRlookup("iso-8859-1"));
     CHRsetfallback(CHRutf8);
     check_display("\xE9", NULL, BAD);
     CHRsetfallback(NULL);
     check_display("\xE9", NULL, "\xC3\xA9");
}
END_TEST

/* The time has to grow with the length.  Quadratic would take hours. */
START_TEST(test_time)
{
     static const char *const parts[] = {"\xE9", "\xC3\xA9", "\xCC\x81", "a"};
     const size_t size = 10000000;
     char         *text = (char *) malloc(size + 1);
     char         *out;
     size_t       i, j, len;

     (void) use_utf8();
     for (i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
	  len = strlen(parts[i]);
	  for (j = 0; j + len <= size; j += len)
	       memcpy(text + j, parts[i], len);
	  text[j] = '\0';
	  out = CHRtodisplay(text, NULL);
	  ck_assert_int_ge(CHRwidth(out), 0);
	  ck_assert_ptr_eq(CHRcasestr(out, "zz", &len), NULL);
	  free(out);
     }
     free(text);
}
END_TEST

/* CHRtoutf8() keeps what we can't show, also in the C locale */
START_TEST(test_toutf8)
{
     static const struct {
	  const char *text, *result;
     } cases[] = {
	  {NULL, ""},
	  {"", ""},
	  {"a\033b\t\177", "a\033b\t\177"},
	  {"caf\351", "caf\303\251"},
	  {"caf\303\251", "caf\303\251"},
	  {"\342\200\256x", "\342\200\256x"},
	  {"\220", "\357\277\275"}
     };
     static const char *const codesets[] = {
	  "UTF-8", "ISO-8859-1", "ANSI_X3.4-1968"
     };
     size_t i, j;
     char   *out;

     for (j = 0; j < sizeof(codesets) / sizeof(codesets[0]); j++) {
	  CHRinit(codesets[j], TRUE);
	  for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
	       out = CHRtoutf8(cases[i].text, NULL);
	       ck_assert_str_eq(out, cases[i].result);
	       free(out);
	  }
	  /* The set wins over our guess */
	  out = CHRtoutf8("\303\251\377", CHRutf8);
	  ck_assert_str_eq(out, "\303\251\357\277\275");
	  free(out);
     }

     CHRinit("UTF-8", FALSE);
     out = CHRtoutf8("caf\351\033", NULL);
     ck_assert_str_eq(out, CHRgetmode() == CHR_RAW ? "caf\351\033" :
		      "caf\303\251\033");
     free(out);
}
END_TEST


START_TEST(test_ascii_compare)
{
     if (setlocale(LC_CTYPE, "tr_TR.UTF-8") == NULL)
	  (void) setlocale(LC_CTYPE, "");
     ck_assert_int_eq(ASCIIcasecmp("TITLE", "title"), 0);
     ck_assert_int_eq(ASCIIcasecmp("", ""), 0);
     ck_assert_int_lt(ASCIIcasecmp("", "a"), 0);
     ck_assert_int_gt(ASCIIcasecmp("ab", "A"), 0);
     ck_assert_int_lt(ASCIIcasecmp("a", "B"), 0);
     ck_assert_int_gt(ASCIIcasecmp("\xE9", "z"), 0);
     ck_assert_int_ne(ASCIIcasecmp("\xE9", "\xC9"), 0);
     ck_assert_int_eq(ASCIIncasecmp("ABx", "aby", 2), 0);
     ck_assert_int_ne(ASCIIncasecmp("ABx", "aby", 3), 0);
     ck_assert_int_eq(ASCIIncasecmp("a", "b", 0), 0);
     ck_assert_int_eq(ASCIIncasecmp("a", "A", 9), 0);
}
END_TEST

int
main(void)
{
     Suite *s = suite_create("CHRset");
     TCase *tc = tcase_create("core");

     tcase_set_timeout(tc, UNIT_TIMEOUT);
     tcase_add_test(tc, test_code_points);
     tcase_add_test(tc, test_random);
     tcase_add_test(tc, test_raw);
     tcase_add_test(tc, test_lookup);
     tcase_add_test(tc, test_modes);
     tcase_add_test(tc, test_ascii);
     tcase_add_test(tc, test_latin1);
     tcase_add_test(tc, test_windows1252);
     tcase_add_test(tc, test_utf8);
#ifdef HAVE_ICONV
     tcase_add_test(tc, test_iconv);
#endif
     tcase_add_test(tc, test_textset);
     tcase_add_test(tc, test_charlen);
     tcase_add_test(tc, test_fit);
     tcase_add_test(tc, test_casestr);
     tcase_add_test(tc, test_fallback);
     tcase_add_test(tc, test_time);
     tcase_add_test(tc, test_ascii_compare);
     tcase_add_test(tc, test_toutf8);
     suite_add_tcase(s, tc);
     return(run_suite(s));
}
