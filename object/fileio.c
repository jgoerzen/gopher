/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.2 $
 * $Date: 2000/12/20 01:19:20 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/object/fileio.c,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 92, 93, 94 by the Regents of the University of Minnesota
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: fileio.c
 * Socket/file input output routines.
 *********************************************************************
 * Revision History:
 * $Log: fileio.c,v $
 * Revision 1.2  2000/12/20 01:19:20  jgoerzen
 * Added patches from David Allen <s2mdalle@titan.vcu.edu>
 *
 * Revision 1.1.1.1  2000/08/19 00:28:56  jgoerzen
 * Import from UMN Gopher 2.3.1 after GPLization
 *
 * Revision 3.41  1996/01/04  18:25:12  lindner
 * Updates for autoconf
 *
 * Revision 3.40  1995/11/03  18:01:28  lindner
 * Fix for waitpid stuff
 *
 * Revision 3.39  1995/09/25  22:07:23  lindner
 * Ansification
 *
 * Revision 3.38  1995/06/12  15:32:41  lindner
 * Close correct file descriptor
 *
 * Revision 3.37  1995/06/08  05:17:54  lindner
 * From Fote: Deal with UCX's funny EPIPE return value on EOF
 * immediately after each socket_read().
 *
 * Ensure that file is closed on fstat() error in FIOopenUFS()
 *
 * Revision 3.36  1995/04/15  06:53:39  lindner
 * Different way of returning errors
 *
 * Revision 3.35  1995/03/09  05:28:19  lindner
 * Insure files get closed in FIO routines
 *
 * Revision 3.34  1995/02/27  17:45:52  lindner
 * Fix for sco
 *
 * Revision 3.33  1995/01/02  21:09:46  lindner
 * Fix for UCX menu ordering
 *
 * Revision 3.32  1994/12/20  17:09:46  lindner
 * Fix for binary file retrievals
 *
 * Revision 3.31  1994/12/03  02:14:13  lindner
 * Correct fix for waitpid() code
 *
 * Revision 3.30  1994/12/02  00:37:05  lindner
 * Fix for mail and misc process execution
 *
 * Revision 3.29  1994/12/01  00:30:13  lindner
 * Remove EINTR wait for FIOwaitpid.. sigh..
 *
 * Revision 3.28  1994/11/29  06:30:04  lindner
 * Make waitpid keep going after an interrupted system call
 *
 * Revision 3.27  1994/11/29  04:59:38  lindner
 * Fix for broken shell scripts with Shell Index type
 *
 * Revision 3.26  1994/10/21  02:42:47  lindner
 * fix for 0 length files
 *
 * Revision 3.25  1994/10/19  03:33:57  lindner
 * Fix nasty bug, combine more code...
 *
 * Revision 3.24  1994/10/13  05:26:16  lindner
 * Compiler complaint fixes
 *
 * Revision 3.23  1994/09/29  19:54:57  lindner
 * Routines to use memory mapped I/O
 *
 * Revision 3.22  1994/07/21  22:19:37  lindner
 * Add filename new and change debug msg
 *
 * Revision 3.21  1994/06/29  06:43:04  lindner
 * Remove VMS message about reversed values, initialize filename
 *
 * Revision 3.20  1994/05/25  20:57:20  lindner
 * Fix for piped play commands
 *
 * Revision 3.19  1994/04/25  03:44:42  lindner
 * Don't block empty FIOsystem() command on VMS.  That's what's used for
 * the '!' or '$' commands, and they've already be checked for permission
 * in Gopher.c.
 *
 * Reversed DCLsystem() return values in CURCurses.c, and eliminated the
 * reversing kludge in FIOsystem().
 *
 * Fixed break of open() for Alpha.  (all From F.Macrides)
 *
 * Revision 3.18  1994/04/25  03:37:00  lindner
 * Modifications for Debug() and mismatched NULL arguments, added Debugmsg
 *
 * Revision 3.17  1994/04/25  02:18:46  lindner
 * Fix for gcc-Wall
 *
 * Revision 3.16  1994/04/14  18:14:49  lindner
 * Fix for closing null files
 *
 * Revision 3.15  1994/04/14  15:44:55  lindner
 * Remove duplicate variable
 *
 * Revision 3.14  1994/04/08  21:07:34  lindner
 * Put back a variable
 *
 * Revision 3.13  1994/04/08  20:05:57  lindner
 * gcc -Wall fixes
 *
 * Revision 3.12  1994/04/08  19:15:47  lindner
 * Fix for old union wait stuff
 *
 * Revision 3.11  1994/04/07  22:51:24  lindner
 * Fix for typecast
 *
 * Revision 3.10  1994/04/01  04:43:31  lindner
 * Fixes for memory leak in argv, and exit status
 *
 * Revision 3.9  1994/03/30  21:37:48  lindner
 * Fix for AIX that doesn't #define unix..
 *
 * Revision 3.8  1994/03/11  00:10:52  lindner
 * Fix for FIOopenUFS()
 *
 * Revision 3.7  1994/03/09  16:57:56  lindner
 * Fix for other vms system() call
 *
 * Revision 3.6  1994/03/09  02:11:49  lindner
 * Use DCLsystem for VMS
 *
 * Revision 3.5  1994/03/08  17:23:17  lindner
 * Fix for return vals
 *
 * Revision 3.4  1994/03/08  06:17:15  lindner
 * Nuke compiler warnings
 *
 * Revision 3.3  1994/03/08  03:22:39  lindner
 * Additions for process management
 *
 * Revision 3.2  1994/03/04  17:43:36  lindner
 * Fix for weird error
 *
 * Revision 3.1  1994/02/20  16:20:48  lindner
 * New object based versions of buffered io routines
 *
 *
 *********************************************************************/

