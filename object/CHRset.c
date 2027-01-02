/*
 * CHRset.c
 * Character sets: converting text so that we can show it, and back.
 */

#include "config.h"
/* This asks for the extensions that declare wcwidth() */
#include "STRstring.h"
#include "CHRset.h"
#include "compatible.h"
#include "util.h"

#ifdef HAVE_WCHAR_H
#include <wchar.h>
#include <wctype.h>
#endif

#ifdef HAVE_ICONV
#include <iconv.h>
#endif

/* Shown for a character that we can't show */
#define REPLACEMENT 0xFFFDUL

/* More marks than this on one character can spill over other lines, and
   ncurses only keeps this many. */
#define MAXMARKS 4

/* What the name of a character set can have in it */
#define CHRNAMECHARS "abcdefghijklmnopqrstuvwxyz" \
     "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "0123456789-_.:"

/* One step of CHRput() writes up to this much */
#define MAXPUT 8

struct CHRset_struct {
     char           *name;
     boolean        utf8;
     unsigned short map[128];	/* For the bytes 0x80 to 0xFF, or 0 */
     CHRset         *next;
};

/*
 * ISO-8859-1 has nothing but control characters from 0x80 to 0x9F, and most
 * text with those bytes that claims to be ISO-8859-1 is really windows-1252.
 * So we use this for both, like web browsers do.
 */
static const unsigned short windows1252[32] = {
     0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
     0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0,      0x017D, 0,
     0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
     0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178
};

static CHRset utf8set = {"utf-8", TRUE, {0}, NULL};
const CHRset *const CHRutf8 = &utf8set;

static CHRmode       mode = CHR_RAW;
static CHRset        localset;		/* For CHR_8BIT */
static const CHRset  *fallback = NULL;
static CHRset        *sets = NULL;	/* What CHRlookup() found so far */


/*
 * Compare names of character sets.  Systems spell them differently, so only
 * look at the letters and digits.
 */

static boolean
CHRsamename(const char *a, const char *b)
{
     for (;;) {
	  while (*a == '-' || *a == '_' || *a == ' ')
	       a++;
	  while (*b == '-' || *b == '_' || *b == ' ')
	       b++;
	  if (ASCIItolower(*a) != ASCIItolower(*b))
	       return(FALSE);
	  if (*a == '\0')
	       return(TRUE);
	  a++;
	  b++;
     }
}

static boolean
CHRislatin1(const char *name)
{
     return(CHRsamename(name, "iso-8859-1") || CHRsamename(name, "latin1") ||
	    CHRsamename(name, "iso8859-1"));
}

static boolean
CHRiswindows1252(const char *name)
{
     return(CHRsamename(name, "windows-1252") || CHRsamename(name, "cp1252"));
}

static void
CHRfillwindows1252(CHRset *set)
{
     int i;

     for (i = 0; i < 32; i++)
	  set->map[i] = windows1252[i];
     for (; i < 128; i++)
	  set->map[i] = (unsigned short) (0x80 + i);
}


#ifdef HAVE_ICONV
/*
 * Convert one byte with cd.  Returns 0 if there's no character for it, or
 * CHRBAD if it's not a whole character.
 */

static unsigned long
CHRiconv(iconv_t cd, int byte)
{
     char          in = (char) byte, out[16];
     char          *inptr = &in, *outptr = out;
     const char    *cp = out;
     size_t        inleft = 1, outleft = sizeof(out) - 1, result;
     unsigned long c;

     (void) iconv(cd, NULL, NULL, NULL, NULL);
     /* The second argument is const on some systems.  A void pointer works
	for both. */
     result = iconv(cd, (void *) &inptr, &inleft, &outptr, &outleft);
     if (result == (size_t) -1)
	  return(errno == EILSEQ ? 0 : CHRBAD);
     if (result > 0)
	  return(0);

     *outptr = '\0';
     c = CHRnext(&cp);
     return((c == 0 || *cp != '\0') ? CHRBAD : c);
}

