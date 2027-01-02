/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.5 $
 * $Date: 2002/03/19 20:22:42 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/gopher/pager.c,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 92, 93, 94 by the Regents of the University of Minnesota
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: pager.c
 * neato pager..
 *********************************************************************
 * Revision History:
 * $Log: pager.c,v $
 * Revision 1.5  2002/03/19 20:22:42  jgoerzen
 * Logged regex changes.
 * Include STRstring.h and strcasestr proto.
 *
 * Revision 1.4  2002/02/12 21:20:14  jgoerzen
 * Made files using strcasecmp() include util.h
 *
 * Revision 1.3  2001/01/17 21:48:05  jgoerzen
 * Many fixes and tune-ups.  Now compiles cleanly with -Wall -Werror!
 *
 * Revision 1.2  2001/01/03 22:31:38  s2mdalle
 * Inclusion of new header file
 *
 * Revision 1.1.1.1  2000/08/19 00:28:56  jgoerzen
 * Import from UMN Gopher 2.3.1 after GPLization
 *
 * Revision 3.34  1995/11/03  21:18:22  lindner
 * ANSIfication
 *
 * Revision 3.33  1995/05/01  05:41:30  lindner
 * compatibility fixes
 *
 * Revision 3.32  1995/05/01  03:41:49  lindner
 * Fix return value
 *
 * Revision 3.31  1995/04/15  07:08:03  lindner
 * Fix
 *
 * Revision 3.30  1995/02/23  21:53:53  lindner
 * Correct cast..
 *
 * Revision 3.29  1995/01/03  19:53:25  lindner
 * Dynamic screen position code, long title fix from Allan L. Bazinet
 *
 * Revision 3.28  1994/12/03  01:52:19  lindner
 * Don't auto exit paging at the end of the file
 *
 * Revision 3.27  1994/10/21  04:41:08  lindner
 * Add ANSI attached printer code..
 *
 * Revision 3.26  1994/06/29  07:14:39  lindner
 * Check for A_CHARTEXT before trying to use it
 *
 * Revision 3.25  1994/06/29  05:13:55  lindner
 * Change to Stat.h
 *
 * Revision 3.24  1994/06/09  22:13:40  lindner
 * More language conversions
 *
 * Revision 3.23  1994/06/09  16:35:57  lindner
 * Fix typos
 *
 * Revision 3.22  1994/06/09  04:37:06  lindner
 * (F.Macrides) Fixed PagerNextPage() and PagerSearch() to not add extra
 * blank lines following lines that are exactly equal to the screen width
 * on VMS.  Added code to disallow 'm'ail if SecureMode or NoShellMode
 * and the NOMAIL symbol was defined on compilation.
 *
 * Revision 3.21  1994/06/03  06:12:19  lindner
 * Fix for redisplay after using help
 *
 * Revision 3.20  1994/05/19  14:08:05  lindner
 * use fast malloc on VMS VAXC
 *
 * Revision 3.19  1994/05/18  03:59:41  lindner
 * Change to FIOsystem() for VMS
 *
 * Revision 3.18  1994/05/17  05:48:06  lindner
 * Massive internationalization change
 *
 * Revision 3.17  1994/05/14  04:13:47  lindner
 * Internationalization...
 *
 *
 *********************************************************************/

/** Note, uses Global "Searchstring" **/

#include "gopher.h"
#include "CURcurses.h"
#include "STRstring.h"
#include "fileio.h"
#include "Malloc.h"
#include "pager.h"
#include "util.h"
#include <limits.h>

#ifdef VMS
#include <stat.h>
#else
#include <sys/stat.h>
#endif


#define PosIncrement 10      /* room for 10 screens per malloc */

/* Lines of text on a page.  There's always at least one, or the pager would
   never get to the end of the file. */
#define PAGELINES max(LINES - 4, 1)

/** Argv/argc for searched words, which are text for display.. **/
#define MAXWORDS 40
static char *words[MAXWORDS];
static int  wordcount = 0;

/** Optional search string, as the user typed it and for display **/
static char *slashstring = NULL;
static char *slashdisplay = NULL;