#include "fileio.h"
#include "Malloc.h"

#include <errno.h>
#include <limits.h>
#include "util.h"
#include "Debug.h"
#include "Wait.h"
#include "String.h"
#include "Stdlib.h"
#include "compatible.h"

#ifdef VMS
#  include <stat.h>
#else
#  include <sys/stat.h>
#endif

#ifdef MMAP_IO
#  include <sys/mman.h>
#  ifndef MAP_FILE
#    define MAP_FILE 0
#  endif
#endif

static char **  FIOgetargv(const char *cmd);


/*
 * Cache of used fios 
 */

static FileIO* FIOusedfios[FIOMAXOFILES];
static int  FIOnumusedfios = -1;

/*
 * Pop a recently used item.
 */

static FileIO *FIOpopUsedfio(void)
{
     if (FIOnumusedfios > 0) {
	  return(FIOusedfios[--FIOnumusedfios]);
     } else
	  return(NULL);
}

/*
 * Push an item on our recently used stack.
 */
 
static boolean FIOpushUsedfio(FileIO *oldfio)
{
     if (FIOnumusedfios < FIOMAXOFILES) {
	  FIOusedfios[FIOnumusedfios++] = oldfio;
	  return(0);
     } else
	  return(-1);
}

static FileIO *
FIOnew(void)
{
     FileIO *temp;

     if (FIOnumusedfios == -1) {
	  int i;
	  /* Initialize the usedfios struct the first time through */
	  for (i=0; i < FIOMAXOFILES; i++) {
	       FIOusedfios[i] = NULL;
	  }
	  FIOnumusedfios=0;
     }
     
     temp = FIOpopUsedfio();
     if (temp == NULL) {
	  temp = (FileIO *) STRalloc(NULL, sizeof(FileIO));
	  temp->filename = STRnew();
     } else {
	  STRinit(temp->filename);
     }

     
     temp->issocket = -1;
     temp->pid = -1;
     temp->fd = (pid_t) -1;
     temp->buf = NULL;

     temp->bufindex = -1;
     temp->bufdatasize = -1;


     return(temp);
}


