/*
 * BUFcopy.h
 * Functions that write strings to fixed size buffers.
 */

#ifndef BUFCOPY_H
#define BUFCOPY_H

#include <sys/types.h>
#include "boolean.h"

/*
 * These take the buffer dest and its full size in bytes.  They always
 * terminate dest, unless size is 0, and never write past the end of it.
 *
 * They return TRUE if the result fits.  If it doesn't, they cut it and return
 * FALSE, so check that before using dest as a command, a file name, an
 * address, a request to a server, or a saved setting.
 */

/* Copy src to dest.  src can be NULL, which is the same as an empty string,
   and it can be a part of dest. */
boolean BUFcopy(char *dest, size_t size, const char *src);

/* Add src to the end of dest.  src can be NULL.  If dest has no terminator it
   gets cut, and we return FALSE. */
boolean BUFcat(char *dest, size_t size, const char *src);

/* Works like snprintf().  The arguments can't be a part of dest. */
#ifdef __GNUC__
__attribute__((format(printf, 3, 4)))
#endif
boolean BUFprintf(char *dest, size_t size, const char *fmt, ...);

#endif /* BUFCOPY_H */