/* A page can start in the middle of a line of the file, so we need to remember
   the character set of that line along with the place.  It's NULL at the start
   of a line. */
typedef struct {
     long         bytecount;
     const CHRset *set;
} PagerPosition;

/** bytecount positions for each page..  (non-dynamic.. yet...) **/
/* static int  positions[4000]; */  /** Bad programmer **/
static PagerPosition *positions = NULL;  /* not-so-bad programmer */
static int  currentpage;
static int  pos_max;

/*
 * This is the beginning of a built in pager..  
 * it is very pretty..
 *
 */

void
PagerHelp(CursesObj *cur)
{
     static const char **helpmenu = NULL;

     if (helpmenu == NULL) {
	  helpmenu = (const char **) STRalloc(NULL, sizeof(char *) * 9);
	  helpmenu[0] = Gtxt("u, ^G, left : Return to menu",19);
	  helpmenu[1] = Gtxt("space, down : Move to the next page",20);
	  helpmenu[2] = Gtxt("b, up       : Move to the previous page",21);
	  helpmenu[3] = Gtxt("/           : Search for text",22);
	  helpmenu[4] = Gtxt("m           : mail current document",23);
	  helpmenu[5] = Gtxt("s           : save current document",24);
	  helpmenu[6] = Gtxt("p           : print current document",25);
	  helpmenu[7] = Gtxt("D           : download current document",26);
	  helpmenu[8] = NULL;
     }
     
     CURDialog(cur, Gtxt("Pager Help",18), helpmenu);
}

void
PagerInitGlobals(void)
{
     currentpage = 0;
     wordcount = 0;
     if (slashstring != NULL)
	  *slashstring = '\0';
     free(slashdisplay);
     slashdisplay = NULL;
}


void
PagerTitles(CursesObj *cur, GopherObj *gs, long totalbytes)
{
     int  i, fluff_len, room;
     long k_bytes, k;
     char *title;

     k_bytes = totalbytes/1024;

     /* Okay, first draw the top... ***/
     
     move(0,0);
     wboldout(stdscr);

     /* 11 = strlen("_(0k)_100%_"), plus the other digits of k_bytes */
     fluff_len = 11;
     for (k = k_bytes; k >= 10; k /= 10)
	  fluff_len++;
     room = max(COLS - fluff_len, 0);
     title = CHRtodisplay(GSgetTitle(gs), GSgetCharset(gs));
     CURadddots(stdscr, title, room);
     free(title);
     wboldend(stdscr);

     wprintw(stdscr, " (%ldk)", k_bytes);

     wmove(stdscr, 1,0);
     waddch(stdscr, CURgetBox_ul(cur));

     for (i=0; i<COLS-2; i++)
	  waddch(stdscr, CURgetBox_hline(cur));

     waddch(stdscr, CURgetBox_ur(cur));


     /*  And now the bottom **/

     wmove(stdscr, LINES-2, 0);
     waddch(stdscr, CURgetBox_ll(cur));
     for (i=0; i<COLS-2; i++)
	  waddch(stdscr, CURgetBox_hline(cur));
     waddch(stdscr, CURgetBox_lr(cur));

     /****/
     wmove(stdscr, LINES-1,0);
     CURbutton(cur, stdscr, Gtxt("PageDown: <SPACE>",115), FALSE);
     waddch(stdscr, ' ');
     CURbutton(cur, stdscr, Gtxt("Help: ?",96), FALSE);
     waddch(stdscr, ' ');
     CURbutton(cur, stdscr, Gtxt("Return to Menu: u",134), FALSE);
}

/* We look at up to this many bytes of a line to find its character set */
#define LOOKAHEAD 8192
#define DATASIZE  (LOOKAHEAD * 4)

/* The file that we show, and the last line for the screen that we read */
struct PagerText_struct {
     FILE          *file;
     PagerPosition pos;			/* What comes after the line */
     char          data[DATASIZE];	/* From the file, starting at pos */
     size_t        start, len;
     boolean       eof;
     const CHRset  *hostset;		/* For the server, or NULL */
     const CHRset  *set;		/* Character set of the line */
     char          line[LOOKAHEAD + 1];	/* The line, and what comes after it */
     size_t        linelen;		/* All of that */
     size_t        shown;		/* The part for this line */
};