/*
 * Should only be called by FIOclose* functions really..
 */

void
FIOdestroy(FileIO *fio)
{
     /* FIOclose() unmaps a mapped file and sets buf to NULL first. */
     free(fio->buf);
     fio->buf = NULL;
     if (FIOpushUsedfio(fio)) {
	  /** No space in cache. **/
	  STRdestroy(fio->filename);
	  free(fio);
     }
}

/*
 * Create a temporary file in dir with a name that starts with "gopher-" (or
 * "gopher" when using tempnam()), and open it for writing.  The name goes in
 * *name, and the caller frees it.  Returns NULL and sets *name to NULL if
 * that fails, with the reason in errno.
 *
 * On Unix, only the owner can read the file.  If we have to use tempnam()
 * instead of mkstemp(), it might pick another directory or shorten the
 * "gopher".
 */

FILE *
FIOmktemp(const char *dir, char **name)
{
     FILE   *f;
     char   *fname;
#ifndef VMS
     int    fd, err;
#ifdef HAVE_MKSTEMP
     size_t len = strlen(dir) + sizeof("/gopher-XXXXXX");
#endif
#endif

     *name = NULL;
#ifdef VMS
     if ((fname = tempnam(dir, "gopher")) == NULL)
	  return(NULL);
     if ((f = fopen(fname, "w")) == NULL) {
	  free(fname);
	  return(NULL);
     }
#else /* !VMS */
#ifdef HAVE_MKSTEMP
     fname = STRalloc(NULL, len);
     err = snprintf(fname, len, "%s/gopher-XXXXXX", dir);
     if (err < 0 || (size_t) err >= len) {
	  free(fname);
	  errno = ENAMETOOLONG;
	  return(NULL);
     }
     fd = mkstemp(fname);
#else /* !HAVE_MKSTEMP */
     if ((fname = tempnam(dir, "gopher")) == NULL)
	  return(NULL);
     fd = open(fname, O_WRONLY|O_CREAT|O_EXCL, 0600);
#endif /* HAVE_MKSTEMP */
     if (fd < 0) {
	  err = errno;
	  free(fname);
	  errno = err;
	  return(NULL);
     }
     if ((f = fdopen(fd, "w")) == NULL) {
	  err = errno;
	  close(fd);
	  unlink(fname);
	  free(fname);
	  errno = err;
	  return(NULL);
     }
#endif /* VMS */
     *name = fname;
     return(f);
}

/*
 * Open a file, initialize data structures.
 */

FileIO *
FIOopenUFS(const char *fname, int flags, int mode)
{
     int    fd;
     FileIO *fio;
     struct stat buf;

     if (fname == NULL)
	  return(NULL);

     /* Okay, try and open up the file */
     fd = open(fname, flags, mode );
     
     if (fd < 0)
	  return(NULL); /* Couldn't open file */

     if (fstat(fd, &buf)) { 
          close(fd);
	  return(NULL); /* Couldn't open anything */
     }

     fio = FIOnew();
     
     FIOsetSocket(fio, FALSE);
     FIOsetFilename(fio, fname);
     FIOsetfd(fio,fd);
     
     return(fio);
}


/*
 * Start FIO routines on an already open file descriptor
 */

FileIO*
FIOopenfd(int fd, boolean issocket)
{
     FileIO *fio;

     fio = FIOnew();

     FIOsetfd(fio, fd);
     FIOsetSocket(fio, issocket);
     return(fio);
}

/*
 * Run prog with the arguments args.  If rw is "r" we can read its standard
 * output, and if it's "w" we can write to its standard input.  If rw is NULL
 * or "", the FileIO is only good for FIOclose().
 *
 * Returns NULL if prog is NULL, or if we can't create the pipe or the
 * process.
 */
