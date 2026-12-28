/* pager.h
 * Written by David Allen <s2mdalle@titan.vcu.edu>
 * Simple prototypes for functions in pager.c
 */

#ifndef PAGER_H
#define PAGER_H 1

void PagerHelp(CursesObj *cur);
void PagerInitGlobals(void);
void PagerTitles(CursesObj *cur, GopherObj *gs, long totalbytes);
int PagePosAlloc(void);
int PagePosRealloc(void);
void PagePosFree(void);
void PagerPercent(long bytes, long totalbytes);
void PagerParseSearchstring(void);
void PagerPrintLine(char *inputline);
void PagerSeekPage(FILE *thefile, int gotopage, long *bytecount);
void PagerNextPage(CursesObj *cur, FILE *thefile, char *theline, 
                   long *bytecount, long totalbytes);
boolean PagerSearch(FILE *thefile, char *theline, long *bytecount,
                    char *search);
void PagerBuiltin(CursesObj *cur, GopherObj *gs);

#endif /* PAGER_H */