int PagePosAlloc(void)
{
  size_t MallocSize;

  MallocSize = sizeof(PagerPosition) * PosIncrement;
  positions = (PagerPosition *) malloc(MallocSize);
  if (!positions)
    return(FALSE);
  else {
    pos_max = PosIncrement;
    return(TRUE);
  }
}


int PagePosRealloc(void)
{
  PagerPosition *temp = NULL;  /* in case realloc fails */
  size_t MallocSize;

  MallocSize = sizeof(PagerPosition) * ((size_t) pos_max + PosIncrement);
  temp = positions;
  positions = (PagerPosition *) realloc(positions, MallocSize);
  if(!positions) {
    positions = temp;
    return(FALSE);
  } else {
    pos_max += PosIncrement;
    return(TRUE);
  }
}


void PagePosFree(void)
{
  if(positions) free(positions);
  positions = NULL;
}


void
PagerPercent(long bytes, long totalbytes)
{
     int per = 0;

     if (totalbytes != 0)
	  per = (int) (100.0 * (double) bytes / (double) totalbytes);
     
     wmove(stdscr, 0, COLS-5);
     if (totalbytes != 0)
	  wprintw(stdscr, "%d%%", per);
     if (per < 100)
	  waddch(stdscr, ' ');
     if (per < 10)
	  waddch(stdscr, ' ');
}

/* What's between the search terms */
#define WORDSPACE " \t\r\n\v\f"

/*
 * Turn the search terms into a argv style thing..
 */

void
PagerParseSearchstring(void)
{
     char   *display, *cp, *theword;
     size_t numchars;

     wordcount = 0;

     if (Searchstring == NULL)
	  return;

     display = CHRlocaltodisplay(Searchstring);

     /* Don't use isspace(), since it can be TRUE for a part of a character */
     for (cp = display; wordcount < MAXWORDS; cp += numchars) {
	  /** Strip off spaces **/
	  cp += strspn(cp, WORDSPACE);
	  numchars = strcspn(cp, WORDSPACE);
	  if (numchars == 0)
	       break;

	  theword = (char *) STRalloc(NULL, numchars + 1);
	  memcpy(theword, cp, numchars);
	  theword[numchars] = '\0';

	  if (ASCIIcasecmp(theword, "and")==0 ||
	      ASCIIcasecmp(theword, "or")==0 ||
	      ASCIIcasecmp(theword, "not")==0)
	       free(theword);
	  else {
	       free(words[wordcount]);
	       words[wordcount++] = theword;
	  }
     }
     free(display);
}



/* Draw the first len bytes of text, and return the rest */
static char *
PagerAddpart(char *text, size_t len)
{
     char saved = text[len];

     text[len] = '\0';
     (void) CURaddtext(stdscr, text, -1);
     text[len] = saved;
     return(text + len);
}


/* Is this the start of a character in UTF-8, or the end of one? */
#define UTF8START(c) (((unsigned char) (c) & 0xC0) == 0xC0)
#define UTF8MORE(c)  (((unsigned char) (c) & 0xC0) == 0x80)

/* Leave out a character at the end if it might not be whole */
static size_t
PagerWhole(const char *data, size_t len)
{
     size_t cut = len;

     while (cut > 0 && len - cut < 3 && UTF8MORE(data[cut - 1]))
	  cut--;
     if (cut > 0 && UTF8START(data[cut - 1]))
	  return(cut - 1);
     return(len);
}


/*
 * Get the line for display.  With a search string, this has some of what comes
 * after the line too, since the match can go on in the next one.  Puts the
 * length of the line itself in *len.
 */

static char *
PagerDisplay(PagerText *text, const char *search, size_t *len)
{
     char   *display, *more, saved;
     size_t end = text->shown;

     saved = text->line[end];
     text->line[end] = '\0';
     display = CHRtodisplay(text->line, text->set);
     text->line[end] = saved;
     *len = strlen(display);

     if (search == NULL || end == text->linelen)
	  return(display);

     /* Upper and lower case can have different sizes, and there can be marks
	on the last character */
     end += min(text->linelen - end, strlen(search) * 4 + 16);
     if (end < text->linelen && text->set == CHRutf8)
	  end = max(PagerWhole(text->line, end), text->shown);
     saved = text->line[end];
     text->line[end] = '\0';
     more = CHRtodisplay(text->line, text->set);
     text->line[end] = saved;
     free(display);
     return(more);
}


