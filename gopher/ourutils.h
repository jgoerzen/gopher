/* ourutils.h
 * Written by David Allen <s2mdalle@titan.vcu.edu>
 * Simple prototypes for functions in ourutils.c
 */

#ifndef OURUTILS_H
#define OURUTILS_H 1

#include "CURcurses.h"
#include "upload.h"
#include "pager.h"

#include "download.h"

void UNIXfile(char *fname);
char *LocalName(const char *text, const CHRset *set);
const CHRset *HostCharset(GopherObj *gs);
const char *DisplayedTitle(GopherObj *gs);
char *ServerText(const char *typed, GopherObj *gs);
void VMSfile(char *fname);
int outchar(int c);
int twirl(void);
void GSmail(GopherObj *gs);
const char *Choose_View(GopherObj *gs);
Requestitem *REQitemnew(void);
void REQitemdestroy(Requestitem *req);
char **AskBlock(GopherObj *gs);
void Save_file(GopherObj *gs, char *saveto, const char *view);
void Save_list(GopherDirObj *gd);
void GSdisplay(GopherObj *gs);
boolean CutAmpersand(char *command);
int     GSopenfile(GopherObj *gs, const char *view);
boolean GSreceive(GopherObj *gs, int sockfd, FILE *f, const char *view,
                  int (*twirlfn)(void));
boolean GStoFile(GopherObj *gs, FILE *f, const char *view, 
                 int (*twirlfn)(void));
void GSprompter(GopherObj *gs, const char *view, char *command);
void CursesMsg(const char *Message, const char *title);
void CursesErrorMsg(const char *Message);
int logrequest(const char *msg, GopherObj *gs);
void Gplus_Error(int sockfd);

#endif /* OURUTILS_H */