FileIO*
FIOopenProcess(const char *prog, char **args, const char *rw)
{
     int    pfd[2];
     int    pid;
     int    spare;
     FileIO *fio;

     if (prog == NULL) 
	  return(NULL);

     fio = FIOnew();

     /*** Arghh!!  pipe doesn't work right when all fds are closed! */
     spare = dup(0);

     if (pipe(pfd) < 0) {
	  if (spare >= 0)
	       (void) close(spare);
	  FIOdestroy(fio);
	  return(NULL);
     }


     switch (pid = vfork()) {
     case -1:			/* Error */
	  (void) close(pfd[0]);
	  (void) close(pfd[1]);
	  if (spare >= 0)
	       (void) close(spare);
	  FIOdestroy(fio);
	  return(NULL);
     case 0:			/* Child */
	  if (rw == NULL || *rw == '\0') {
	       /** mimic system(), don't do anything **/
	       (void) close(pfd[0]);
	       (void) close(pfd[1]);
	  }
	  else if (*rw == 'r') {
	       if (pfd[1] != 1) {
		    dup2(pfd[1], 1);
		    (void) close(pfd[1]);
	       }
		    
	       (void) close(pfd[0]);
	  } else {
	       if (pfd[0] != 0) {
		    dup2(pfd[0], 0);
		    (void) close(pfd[0]);
	       }
	       (void) close(pfd[1]);
	  }
#ifdef VMS
	  execv(prog, args);
#else
	  /** Unix **/

	  if (*prog == '/')
	       execv(prog, args);
	  else
	       execvp(prog, args); /* search the path for the command */
#endif

	  _exit(1);
     }

     /* parent.. */
     if (spare >= 0)
	  (void) close(spare);

     if (rw == NULL || *rw == '\0') {
	  /** Don't do anything, mimic system() **/
	  FIOsetfd(fio, -1);
	  (void) close(pfd[0]);
	  (void) close(pfd[1]);
     } else if (*rw == 'r') {
	  FIOsetfd(fio, pfd[0]);
	  (void) close(pfd[1]);
     } else {
	  FIOsetfd(fio, pfd[1]);
	  (void) close(pfd[0]);
     }
     FIOsetPid(fio, pid);
     FIOsetSocket(fio, FALSE);
     return(fio);
}


/*
 * Close a file/socket/process
 */

int
FIOclose(FileIO *fio)
{
     int result;

     if (fio == NULL)
	  return(0);

     if (FIOgetPid(fio) >= 0) {
	  
	  close(FIOgetfd(fio));
	  result = FIOwaitpid(fio);
	  FIOdestroy(fio);
	  
	  return(result);
     }


#ifdef MMAP_IO
     /** Unmap memory mapped I/O stuff here.. **/
     if (FIOgetFilename(fio) != NULL && fio->buf != NULL) {
	  munmap(fio->buf, (size_t) FIOgetBufDsize(fio));
	  fio->buf = NULL;
     }

#endif

     result = FIOisSocket(fio) ? socket_close(FIOgetfd(fio)) :
	  close(FIOgetfd(fio));

     FIOdestroy(fio);

     return(result);
}

/*
 * A portable waitpid fcn that returns the exit value of the child process, or
 * the signal number if a signal killed it.
 *
 * Returns -1 if there's no status to be had, such as when SIGCHLD is ignored.
 */

int
FIOwaitpid(FileIO *fio)
{
     Portawait   status;
     pid_t       result;

     do {
	  result = waitpid(FIOgetPid(fio), &status, 0);
     } while (result < 0 && errno == EINTR);

     if (result != FIOgetPid(fio))
	  return(-1);

     return(Gwaitstatus(status));
}

/*
 * write n bytes to an fd.. 
 *
 * returns -1 on error.
 */