void
PagerPrintLine(PagerText *text)
{
     int    i;
     char   *display, *start, *end;
     const char *cp, *lowword;
     size_t len, wlen;

     /** Just print it if no search terms **/
     if ((wordcount  == 0 && slashdisplay == NULL) ||
	 RCsearchBolding(GlobalRC) == FALSE) {
	  display = PagerDisplay(text, NULL, &len);
	  (void) CURaddtext(stdscr, display, -1);
	  free(display);
	  return;
     }

     display = start = PagerDisplay(text, slashdisplay, &len);
     end = display + len;

     /** Find the first word in the line **/

     while (start < end) {
	  lowword = end;
	  wlen = 0;

	  if (slashdisplay != NULL) {
	       cp = CHRcasestr(start, slashdisplay, &len);
	       if (cp != NULL && cp < lowword) {
		    lowword = cp;
		    wlen = len;
	       }
	  }

	  for (i=0; i< wordcount; i++) {
	       cp = CHRcasestr(start, words[i], &len);
	       if (cp != NULL && cp < lowword) {
		    lowword = cp;
		    wlen = len;
	       }
	  }

	  /** add non bolded stuff **/
	  start = PagerAddpart(start, (size_t) (lowword - start));

	  /*** Bolded stuff ***/
	  if (start < end) {
	       standout();
	       start = PagerAddpart(start, min(wlen, (size_t) (end - start)));
	       standend();
	  }
     }
     free(display);
}


void
PagerSeekPage(PagerText *text, int gotopage)
{
     if (gotopage < currentpage) {
	  fseek(text->file, positions[gotopage].bytecount, 0);
	  text->pos   = positions[gotopage];
	  text->start = text->len = 0;
	  text->eof   = FALSE;
	  currentpage = gotopage;
     }
}

#if !(defined(VMS) && defined(VMSRecords))

/* Make sure that we have LOOKAHEAD bytes, or the rest of the file */
static void
PagerFill(PagerText *text)
{
     size_t got;

     if (text->len >= LOOKAHEAD || text->eof)
	  return;

     memmove(text->data, text->data + text->start, text->len);
     text->start = 0;
     got = fread(text->data + text->len, 1, DATASIZE - text->len, text->file);
     if (got < DATASIZE - text->len)
	  text->eof = TRUE;
     text->len += got;
}
#endif


/*
 * Read the text for one line of the screen.  Returns FALSE at the end of the
 * file.
 */