/*
 * Fill in the map of set with what iconv() does with each byte
 */

static boolean
CHRfilliconv(CHRset *set, const char *name)
{
     iconv_t       cd;
     unsigned long c;
     int           i;
     boolean       ok = TRUE, found = FALSE;

     cd = iconv_open("UTF-8", name);
     if (cd == (iconv_t) -1)
	  return(FALSE);

     /* The lower half has to be ASCII */
     for (i = ' '; i < 0x7F && ok; i++)
	  ok = CHRiconv(cd, i) == (unsigned long) i;

     for (i = 0; i < 128 && ok; i++) {
	  c = CHRiconv(cd, 0x80 + i);
	  if (c == CHRBAD)
	       ok = FALSE;
	  else if (c >= 0x80 && c <= 0xFFFF) {
	       set->map[i] = (unsigned short) c;
	       found = TRUE;
	  } else
	       set->map[i] = 0;
     }
     iconv_close(cd);
     return(ok && found);
}
#endif


/*
 * Fill in the map of set.  Returns FALSE if we don't know the character set,
 * or if it doesn't have one byte for each character.
 */

static boolean
CHRfill(CHRset *set, const char *name)
{
     if (CHRislatin1(name) || CHRiswindows1252(name)) {
	  CHRfillwindows1252(set);
	  return(TRUE);
     }

#ifdef HAVE_ICONV
     /* Don't give iconv_open() things like "//TRANSLIT", or an empty name,
	which can mean the set of the locale */
     if (*name != '\0' && name[strspn(name, CHRNAMECHARS)] == '\0')
	  return(CHRfilliconv(set, name));
#endif
     return(FALSE);
}


const CHRset *
CHRlookup(const char *name)
{
     CHRset *set;

     if (name == NULL)
	  return(NULL);

     if (CHRsamename(name, "utf-8"))
	  return(CHRutf8);

     for (set = sets; set != NULL; set = set->next)
	  if (CHRsamename(name, set->name))
	       return(set);

     set = (CHRset *) STRalloc(NULL, sizeof(CHRset));
     set->utf8 = FALSE;
     if (!CHRfill(set, name)) {
	  free(set);
	  return(NULL);
     }
     set->name = STRdupl(name);
     set->next = sets;
     sets = set;
     return(set);
}

const char *
CHRname(const CHRset *set)
{
     return(set->name);
}


void
CHRinit(const char *codeset, boolean widecurses)
{
     int i;

     if (codeset == NULL) {
	  mode = CHR_RAW;
	  return;
     }

     mode = CHR_ASCII;
     memset(localset.map, 0, sizeof(localset.map));
     if (CHRsamename(codeset, "utf-8")) {
#ifdef HAVE_WCWIDTH
	  if (widecurses)
	       mode = CHR_UTF8;
#endif
     } else if (CHRfill(&localset, codeset)) {
	  mode = CHR_8BIT;
	  /* Don't send bytes that are control characters to the terminal */
	  for (i = 0; i < 128; i++)
	       if (localset.map[i] < 0xA0 ||
		   (i < 32 && CHRislatin1(codeset)))
		    localset.map[i] = 0;
     }
}

CHRmode
CHRgetmode(void)
{
     return(mode);
}

const CHRset *
CHRlocalset(void)
{
     if (mode == CHR_8BIT)
	  return(&localset);
     return(mode == CHR_ASCII ? CHRgetfallback() : CHRutf8);
}


void
CHRsetfallback(const CHRset *set)
{
     fallback = set;
}

const CHRset *
CHRgetfallback(void)
{
     if (fallback == NULL)
	  fallback = CHRlookup("iso-8859-1");
     return(fallback);
}


/*
 * Get the number of bytes after the first byte c of a character, and put the
 * range for the second byte in *low and *high, which rules out overlong forms,
 * surrogates, and anything above U+10FFFF.  Returns -1 if no character starts
 * with c.
 */