int
FIOwriten(FileIO *fio, const char *ptr, int nbytes)
{
     int nleft, nwritten;
     int fd = FIOgetfd(fio);

     nleft = nbytes;
     while(nleft > 0) {
	  /* Never more than nleft, so it fits in an int */
	  nwritten = (int) (FIOisSocket(fio) ?
			    socket_write(fd, ptr, (size_t) nleft) :
			    write(fd, ptr, (size_t) nleft));

	  if (nwritten <= 0)
	       return(nwritten);	/* error */
	  
	  nleft	-= nwritten;
	  ptr	+= nwritten;
     }
     return(nbytes - nleft);
}

/*
 * write a string to a FileDescriptor, eventually buffer outgoing input
 *
 * If write fails a -1 is returned. Otherwise zero is returned.
 */
   
int
FIOwritestring(FileIO *fio, const char *str)
{
     size_t length;

     Debug("writing: %s\n",str);

     if (str == NULL)
	  return(0);

     length = strlen(str);
     if (length > INT_MAX ||
	 FIOwriten(fio, str, (int) length) != (int) length) {
	  Debugmsg("writestring: writen failed\n");
	  return(-1);
     }
     else
	  return(0);
}

#ifdef MMAP_IO
/* newbuflen must be at least 1 */
static int
FIOreadbuf_mmap(FileIO *fio, char *newbuf, int newbuflen)
{
     struct stat buf;
     char        *bytes;

     if (FIOgetFilename(fio) != NULL) {
	  /** Do MMAP IO if we can... **/

	  if (fio->buf == NULL) {
	       if (fstat(FIOgetfd(fio), &buf)) {
		    close(FIOgetfd(fio));
		    return(-1);
	       }
	  
	       if (buf.st_size == 0)
		    return(0);

	       /*
		* If the file is too big for a size_t or mmap() won't take
		* it, read it through the buffer instead.  Clear the name,
		* since that's what makes FIOreadbuf() map the file.
		*/
	       bytes = (char *) -1;
	       if ((off_t) (size_t) buf.st_size == buf.st_size)
		    bytes = mmap(0, (size_t) buf.st_size, PROT_READ,
				 MAP_SHARED | MAP_FILE, FIOgetfd(fio), 0);
	       if (bytes == (char *) -1) {
		    FIOsetFilename(fio, NULL);
		    return(FIOreadbuf(fio, newbuf, newbuflen));
	       }
#ifdef HAVE_MADVISE
	       madvise(bytes, (size_t) buf.st_size, MADV_SEQUENTIAL);
#endif
	       FIOsetBufDsize(fio, buf.st_size);
	       FIOsetBufIndex(fio, 0);
	       fio->buf = bytes;
	  }

	  if (FIOgetBufIndex(fio) == -1)
	       return(0);  

	  /** Okay, lets return some data... **/
	  if (FIOgetBufIndex(fio) >= FIOgetBufDsize(fio))
	       return(0);

	  if (FIOgetBufDsize(fio) - FIOgetBufIndex(fio) < newbuflen)
	       newbuflen = (int) (FIOgetBufDsize(fio) - FIOgetBufIndex(fio));
	  memcpy(newbuf, fio->buf+FIOgetBufIndex(fio), (size_t) newbuflen);
	  FIOsetBufIndex(fio, FIOgetBufIndex(fio) + newbuflen);

	  return(newbuflen);
     }
     /** This is an error condition **/
     return(-1);
     
}
#endif

/*
 * Read through a buffer, more efficient for character at a time processing.
 * Not so good for block binary transfers
 *
 * Returns -1 with errno set to EINVAL if newbuflen is negative.
 */

