/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.5 $
 * $Date: 2002/02/12 21:24:21 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/object/util.h,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 1992 by the Regents of the University of Minnesota
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: util.h
 * Header file for routines in util.c
 *********************************************************************
 * Revision History:
 * $Log: util.h,v $
 * Revision 1.5  2002/02/12 21:24:21  jgoerzen
 * Removed __USE_GNU -- it conflicted
 *
 * Revision 1.4  2002/02/12 21:22:56  jgoerzen
 * Added __USE_GNU def
 *
 * Revision 1.3  2002/02/12 21:20:14  jgoerzen
 * Made files using strcasecmp() include util.h
 *
 * Revision 1.2  2002/01/28 03:38:58  jgoerzen
 * Patches for FreeBSD:
 *  * Test in configure for stdlib.h
 *  * Include stdlib.h if it's available in Malloc.h
 *  * Don't include malloc.h if it's missing in Malloc.h
 *  * Don't include strcasestr if it's present in util.c and util.h
 *
 * Revision 1.1.1.1  2000/08/19 00:28:56  jgoerzen
 * Import from UMN Gopher 2.3.1 after GPLization
 *
 * Revision 3.5  1995/09/25  22:07:26  lindner
 * Ansification
 *
 * Revision 3.4  1995/04/15  07:07:40  lindner
 * Add ControlC handling feature...
 *
 * Revision 3.3  1994/01/21  04:20:40  lindner
 * Better forward prototypes
 *
 * Revision 3.2  1993/03/18  22:28:46  lindner
 * Updated protos
 *
 * Revision 3.1.1.1  1993/02/11  18:03:06  lindner
 * Gopher+1.2beta release
 *
 * Revision 2.1  1992/12/21  19:43:15  lindner
 * Added prototype for skip_whitespace
 *
 * Revision 1.1  1992/12/10  23:27:52  lindner
 * gopher 1.1 release
 *
 *
 *********************************************************************/

#ifndef __GOPHER_UTIL_H__
#define __GOPHER_UTIL_H__

#include <string.h>
#include "config.h"
#include "boolean.h"

/*
 * Definitions of stuff in util.c
 */
int    readn(int fd, char *ptr, int nbytes);
int    writen(int fd, const char *ptr, int nbytes);
int    writestring(int, const char*);
int    readrecvbuf(int sockfd, char *buf, int len);
int    readline(int fd, char *ptr, int maxlen);
int    readtoken(int fd, char *ptr, int maxlen, char zechar);
int    readtext(int fd, char *ptr, int maxlen, boolean *eol);
int    sreadword(char *input, char *output, int maxlen);
void   readreset(void);
void   ZapCRLF(char * );
void   Fromhexstr(char * , char *);
void   Tohexstr(const char *input, char *output);
#ifndef HAVE_STRCASESTR
char   *strcasestr(char *inputline, char *match);
#endif
char   *skip_whitespace(char *);

/* Like tolower() and strcasecmp(), but only for ASCII.  In a Turkish locale
   the others don't match "I" and "i", so use these for anything that isn't
   text from a user. */
int    ASCIItolower(int c);
int    ASCIIcasecmp(const char *a, const char *b);
int    ASCIIncasecmp(const char *a, const char *b, size_t len);

/*
 * Mark a case that's meant to fall through, for compilers that warn about it
 */
#if defined(__has_attribute)
#  if __has_attribute(fallthrough)
#    define G_FALLTHROUGH __attribute__((fallthrough))
#  endif
#endif
#ifndef G_FALLTHROUGH
#  define G_FALLTHROUGH do { } while (0)
#endif

/* 
 * Interrupt stuff
 */
#include "compatible.h"
#include <setjmp.h>
#include <signal.h>

/*
 * Like setjmp() and longjmp(), but these restore the signal mask too, or else
 * SIGINT would stay blocked after we jump out of controlcJmp().
 */
#ifdef VMS
typedef jmp_buf CtrlcJmpbuf;
#define CTRLCsetjmp(env)     setjmp(env)
#define CTRLClongjmp(env, n) longjmp(env, n)
#else
typedef sigjmp_buf CtrlcJmpbuf;
#define CTRLCsetjmp(env)     sigsetjmp(env, 1)
#define CTRLClongjmp(env, n) siglongjmp(env, n)
#endif

/*
 * While controlcJmp() is the SIGINT handler, Jmpenv has to belong to a
 * function that hasn't returned yet.  So call CTRLCsetjmp(Jmpenv) before
 * installing it, and reprimeControlc() before returning.
 */
extern volatile sig_atomic_t ControlCpressed;
extern CtrlcJmpbuf Jmpenv;

void	controlc(int sig);
NORETURN void controlcJmp(int sig);
int     interruptable_read(int fd, char *ptr, int nbytes);

void	reprimeControlc(void);

#endif /* __GOPHER_UTIL_H__ */