static int
CHRmore(unsigned char c, unsigned char *low, unsigned char *high)
{
     *low  = 0x80;
     *high = 0xBF;

     if (c < 0x80)
	  return(0);
     if (c < 0xC2)
	  return(-1);
     if (c < 0xE0)
	  return(1);
     if (c < 0xF0) {
	  if (c == 0xE0)
	       *low = 0xA0;
	  else if (c == 0xED)
	       *high = 0x9F;
	  return(2);
     }
     if (c > 0xF4)
	  return(-1);
     if (c == 0xF0)
	  *low = 0x90;
     else if (c == 0xF4)
	  *high = 0x8F;
     return(3);
}


unsigned long
CHRnext(const char **cp)
{
     const unsigned char *s = (const unsigned char *) *cp;
     unsigned char       low, high;
     unsigned long       c = *s;
     int                 more, i;

     if (c == 0)
	  return(0);

     more = CHRmore(*s, &low, &high);
     if (more > 0)
	  c &= 0x3FUL >> more;

     /* The terminator isn't in the range, so this stops there */
     for (i = 1; i <= more; i++) {
	  if (s[i] < low || s[i] > high) {
	       more = -1;
	       break;
	  }
	  c = (c << 6) | (s[i] & 0x3F);
	  low  = 0x80;
	  high = 0xBF;
     }

     if (more < 0) {
	  (*cp)++;
	  return(CHRBAD);
     }
     *cp += more + 1;
     return(c);
}


size_t
CHRencode(unsigned long c, char *out)
{
     if (c < 0x80) {
	  out[0] = (char) c;
	  return(1);
     }
     if (c < 0x800) {
	  out[0] = (char) (0xC0 | (c >> 6));
	  out[1] = (char) (0x80 | (c & 0x3F));
	  return(2);
     }
     if (c < 0x10000UL) {
	  out[0] = (char) (0xE0 | (c >> 12));
	  out[1] = (char) (0x80 | ((c >> 6) & 0x3F));
	  out[2] = (char) (0x80 | (c & 0x3F));
	  return(3);
     }
     out[0] = (char) (0xF0 | (c >> 18));
     out[1] = (char) (0x80 | ((c >> 12) & 0x3F));
     out[2] = (char) (0x80 | ((c >> 6) & 0x3F));
     out[3] = (char) (0x80 | (c & 0x3F));
     return(4);
}


boolean
CHRisutf8(const char *text, size_t len, boolean cut)
{
     const unsigned char *s = (const unsigned char *) text;
     unsigned char       low, high;
     size_t              pos = 0;
     int                 more;

     while (pos < len) {
	  more = CHRmore(s[pos++], &low, &high);
	  if (more < 0)
	       return(FALSE);
	  for (; more > 0; more--) {
	       if (pos >= len)
		    return(cut);
	       if (s[pos] < low || s[pos] > high)
		    return(FALSE);
	       pos++;
	       low  = 0x80;
	       high = 0xBF;
	  }
     }
     return(TRUE);
}

const CHRset *
CHRtextset(const char *text, size_t len, boolean whole)
{
     size_t cut, i;

     if (CHRisutf8(text, len, !whole))
	  return(CHRutf8);

     if (whole && CHRisutf8(text, len, TRUE)) {
	  /* Without characters before the last one, it's more likely to be
	     another set */
	  for (cut = len; cut > 0 && (text[cut - 1] & 0xC0) == 0x80; cut--)
	       ;
	  for (i = 0; i + 1 < cut; i++)
	       if ((unsigned char) text[i] >= 0x80)
		    return(CHRutf8);
     }
     return(CHRgetfallback());
}



/* Get the next character of text in set, like CHRnext() */
static unsigned long
CHRdecode(const char **cp, const CHRset *set)
{
     unsigned char byte = (unsigned char) **cp;

     if (set->utf8 || byte < 0x80)
	  return(CHRnext(cp));

     (*cp)++;
     return(set->map[byte - 0x80] == 0 ? CHRBAD : set->map[byte - 0x80]);
}

