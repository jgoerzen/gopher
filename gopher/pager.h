/* pager.h
 * Written by David Allen <s2mdalle@titan.vcu.edu>
 * Simple prototypes for functions in pager.c
 */

#ifndef PAGER_H
#define PAGER_H 1

/* The file that the pager shows */
typedef struct PagerText_struct PagerText;

void PagerHelp(CursesObj *cur);
void PagerInitGlobals(void);
void PagerTitles(CursesObj *cur, GopherObj *gs, long totalbytes);
int PagePosAlloc(void);
int PagePosRealloc(void);
void PagePosFree(void);
void PagerPercent(long bytes, long totalbytes);
void PagerParseSearchstring(void);
void PagerPrintLine(PagerText *text);
void PagerSeekPage(PagerText *text, int gotopage);
void PagerNextPage(CursesObj *cur, PagerText *text, long totalbytes);
boolean PagerSearch(PagerText *text, const char *search);
void PagerBuiltin(CursesObj *cur, GopherObj *gs);

#endif /* PAGER_H */