static boolean
PagerReadLine(PagerText *text)
{
#if defined(VMS) && defined(VMSRecords)
     static boolean check_next_line = FALSE;
     boolean skip;

     do {
	  if (fgets(text->line, min(COLS + 1, LOOKAHEAD), text->file) == NULL)
	       return(FALSE);
	  text->pos.bytecount = ftell(text->file);
	  skip = check_next_line && strcmp(text->line, "\n") == 0;
	  check_next_line = FALSE;
     } while (skip);

     if (strlen(text->line) == COLS && text->line[COLS-1] != '\n')
	  check_next_line = TRUE;

     ZapCRLF(text->line);
     text->set = (text->hostset == NULL) ? CHRgetfallback() : text->hostset;
     text->linelen = text->shown = strlen(text->line);
#else
     const char *data, *end, *next;
     size_t     i, len, used;
     boolean    newline;

     PagerFill(text);
     if (text->len == 0)
	  return(FALSE);

     data    = text->data + text->start;
     len     = min(text->len, (size_t) LOOKAHEAD);
     end     = (const char *) memchr(data, '\n', len);
     newline = end != NULL;
     if (newline)
	  len = (size_t) (end - data);

     if (text->pos.set == NULL && text->hostset != NULL)
	  text->pos.set = text->hostset;
     if (text->pos.set == NULL)
	  text->pos.set = CHRtextset(data, len, newline ||
				     (text->eof && len == text->len));
     text->set = text->pos.set;

     /* Only copy what can be on a line, and a few words after that.  There's
	always something left of a longer line. */
     used = (size_t) COLS * 8 + 512;
     if (len > used || !newline) {
	  if (len > used)
	       newline = FALSE;
	  len = min(len, used);
	  if (text->set == CHRutf8 && !(text->eof && len == text->len))
	       len = PagerWhole(data, len);
     }

     for (i = 0; i < len; i++)
	  text->line[i] = (char) (data[i] == '\0' ? ' ' : data[i]);
     used = len;
     if (len > 0 && text->line[len - 1] == '\r' &&
	 (newline || (text->eof && len == text->len)))
	  len--;
     text->line[len] = '\0';
     text->linelen   = len;

     text->shown = CHRfit(text->line, text->set, 0, COLS, NULL);
     if (text->shown == 0 && len > 0) {
	  /* Not even one character fits */
	  next = text->line;
	  if (text->set == CHRutf8)
	       (void) CHRnext(&next);
	  else
	       next++;
	  text->shown = (size_t) (next - text->line);
     }

     if (text->shown < len)
	  used = text->shown;
     else if (newline) {
	  used++;
	  text->pos.set = NULL;
     }
     text->start += used;
     text->len   -= used;
     text->pos.bytecount += (long) used;
#endif
     return(TRUE);
}


void
PagerNextPage(CursesObj *cur, PagerText *text, long totalbytes)
{
     int i;

     /** Save current bytecount position **/
     positions[currentpage++] = text->pos;
     if(currentpage == pos_max)
       if(!PagePosRealloc()) {
	 CursesErrorMsg(Gtxt("Sorry, can't display this file",148));
	 return;
       }

     wmove(stdscr, 2, 0);

     /* Display a screen of text */
     for (i=0; i<PAGELINES; i++) {
	  if (!PagerReadLine(text))
	       break;

	  /** Bold the terms... **/

	  wmove(stdscr, i+2, 0);
	  wclrtoeol(stdscr);
	  PagerPrintLine(text);
     }
     while (i<PAGELINES) {
	  wmove(stdscr, i+2, 0);
	  wclrtoeol(stdscr);
	  i++;
     }

     /*** Display buttons ***/
     wmove(stdscr, LINES - 1, 0);
     wclrtoeol(stdscr);
     CURbutton(cur, stdscr, Gtxt("Help: ?",96), FALSE);
     waddstr(stdscr, "  ");
     CURbutton(cur, stdscr, Gtxt("Exit: u",86), FALSE);
     waddstr(stdscr, "  ");
     if (text->pos.bytecount != totalbytes) {
          CURbutton(cur, stdscr, Gtxt("PageDown: Space",116), FALSE);
          waddstr(stdscr, "  ");
     }
     if (currentpage > 1)
          CURbutton(cur, stdscr, Gtxt("PageUp: b",117), FALSE);
}

/* Does the text that the user searches for start in this line? */
static boolean
PagerMatch(PagerText *text, const char *search)
{
     size_t     end, len;
     char       *display = PagerDisplay(text, search, &end);
     const char *cp = CHRcasestr(display, search, &len);
     boolean    found = cp != NULL && cp < display + end;

     free(display);
     return(found);
}

/*
 * Seek to the page with the specific search term...
 */

boolean
PagerSearch(PagerText *text, const char *search)
{
     int i;
     boolean more = TRUE;
     
     do {
	  /** Save current bytecount position **/
	  positions[currentpage++] = text->pos;
	  if(currentpage == pos_max)
	    if(!PagePosRealloc()) {
	      CursesErrorMsg(Gtxt("Sorry, can't display this file",148));
	      return(FALSE);
	    }
	  for (i=0; i<PAGELINES; i++) {
	       more = PagerReadLine(text);
	       if (!more)
		    break;
	       
	       if (PagerMatch(text, search))
		    return(TRUE);
	  }
     } while (more);

     return(FALSE);
}