/* Get the byte for c in set.  Returns -1 if it has none. */
static int
CHRtobyte(unsigned long c, const CHRset *set)
{
     int i;

     if (c < 0x80)
	  return((int) c);
     for (i = 0; i < 128; i++)
	  if (set->map[i] == c)
	       return(0x80 + i);
     return(-1);
}


/*
 * What to show for a character that the locale doesn't have.  It's empty for
 * a mark that goes on the character before it, since that one says enough.
 */

static const char *
CHRascii(unsigned long c)
{
     if ((c >= 0x300 && c <= 0x36F) || (c >= 0x200B && c <= 0x200D) ||
	 (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xFE00 && c <= 0xFE0F) ||
	 (c >= 0xFE20 && c <= 0xFE2F))
	  return("");

     if (c == 0xA0 || (c >= 0x2000 && c <= 0x200A) || c == 0x202F ||
	 c == 0x205F || c == 0x3000)
	  return(" ");
     if ((c >= 0x2010 && c <= 0x2015) || c == 0x2212 || c == 0xAD)
	  return("-");
     if (c >= 0x2018 && c <= 0x201B)
	  return("'");
     if ((c >= 0x201C && c <= 0x201F) || c == 0xAB || c == 0xBB)
	  return("\"");

     /* Lines, corners, and blocks */
     if (c == 0x2500 || c == 0x2501 || c == 0x2550)
	  return("-");
     if (c == 0x2502 || c == 0x2503 || c == 0x2551)
	  return("|");
     if (c >= 0x250C && c <= 0x256C)
	  return("+");
     if (c >= 0x2580 && c <= 0x2593)
	  return("#");

     switch (c) {
     case 0x2026:
	  return("...");
     case 0x2022:
	  return("*");
     case 0xB7:
	  return(".");
     case 0xD7:
	  return("x");
     case 0x2039:
	  return("<");
     case 0x203A:
	  return(">");
     }
     return("?");
}


/*
 * Get the number of columns of c, which isn't ASCII, in a UTF-8 locale.
 * Returns -1 if we shouldn't send it to the terminal.
 */

static int
CHRcolumns(unsigned long c)
{
     /* Some terminals take these as the start of an escape sequence */
     if (c < 0xA0)
	  return(-1);

     /* These change the order of the text around them, which can make a title
	look like something else */
     if ((c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069))
	  return(-1);

#ifdef HAVE_WCWIDTH
     if (sizeof(wchar_t) < 4 && c > 0xFFFF)
	  return(-1);
     return(wcwidth((wchar_t) c));
#else
     return(-1);
#endif
}


boolean
CHRismark(unsigned long c)
{
     return(mode == CHR_UTF8 && c >= 0xA0 && c != CHRBAD &&
	    CHRcolumns(c) == 0);
}


size_t
CHRcharlen(const char *text)
{
     const char *cp = text, *next;

     if (*text == '\0')
	  return(0);
     if (mode != CHR_UTF8)
	  return(1);

     (void) CHRnext(&cp);
     for (next = cp; *cp != '\0' && CHRismark(CHRnext(&next)); )
	  cp = next;
     return((size_t) (cp - text));
}


/*
 * Put what we show for c in out, which needs room for MAXPUT bytes, and its
 * size in *len.  Returns the number of columns from the column col.
 *
 * *marks is the number of marks on the character before it, or -1 if there's
 * nothing there to put one on.
 */

