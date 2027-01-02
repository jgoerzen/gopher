/*
 * CHRset.h
 * Character sets: converting text so that we can show it, and back.
 *
 * Text from a server stays as it is, and we convert a copy to show it.  Text
 * for display is UTF-8 in every locale, but only has characters that the
 * terminal can show.  The functions in CURcurses.c turn it into the character
 * set of the locale.
 *
 * Until CHRinit() is called, or in a build without UTF-8 support, we're in
 * raw mode, where all of this leaves the bytes alone.
 */

#ifndef CHRSET_H
#define CHRSET_H

#include <sys/types.h>
#include "boolean.h"

enum CHRmodes {
     CHR_RAW,		/* We know nothing about the locale */
     CHR_ASCII,		/* The C locale, or one that we can't use */
     CHR_8BIT,		/* One byte for each character */
     CHR_UTF8
};
typedef enum CHRmodes CHRmode;

/* A character set.  Use CHRlookup() to get one. */
typedef struct CHRset_struct CHRset;

/* The set for text that has to be UTF-8 */
extern const CHRset *const CHRutf8;

/* Set the character set of the locale, such as from nl_langinfo(CODESET).
   NULL is for raw mode.  widecurses tells us if curses can show UTF-8. */
void CHRinit(const char *codeset, boolean widecurses);
CHRmode CHRgetmode(void);

/* Find a character set by its name.  Returns NULL if we don't support it. */
const CHRset *CHRlookup(const char *name);
const char *CHRname(const CHRset *set);

/* The set for text from a server that isn't valid UTF-8.  It's ISO-8859-1
   until someone changes it. */
void CHRsetfallback(const CHRset *set);
const CHRset *CHRgetfallback(void);

/* The set for text that the user types */
const CHRset *CHRlocalset(void);

/* Decode the character at *cp and go past it.  Returns 0 at the end of the
   string, and CHRBAD after going past one byte that isn't valid UTF-8. */
#define CHRBAD 0xFFFFFFFFUL
unsigned long CHRnext(const char **cp);

/* Write the character c, which takes up to 4 bytes, and return its size */
size_t CHRencode(unsigned long c, char *out);

/* Is this a mark that goes on the character before it? */
boolean CHRismark(unsigned long c);

/* Get the size of the first character of text from the user, with its marks.
   It's 0 at the end. */
size_t CHRcharlen(const char *text);

/* Is this valid UTF-8?  If cut is TRUE, it can end inside a character. */
boolean CHRisutf8(const char *text, size_t len, boolean cut);

/*
 * Find the set of text from a server, which is UTF-8 if the text is valid, and
 * the fallback otherwise.  If whole is FALSE, this is only the first part of
 * it.  A cut character at the end doesn't matter if there are others.
 */
const CHRset *CHRtextset(const char *text, size_t len, boolean whole);

/*
 * These convert a string.  The caller frees the result.  NULL is the same as
 * an empty string.
 *
 * In CHRtodisplay(), a NULL set means the one from CHRtextset().
 */
char *CHRtodisplay(const char *text, const CHRset *set);
char *CHRlocaltodisplay(const char *text);
char *CHRtoutf8(const char *text, const CHRset *set);
char *CHRtolocal(const char *display);

/* Convert what the user typed to set, or to UTF-8 if set is NULL.  Returns
   NULL if set doesn't have one of the characters. */
char *CHRtoserver(const char *local, const CHRset *set);

/* Count the columns of text that's for display and starts at column 0 */
int CHRwidth(const char *display);

/*
 * Count the bytes of text in set that fit in columns from the column start,
 * without cutting a character.  Puts the number of columns they take in *used
 * if used isn't NULL.
 */
size_t CHRfit(const char *text, const CHRset *set, int start, int columns,
	      int *used);

/* Find match in text regardless of case, and put the length of what it found
   in *len.  Both are text for display. */
const char *CHRcasestr(const char *text, const char *match, size_t *len);

#endif /* CHRSET_H */
