#ifndef DEBUG_H
#define DEBUG_H

#include "boolean.h"

extern boolean DEBUG;

/* Like fprintf() to stderr */
#ifdef __GNUC__
__attribute__((format(printf, 1, 2)))
#endif
void Debugf(const char *fmt, ...);

#ifdef DEBUGGING
#  include <stdio.h>
#  define Debug(str,val) if (DEBUG) { fprintf(stderr,str,val); }
#  define Debugmsg(str)  if (DEBUG) { fprintf(stderr,str); }
#  define DebugGSplusPrint(gop,str) if (DEBUG) { GSplusPrint(gop,str); }

#else 

#  define Debug(str,val)
#  define Debugmsg(str)
#  define DebugGSplusPrint(gop,str)

#endif

#endif /* DEBUG_H */