static int
CHRput(unsigned long c, int col, int *marks, char *out, size_t *len)
{
     const char *ascii;
     int        width;

     if (c < 0x20 || c == 0x7F) {
	  *marks = -1;
	  out[0] = (char) c;
	  *len = 1;
	  if (c == '\t')
	       return(8 - col % 8);
	  if (c == '\b')
	       return(col > 0 ? -1 : 0);
	  out[0] = '^';
	  out[1] = (char) (c ^ 0x40);
	  *len = 2;
	  return(2);
     }

     if (c < 0x80) {
	  *marks = 0;
	  out[0] = (char) c;
	  *len = 1;
	  return(1);
     }

     /* A byte order mark, and marks that only matter for the order of text */
     if (c == 0xFEFF || c == 0x200E || c == 0x200F || c == 0x61C) {
	  *len = 0;
	  return(0);
     }
     if (c == 0x2028 || c == 0x2029)
	  c = ' ';
     if (c == CHRBAD)
	  c = REPLACEMENT;

     if (mode != CHR_UTF8) {
	  if (mode == CHR_8BIT && c >= 0xA0 && CHRtobyte(c, &localset) >= 0) {
	       *len = CHRencode(c, out);
	       return(1);
	  }
	  ascii = (c == ' ') ? " " : CHRascii(c);
	  *len = strlen(ascii);
	  memcpy(out, ascii, *len);
	  return((int) *len);
     }

     width = (c == ' ') ? 1 : CHRcolumns(c);
     if (width < 0) {
	  c = REPLACEMENT;
	  width = 1;
     }

     if (width == 0) {
	  if (*marks >= MAXMARKS) {
	       *len = 0;
	       return(0);
	  }
	  if (*marks < 0) {
	       /* Otherwise it would go on something that isn't ours */
	       *out = ' ';
	       *len = CHRencode(c, out + 1) + 1;
	       *marks = 1;
	       return(1);
	  }
	  (*marks)++;
     } else
	  *marks = 0;

     *len = CHRencode(c, out);
     return(width);
}


char *
CHRtodisplay(const char *text, const CHRset *set)
{
     char   *out;
     size_t len, size, pos = 0;
     int    col = 0, marks = -1;

     if (text == NULL)
	  text = "";
     if (mode == CHR_RAW)
	  return(STRdupl(text));

     len = strlen(text);
     if (set == NULL)
	  set = CHRtextset(text, len, TRUE);

     /* A byte turns into 3 at most.  That's for a byte that isn't valid. */
     size = len * 3 + MAXPUT;
     out  = (char *) STRalloc(NULL, size);

     while (*text != '\0') {
	  col += CHRput(CHRdecode(&text, set), col, &marks, out + pos, &len);
	  pos += len;
     }
     out[pos] = '\0';
     return(out);
}


/*
 * Convert text from a server to UTF-8 and leave everything in it, which isn't
 * safe to show.  A byte that isn't valid turns into U+FFFD.
 *
 * With a NULL set we have to guess.  The caller frees the result.
 */

char *
CHRtoutf8(const char *text, const CHRset *set)
{
     char          *out;
     size_t        len, pos = 0;
     unsigned long c;

     if (text == NULL)
	  text = "";
     if (mode == CHR_RAW)
	  return(STRdupl(text));

     len = strlen(text);
     if (set == NULL)
	  set = CHRtextset(text, len, TRUE);

     /* A byte turns into 3 at most */
     out = (char *) STRalloc(NULL, len * 3 + 1);
     while (*text != '\0') {
	  c = CHRdecode(&text, set);
	  pos += CHRencode(c == CHRBAD ? REPLACEMENT : c, out + pos);
     }
     out[pos] = '\0';
     return(out);
}


/*
 * Convert text in the character set of the locale.  Text that's for display
 * already comes out the same.
 */

char *
CHRlocaltodisplay(const char *text)
{
     if (text != NULL && mode == CHR_8BIT &&
	 !CHRisutf8(text, strlen(text), FALSE))
	  return(CHRtodisplay(text, &localset));
     return(CHRtodisplay(text, NULL));
}


char *
CHRtolocal(const char *display)
{
     char *out, *to;
     int  byte;

     if (display == NULL)
	  display = "";
     out = to = STRdupl(display);
     if (mode == CHR_RAW || mode == CHR_UTF8)
	  return(out);

     while (*display != '\0') {
	  byte = CHRtobyte(CHRnext(&display), &localset);
	  *to++ = (char) (byte < 0 ? '?' : byte);
     }
     *to = '\0';
     return(out);
}