void
PagerBuiltin(CursesObj *cur, GopherObj *gs)
{
     int         ch;
     PagerText   *text;
     const char  *Dialogmess[3];
     char        command[RCCOMMANDSIZE];
     char        *newstring;
     boolean     done = FALSE;
     long        before;
     long        totalbytes = 0;
     int         savedpagenum;
     struct stat buf;
     char        *localfile = GSgetLocalFile(gs);

     if (localfile == NULL) {
	  CursesErrorMsg(Gtxt("Cannot Open requested file..",71));
	  return;
     }

     PagerInitGlobals();
     
     if(!PagePosAlloc()) {
       CursesErrorMsg(Gtxt("Sorry, can't display this file",148));
       return;
     }

     /*** Initialize an array for the screen ... ***/
     text = (PagerText *) STRalloc(NULL, sizeof(PagerText));
     memset(text, 0, sizeof(PagerText));
     text->hostset = HostCharset(gs);

     /* ftell() and fseek() can't go past a long. */
     if (stat(localfile, &buf) == 0)
	  totalbytes = buf.st_size > LONG_MAX ? LONG_MAX : (long) buf.st_size;
     
     PagerParseSearchstring();

     clear();
     PagerTitles(cur, gs, totalbytes);
     refresh();

     text->file = fopen(localfile, "r");

     if (text->file == NULL) {
	  CursesErrorMsg(Gtxt("Cannot Open requested file..",71));
	  free(text);
	  PagePosFree();
	  return;
     }

     PagerNextPage(cur, text, totalbytes);

     refresh();

     /* Get a keystroke */
     while (done==FALSE) {
	  PagerPercent(text->pos.bytecount, totalbytes);
	  refresh();

	  ch = CURgetch(cur);

	  switch (ch) {
#ifdef VMS
	  case '\032': /* ^Z */
#endif
	  case KEY_LEFT:
	  case 'u':
	  case 'q':
	  case '\007':
	       done = TRUE;
	       break;

          case '\006':
	  case '\n':
	  case ' ':
	  case KEY_DOWN:
	  case KEY_NPAGE:
	       if (text->pos.bytecount < totalbytes)
	            PagerNextPage(cur, text, totalbytes);
	       break;

          case '\002':
	  case KEY_UP:
	  case KEY_PPAGE:
	  case 'b':
	       if (currentpage > 1) {
		    PagerSeekPage(text, currentpage-2);
		    PagerNextPage(cur, text, totalbytes);
	       } 
               break;

          case '^':
               if (currentpage > 1) {
                    PagerSeekPage(text, 0);
                    PagerNextPage(cur, text, totalbytes);
               }
               break;

          case '$':
               /* Stop if the file got shorter */
               if (text->pos.bytecount < totalbytes)
                    do {
                         before = text->pos.bytecount;
                         PagerNextPage(cur, text, totalbytes);
                    } while (text->pos.bytecount < totalbytes &&
			     text->pos.bytecount > before);

               break;

          case '\037':
	  case KEY_HELP:
          case 'h':
	  case '?':
	       PagerHelp(cur);
	       touchwin(stdscr);
	       break;

	  case 'p':
	       if (SecureMode || NoShellMode) {
		    CursesErrorMsg(Gtxt("Sorry, you are not allowed to print files",161));
		    touchwin(stdscr);
		    break;
	       }

	       if (RCuseANSIprinter(GlobalRC) == TRUE) {
		    FILE *printit;
		    char *cp;
		    char printtmpstr[512];
		    
		    printit = fopen(localfile, "r");
		    if (printit == NULL) {
			 CursesErrorMsg(Gtxt("Cannot Open requested file..",71));
			 break;
		    }

		    
		    CURexit(CursesScreen);

		    printf("Now printing on ANSI attached printer\n");
		    printf("\033[5i");
		    while (1) {

			 cp = fgets(printtmpstr, sizeof(printtmpstr), printit);
			 if (cp == NULL)
			      break;
			
			 fputs(cp, stdout);
		    }
		    fclose(printit);

		    printf("\f\033[4i");

		    fputs(Gtxt("Press <RETURN> to continue",120), stdout);
		    getchar();
		    CURenter(CursesScreen);
		    touchwin(stdscr);

		    clearok(curscr, TRUE);
		    break;

	       }
	       if (!RCprintCommand(GlobalRC, GSgetLocalView(gs),
		   localfile, command, sizeof(command)) ||
		   !ASCIIncasecmp(command, "- none -", 8) || 
		   strlen(command) == 0) {
		    CursesErrorMsg(Gtxt("Sorry, no method to print this document",156));
		    touchwin(stdscr);
		    break;
	       }
	       Dialogmess[0] = Gtxt("The filename is:",174);
	       Dialogmess[1] = localfile;
	       Dialogmess[2] = NULL;

	       if (CURDialog(cur, Gtxt("Print current document",122), Dialogmess) != -1) {
		    if (FIOsystem(command))
			CursesErrorMsg(Gtxt("Encountered printing problem, sorry...",84));
	       }

	       touchwin(stdscr);
	       clearok(curscr, TRUE);

	       break;

	  case 's':
	       if (!(SecureMode || NoShellMode))
		    Save_file(gs, NULL, GSgetLocalView(gs));
	       else
		    CursesErrorMsg(Gtxt("Sorry, you are not allowed to save files",162));

	       touchwin(stdscr);
	       break;

	  case 'D':
	       Download_file(gs);
	       wclear(stdscr);
	       PagerTitles(cur, gs, totalbytes);
	       PagerSeekPage(text, currentpage-1);
	       PagerNextPage(cur, text, totalbytes);

	       break;

	  case 'm':
#ifdef NOMAIL
	       if (SecureMode || NoShellMode) {
		    CursesErrorMsg(
			 Gtxt("Sorry, you are not allowed to do this", 164));
		    touchwin(stdscr);
		    break;
	       }
#endif


	       GSmail(gs);
	       wclear(stdscr);
	       PagerTitles(cur, gs, totalbytes);
	       PagerSeekPage(text, currentpage-1);
	       PagerNextPage(cur, text, totalbytes);
	       break;

	  case '/':
	       /** Search ... ***/
	       newstring = CURinputline(slashstring);
	       if (newstring == NULL) {
		    CursesErrorMsg("Out of memory");
		    break;
	       }
	       free(slashstring);
	       slashstring = newstring;
	       free(slashdisplay);
	       slashdisplay = NULL;

	       if ((CURGetOneOption(CursesScreen, "",
				   Gtxt("Search text for:",141), 
				    slashstring) < 0) ||
				   (slashstring[0] == '\0')) {
		    touchwin(stdscr);
		    break;
	       }
	       G_FALLTHROUGH;
	  case 'n':
	       /** Next occurrence, and fall through from above.. **/
	       if (slashstring == NULL || slashstring[0] == '\0') {
		    CursesErrorMsg(Gtxt("Use '/' to define search a first...",178));
		    touchwin(stdscr);
                    break;
	       }

	       if (slashdisplay == NULL)
		    slashdisplay = CHRlocaltodisplay(slashstring);

	       savedpagenum = currentpage;

	       if (ch == '/')
		    PagerSeekPage(text, currentpage-1);

	       if (!PagerSearch(text, slashdisplay)) {
		    CursesErrorMsg(Gtxt("Couldn't find text",82));
		    touchwin(stdscr);
		    PagerSeekPage(text, savedpagenum-1);
		    PagerNextPage(cur, text, totalbytes);
		    touchwin(stdscr);
		    break;
	       }

	       /* We found it... */
	       PagerSeekPage(text, currentpage-1);
	       PagerNextPage(cur, text, totalbytes);
	       touchwin(stdscr);
	       break;

#ifdef KEY_RESIZE
	  case KEY_RESIZE:
	       /* Show the text from the same place in the file */
	       wclear(stdscr);
	       PagerTitles(cur, gs, totalbytes);
	       PagerSeekPage(text, currentpage-1);
	       PagerNextPage(cur, text, totalbytes);
	       break;
#endif

	  default:
	       CURBeep(cur);
	       break;
	  }
	  
     }


     /*** Clean up.. ***/

     fclose(text->file);
     free(text);
     PagePosFree();
}