int
FIOreadbuf(FileIO *fio, char *newbuf, int newbuflen)
{
     int len;
     int fd = FIOgetfd(fio);
     char *recvbuf;
     int  bytesread = 0;

     if (newbuflen <= 0) {
	  if (newbuflen == 0)
	       return(0);
	  errno = EINVAL;
	  return(-1);
     }

#ifdef MMAP_IO
     if (FIOisMMAPable(fio)) {
	  return(FIOreadbuf_mmap(fio,newbuf, newbuflen));
     }
#endif

     if (FIOgetBufIndex(fio) == -1) {

	  if (fio->buf == NULL)
	       fio->buf = (char *) STRalloc(NULL, sizeof(char) * FIOBUFSIZE);
	  
	  len = (int) (FIOisSocket(fio) ?
		       socket_read(fd, fio->buf, FIOBUFSIZE) :
		       read(fd, fio->buf, FIOBUFSIZE));
	  
#if defined(FIO_NOMULTIEOF)
	  if (len < 0 && errno == EPIPE) { /** EOF **/
	       FIOsetBufIndex(fio,-1);
	       return(0);
	  }
#endif

	  if (len < 0)
	       return(len);       /** Error, and the buffer stays empty **/

	  FIOsetBufDsize(fio, len);
	  FIOsetBufIndex(fio, 0);

	  if (len == 0) {
	       FIOsetBufIndex(fio,-1);
	       return(bytesread); /** EOF **/
	  }

     }
     recvbuf = fio->buf;

     while (newbuflen--) {
	  *newbuf++ = recvbuf[FIOgetBufIndex(fio)++];
	  bytesread++;
	  
	  if (FIOgetBufIndex(fio) == FIOgetBufDsize(fio) && newbuflen != 0) {
	       /** Read another buffer **/
	       len = (int) (FIOisSocket(fio) ?
			    socket_read(fd, fio->buf, FIOBUFSIZE) :
			    read(fd, fio->buf, FIOBUFSIZE));
#if defined(FIO_NOMULTIEOF)
	       if (len < 0 && errno == EPIPE) { /** EOF **/
		    len = 0;
		    errno = 0;
	       }
#endif

	       if (len == 0) {
		    FIOsetBufIndex(fio,-1);
		    return(bytesread); /** EOF **/
	       }
	       if (len < 0) {
		    /** Error, return what we have so far **/
		    FIOsetBufIndex(fio,-1);
		    return(bytesread > 0 ? bytesread : len);
	       }

	       FIOsetBufDsize(fio, len);
	       FIOsetBufIndex(fio, 0);
	  } else if (FIOgetBufIndex(fio) >= FIOgetBufDsize(fio))
	       /* Read a new buffer next time through */
	       FIOsetBufIndex(fio, -1);
     }
     return(bytesread);
     
}


/*
 * Read one byte at a time until we get the byte end, which is stored too, or
 * have maxlen - 1 bytes.  Then add a NUL.
 *
 * Returns the number of bytes read, 0 at the end of the file or if maxlen is
 * less than 2, or a negative value on an error.  If maxlen is 0 or less, or
 * we hit EOF or an error before reading anything, ptr isn't touched.
 *
 * An error after some bytes ends the data like EOF does, and the next call
 * returns the error if it's still there.  Control-C always gives an error,
 * since interruptable_read() only fails once for it.
 */

static int
FIOreadto(FileIO *fio, char *ptr, int maxlen, char end)
{
     int n = 0;
     int rc;

     if (maxlen <= 0)
	  return(0);

     while (n < maxlen - 1) {
	  rc = FIOreadbuf(fio, ptr + n, 1);
	  if (rc < 0) {
	       if (n == 0 || ControlCpressed)
		    return(rc);		/* error */
	       break;			/* error, some data was read */
	  }
	  if (rc == 0) {
	       if (n == 0)
		    return(0);		/* EOF, no data read */
	       break;			/* EOF, some data was read */
	  }
	  if (ptr[n++] == end)
	       break;
     }

     ptr[n] = '\0';
     return(n);
}


/*
 * Read a line from the file/socket, Read the line one byte at a time,
 * looking for the newline.  We store the newline in the buffer,
 * then follow it with a null (the same as fgets(3)).
 * We return the number of characters up to, but not including,
 * the null (the same as strlen(3))
 *
 * A line of maxlen bytes or more takes several calls.  Returns 0 at the end
 * of the file, or a negative value on an error.
 */