char *
CHRtoserver(const char *local, const CHRset *set)
{
     const CHRset  *from = (mode == CHR_8BIT) ? &localset : CHRutf8;
     char          *out;
     size_t        pos = 0;
     unsigned long c;
     int           byte;

     if (local == NULL)
	  local = "";
     if (mode == CHR_RAW || (set == NULL && mode != CHR_8BIT))
	  return(STRdupl(local));
     if (set == NULL)
	  set = CHRutf8;

     out = (char *) STRalloc(NULL, strlen(local) * 3 + 1);
     while (*local != '\0') {
	  c = CHRdecode(&local, from);
	  if (c != CHRBAD && set->utf8) {
	       pos += CHRencode(c, out + pos);
	       continue;
	  }
	  byte = CHRtobyte(c, set);
	  if (byte < 0) {
	       free(out);
	       return(NULL);
	  }
	  out[pos++] = (char) byte;
     }
     out[pos] = '\0';
     return(out);
}


/*
 * Get the next character of text and its width.  Raw mode looks at bytes, and
 * those from 0x80 to 0x9F show as ~X.
 */

static int
CHRstep(const char **cp, const CHRset *set, int col, int *marks)
{
     char          out[MAXPUT];
     size_t        len;
     unsigned char byte = (unsigned char) **cp;

     if (mode == CHR_RAW && byte >= 0x80) {
	  (*cp)++;
	  return(byte < 0xA0 ? 2 : 1);
     }
     return(CHRput(CHRdecode(cp, set), col, marks, out, &len));
}


int
CHRwidth(const char *display)
{
     int width = 0, marks = -1;

     if (display != NULL)
	  while (*display != '\0')
	       width += CHRstep(&display, CHRutf8, width, &marks);
     return(width);
}


size_t
CHRfit(const char *text, const CHRset *set, int start, int columns, int *used)
{
     const char *cp, *next;
     int        width = 0, marks = -1, step;

     if (text == NULL)
	  text = "";
     if (set == NULL)
	  set = CHRtextset(text, strlen(text), TRUE);

     for (cp = next = text; *cp != '\0'; cp = next) {
	  step = CHRstep(&next, set, start + width, &marks);
	  if (columns <= 0 || width + step > columns)
	       break;
	  width += step;
     }

     if (used != NULL)
	  *used = width;
     return((size_t) (cp - text));
}


/*
 * Fold upper and lower case.  Letters in ASCII don't depend on the locale, so
 * that "I" matches "i" in Turkish.
 */

static unsigned long
CHRfold(unsigned long c)
{
     if (c < 0x80)
	  return((unsigned long) ASCIItolower((int) c));
     if (c == CHRBAD || c == 0xD7)
	  return(c);
     if (c >= 0xC0 && c <= 0xDE)
	  return(c + 0x20);
#ifdef HAVE_WCWIDTH
     if (mode == CHR_UTF8 && (sizeof(wchar_t) >= 4 || c <= 0xFFFF))
	  return((unsigned long) towlower((wint_t) c));
#endif
     return(c);
}


const char *
CHRcasestr(const char *text, const char *match, size_t *len)
{
     const char *cp, *mp, *start, *next;
     boolean    same;

     if (mode == CHR_RAW) {
	  *len = strlen(match);
	  return(strcasestr(text, match));
     }

     for (start = text; ; (void) CHRnext(&start)) {
	  cp   = start;
	  mp   = match;
	  same = TRUE;
	  while (same && *mp != '\0')
	       same = CHRfold(CHRnext(&cp)) == CHRfold(CHRnext(&mp));
	  if (same) {
	       /* The marks on the last character belong to it */
	       for (next = cp; cp != start && CHRismark(CHRnext(&next)); )
		    cp = next;
	       *len = (size_t) (cp - start);
	       return(start);
	  }
	  if (*start == '\0')
	       return(NULL);
     }
}
