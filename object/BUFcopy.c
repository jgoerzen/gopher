/*
 * BUFcopy.c
 * Functions that write strings to fixed size buffers.
 */

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "BUFcopy.h"

boolean
BUFcopy(char *dest, size_t size, const char *src)
{
     size_t len;

     if (size == 0)
	  return(FALSE);

     if (src == NULL)
	  src = "";

     len = strlen(src);
     if (len < size) {
	  memmove(dest, src, len + 1);
	  return(TRUE);
     }

     memmove(dest, src, size - 1);
     dest[size - 1] = '\0';
     return(FALSE);
}


boolean
BUFcat(char *dest, size_t size, const char *src)
{
     size_t len;

     if (size == 0)
	  return(FALSE);

     for (len = 0; len < size && dest[len] != '\0'; len++)
	  ;

     if (len == size) {
	  dest[size - 1] = '\0';
	  return(FALSE);
     }

     return(BUFcopy(dest + len, size - len, src));
}


boolean
BUFprintf(char *dest, size_t size, const char *fmt, ...)
{
     va_list args;
     int len;

     if (size == 0)
	  return(FALSE);

     /* If vsnprintf() fails it might not touch dest. */
     *dest = '\0';

     va_start(args, fmt);
     len = vsnprintf(dest, size, fmt, args);
     va_end(args);

     /* Before C99, vsnprintf() could return -1 if the result didn't fit, and
	leave off the terminator. */
     dest[size - 1] = '\0';

     return(len >= 0 && (size_t) len < size);
}