int
FIOreadline(FileIO *fio, char *ptr, int maxlen)
{
     int n = FIOreadto(fio, ptr, maxlen, '\n');

     if (n > 0) {
	  Debug("FIOreadline: %s\n", ptr);
     }

     return(n);
}


/*
 * This does the same as readline, except that the line end (LF, CR LF, or a
 * trailing CR) is automatically zapped.
 *
 * More efficient than doing a readline and a ZapCRLF
 *
 * The line end still counts in the number of bytes we return, so an empty
 * line isn't mistaken for the end of the file.
 */

int 
FIOreadlinezap(FileIO *fio, char *ptr, int maxlen)
{
     int n = FIOreadtoken(fio, ptr, maxlen, '\n');
     int len;

     if (n > 0) {
	  len = (ptr[n - 1] == '\0') ? n - 1 : n;
	  if (len > 0 && ptr[len - 1] == '\r')
	       ptr[len - 1] = '\0';
     }
     return(n);
}  


/*
 * Read a line from the file/socket, Read the line one byte at a time,
 * looking for the token.  We nuke the token from the returned string.
 *
 * The token still counts in the number of bytes we return.  Returns 0 at the
 * end of the file, or a negative value on an error.
 */

int 
FIOreadtoken(FileIO *fio, char *ptr, int maxlen, char zechar)
{
     int n = FIOreadto(fio, ptr, maxlen, zechar);

     if (n > 0) {
	  if (ptr[n - 1] == zechar)
	       ptr[n - 1] = '\0';
	  Debug("readtoken: %s\n", ptr);
     }
     return(n);
}

static int
FIOexecv(char *prog, char **args)
{
     FileIO *fio;
     int    result;

#ifdef VMS
     int     i;
     String  *buffer = STRnew();

     /* DCL hog heaven */
     STRset(buffer, prog);
     STRcat(buffer, " ");

     for (i = 1; args[i] != NULL; i++) {
	  STRcat(buffer, args[i]);
	  STRcat(buffer, " ");
     }
     result = DCLsystem(STRget(buffer));
     STRdestroy(buffer);

#else
     /* NULL means we couldn't start the process */
     fio = FIOopenProcess(prog, args, NULL);
     if (fio == NULL)
	  return(-1);
     result = FIOclose(fio);
#endif /* VMS */

     return(result);
}


/*
 * Do the minimal shell/dcl processing
 *
 * This splits cmd into arguments at spaces and tabs.  Quotes work like in the
 * shell, except that a backslash inside quotes or at the end of cmd is an
 * ordinary character.
 *
 * Returns an array that ends with NULL, or NULL if cmd is NULL or there is no
 * memory.  It's all one block of memory, so the caller only frees the array.
 */

static char **
FIOgetargv(const char *cmd)
{
     char          quote = '\0';	/* The open quote character */
     boolean       inarg = FALSE;
     char        **argv;
     int           argc = 0;
     size_t        len, maxargs;
     char         *cp;

     if (cmd == NULL)
	  return(NULL);

     /* Each argument but the last uses at least two bytes of cmd */
     len     = strlen(cmd);
     maxargs = len / 2 + 2;
     argv    = (char **) malloc(maxargs * sizeof(char *) + len + 1);
     if (argv == NULL)
	  return(NULL);

     cp = (char *) (argv + maxargs);

     for (; *cmd != '\0'; cmd++) {
	  if (quote == '\0' && (*cmd == ' ' || *cmd == '\t')) {
	       /* Separators */
	       if (inarg)
		    *cp++ = '\0';
	       inarg = FALSE;
	       continue;
	  }

	  if (!inarg) {
	       argv[argc++] = cp;
	       inarg = TRUE;
	  }

	  if (quote != '\0' && *cmd == quote)
	       quote = '\0';
	  else if (quote == '\0' && (*cmd == '"' || *cmd == '\''))
	       quote = *cmd;
	  else {
	       if (quote == '\0' && *cmd == '\\' && cmd[1] != '\0')
		    cmd++;
	       *cp++ = *cmd;
	  }
     }
     *cp = '\0';
     argv[argc] = NULL;

     return(argv);
}


