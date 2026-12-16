/* download.h
 * Written by David Allen <s2mdalle@titan.vcu.edu>
 * Simple prototypes for functions in download.c
 */

#ifndef DOWNLOAD_H
#define DOWNLOAD_H 1

#include "ourutils.h"

void Download_file(GopherObj *gs);
void BuiltinDownload(char *dirname);

#endif /* DOWNLOAD_H */
