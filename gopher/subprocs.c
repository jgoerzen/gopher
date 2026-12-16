/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.1 $
 * $Date: 2000/08/19 00:28:56 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/gopher/subprocs.c,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 1992 by the Regents of the University of Minnesota
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: subprocs.c
 * procedures for dealing with child processes.
 *********************************************************************
 * Revision History:
 * $Log: subprocs.c,v $
 * Revision 1.1  2000/08/19 00:28:56  jgoerzen
 * Initial revision
 *
 * Revision 3.5  1995/11/03  21:18:22  lindner
 * ANSIfication
 *
 * Revision 3.4  1994/04/13  03:37:30  lindner
 * Remove dead code
 *
 * Revision 3.3  1993/07/20  23:14:13  lindner
 * Use waitpid, not wait3
 *
 * Revision 3.2  1993/04/15  21:44:50  lindner
 * Fixes for sysv signals
 *
 * Revision 3.1.1.1  1993/02/11  18:02:58  lindner
 * Gopher+1.2beta release
 *
 * Revision 1.2  1992/12/31  05:36:51  lindner
 * Mods for VMS
 *
 * Revision 1.1  1992/12/10  23:32:16  lindner
 * gopher 1.1 release
 *
 * Revision 1.1  1992/12/10  06:16:51  lindner
 * Initial revision
 *
 *
 *********************************************************************/

#include "gopher.h"

#ifndef VMS

#include <errno.h>
#include <fcntl.h>
#include "Wait.h"

/*
 * Create a process that runs in the background, in a new session with no
 * controlling terminal.  Any of stdin, stdout, and stderr that are the
 * terminal become /dev/null.
 *
 * This forks twice and waits for the first child, so that the background
 * process isn't our child and never becomes a zombie.
 *
 * Returns 0 in the background process, which has to end with _exit().
 * Returns 1 in the client, or -1 if we can't fork.
 */

int
BackgroundProcess(void)
{
     Portawait status;
     pid_t     pid;
     int       fd, null;

     if ((pid = fork()) < 0)
	  return(-1);

     if (pid > 0) {
	  while (waitpid(pid, &status, 0) < 0)
	       if (errno != EINTR)
		    return(-1);
	  return(Gwaitstatus(status) == 0 ? 1 : -1);
     }

     if ((pid = fork()) != 0)
	  _exit(pid < 0 ? 1 : 0);

     signal(SIGINT, SIG_DFL);
     signal(SIGQUIT, SIG_DFL);
     signal(SIGTERM, SIG_DFL);
     signal(SIGHUP, SIG_DFL);
#ifdef SIGTSTP
     signal(SIGTSTP, SIG_DFL);
#endif
#ifdef SIGWINCH
     signal(SIGWINCH, SIG_DFL);
#endif
     ControlCpressed = FALSE;

     null = open("/dev/null", O_RDWR);
     for (fd = 0; fd <= 2; fd++)
	  if (isatty(fd) && (null < 0 || dup2(null, fd) < 0))
	       close(fd);
     if (null > 2)
	  close(null);

     (void) setsid();
     return(0);
}

#endif  /* not VMS */