/*  
 *  An emulation of the system() call without the shell
 *  returns the exit status of the child
 */

int
FIOsystem(const char *cmd)
{
     char **argv;
     int    result;

#ifdef VMS
     return(DCLsystem(cmd));
#else

     if (cmd == NULL || *cmd == '\0')
	  return(-1);

     argv = FIOgetargv(cmd);
     if (argv == NULL)
	  return(-1);

     result = (argv[0] == NULL) ? -1 : FIOexecv(argv[0], argv);
     free(argv);

     return(result);
#endif
}



/*
 * Return a copy of arg with value in place of each %s.  The caller frees it.
 */

static char *
FIOsubst(const char *arg, const char *value)
{
     const char *cp;
     char       *result, *out;
     size_t      len = strlen(value);
     size_t      size = strlen(arg) + 1;

     for (cp = arg; (cp = strstr(cp, "%s")) != NULL; cp += 2)
	  size += len;

     result = out = STRalloc(NULL, size);
     while (*arg != '\0') {
	  if (arg[0] == '%' && arg[1] == 's') {
	       memcpy(out, value, len);
	       out += len;
	       arg += 2;
	  } else
	       *out++ = *arg++;
     }
     *out = '\0';
     return(result);
}


/*
 * Like FIOsystem(), but for a command that gets text from a server or a user.
 *
 * We split cmd into arguments first.  Then value replaces each %s after the
 * name of the program, and the strings in more, a list that ends with NULL,
 * are added at the end.  Spaces and quotes in them have no effect, but the
 * caller still has to refuse text that the program would take as an option.
 *
 * value and more can be NULL.  VMS has no argument lists, so there the caller
 * has to refuse text that could change the command.
 */

int
FIOsystemargs(const char *cmd, const char *value, char *const *more)
{
     int    result, i;
#ifdef VMS
     String *line = STRnew();
     char   *cp;

     cp = FIOsubst((cmd == NULL) ? "" : cmd, (value == NULL) ? "%s" : value);
     STRset(line, cp);
     free(cp);
     for (i = 0; more != NULL && more[i] != NULL; i++) {
	  STRcat(line, " ");
	  STRcat(line, more[i]);
     }
     result = DCLsystem(STRget(line));
     STRdestroy(line);
#else
     char   **words, **argv;
     int    nwords, nmore;

     words = FIOgetargv(cmd);
     if (words == NULL)
	  return(-1);
     if (words[0] == NULL) {
	  free(words);
	  return(-1);
     }

     for (nwords = 0; words[nwords] != NULL; nwords++)
	  ;
     for (nmore = 0; more != NULL && more[nmore] != NULL; nmore++)
	  ;

     argv = (char **) STRalloc(NULL, ((size_t) nwords + (size_t) nmore + 1) *
			       sizeof(char *));
     argv[0] = words[0];
     for (i = 1; i < nwords; i++)
	  argv[i] = (value == NULL) ? words[i] : FIOsubst(words[i], value);
     for (i = 0; i < nmore; i++)
	  argv[nwords + i] = more[i];
     argv[nwords + nmore] = NULL;

     result = FIOexecv(argv[0], argv);

     if (value != NULL)
	  for (i = 1; i < nwords; i++)
	       free(argv[i]);
     free(argv);
     free(words);
#endif
     return(result);
}


/*
 * Similar to popen...
 */

FileIO
*FIOopenCmdline(const char *cmd, const char *rw)
{
     char   **argv;
     FileIO *fio;

     if (cmd == NULL)
	  return(NULL);

     if (*cmd == '|')
	  cmd++;

     argv = FIOgetargv(cmd);
     if (argv == NULL)
	  return(NULL);

     fio = FIOopenProcess(argv[0], argv, rw);
     free(argv);

     return(fio);
}

