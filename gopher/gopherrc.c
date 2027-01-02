/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.3 $
 * $Date: 2002/01/08 21:35:49 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/gopher/gopherrc.c,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 1992 by the Regents of the University of Minnesota
 * Copyright 2000-2026 by John Goerzen and the Gopehr developers
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: gopherrc.c
 * Utilities to read and write the .gopherrc file 
 *********************************************************************
 * Revision History:
 * $Log: gopherrc.c,v $
 * Revision 1.3  2002/01/08 21:35:49  jgoerzen
 * Many changes:
 *  Revved the version number
 *  updated greeting
 *  updated copyright notices
 *
 * Revision 1.2  2001/01/17 21:48:05  jgoerzen
 * Many fixes and tune-ups.  Now compiles cleanly with -Wall -Werror!
 *
 * Revision 1.1.1.1  2000/08/19 00:28:56  jgoerzen
 * Import from UMN Gopher 2.3.1 after GPLization
 *
 * Revision 3.38  1995/11/03  21:18:19  lindner
 * ANSIfication
 *
 * Revision 3.37  1995/03/09  05:23:52  lindner
 * F.Macrides 03-Mar-1995: Ensure that files are closed on errors in
 * RCisGlobalNew(), else the user's RC file updates will fail on exit.
 *
 * Revision 3.36  1994/10/21  04:41:07  lindner
 * Add ANSI attached printer code..
 *
 * Revision 3.35  1994/07/19  20:19:14  lindner
 * Fix for globalrc checking...
 *
 * Revision 3.34  1994/07/06  15:41:12  lindner
 * gopherrc.c
 *
 * Revision 3.33  1994/06/29  05:12:47  lindner
 * Fix problem with NO_MAPS.. define, add code to check for new config file
 *
 * Revision 3.32  1994/06/09  22:13:39  lindner
 * More language conversions
 *
 * Revision 3.31  1994/06/09  04:24:50  lindner
 * (F.Macrides) Added option for not reading maps from a
 * Bookmark file when the client is running in SecureMode or NoShellMode,
 * implemenented via the compilation symbol SECURE_MAPS_GLOBALRC_ONLY
 *
 * Revision 3.30  1994/05/17  05:47:59  lindner
 * Massive internationalization change
 *
 * Revision 3.29  1994/05/14  04:13:42  lindner
 * Internationalization...
 *
 * Revision 3.28  1994/05/06  02:28:53  lindner
 * Allow getenv code to be used on Unix systems
 *
 * Revision 3.27  1994/04/19  14:31:36  lindner
 * Fix for the problem of vanishing bookmarks
 *
 * Revision 3.26  1994/04/01  04:48:57  lindner
 * Conversion to FIO routines for gopherrc i/o
 *
 * Revision 3.25  1994/03/04  23:35:49  lindner
 * fix for SCO compiler
 *
 * Revision 3.24  1993/12/28  17:30:06  lindner
 * added options for GDfromLink
 *
 * Revision 3.23  1993/11/29  01:01:10  lindner
 * getenv addition for mips
 *
 * Revision 3.22  1993/11/15  07:34:26  lindner
 * Fix stoopid fcntl include
 *
 * Revision 3.21  1993/11/05  07:26:11  lindner
 * fix for Solaris
 *
 * Revision 3.20  1993/11/02  06:45:14  lindner
 * Use /home/mudhoney/lindner instead of password routines to read gopherrc
 *
 * Revision 3.19  1993/10/22  20:25:51  lindner
 * Fix for VMS logicals in RCfromENV() (Fote)
 *
 * Revision 3.18  1993/10/11  16:57:40  lindner
 * Fote's mods for appending %s in display command handling, application/html becomes text/html
 *
 * Revision 3.17  1993/09/30  22:42:09  lindner
 * Add option for bolding of searched words
 *
 * Revision 3.16  1993/09/21  01:47:36  lindner
 * Fix for builtin pager...
 *
 * Revision 3.15  1993/09/08  01:23:46  lindner
 * Add Environment variable processing for VMS, plus add support for HTML
 *
 * Revision 3.14  1993/08/28  04:58:50  lindner
 * Moved GLOBALRC definition to conf.h for VMS
 *
 * Revision 3.13  1993/08/16  18:04:15  lindner
 * Add a purge to gopherrc on VMS
 *
 * Revision 3.12  1993/08/16  17:58:22  lindner
 * Removed REMOTEUSER ifdefs
 *
 * Revision 3.11  1993/08/03  20:00:00  lindner
 * Change audio/mulaw to audio/basic for MIME
 *
 * Revision 3.10  1993/07/29  17:23:41  lindner
 * eliminate non-used variables
 *
 * Revision 3.9  1993/07/27  05:28:51  lindner
 * Mondo Debug overhaul from Mitra
 *
 * Revision 3.8  1993/07/26  15:37:27  lindner
 * fix warning message for hosed gopher.rc lines.
 *
 * Revision 3.7  1993/07/20  23:12:34  lindner
 * Mods to use patchlevel.h
 *
 * Revision 3.6  1993/07/07  19:44:27  lindner
 * Better MIME compatibility, now accepts text/plain
 *
 * Revision 3.5  1993/06/09  22:14:42  lindner
 * VMS updates
 *
 * Revision 3.4  1993/04/15  21:21:30  lindner
 * Code for remote users (Mitra)
 *
 * Revision 3.3  1993/03/24  16:58:47  lindner
 * Added RCprintCommand()
 *
 * Revision 3.2  1993/02/19  21:10:17  lindner
 * Generalized some routines.  Added global rc file.
 *
 * Revision 3.1.1.1  1993/02/11  18:03:00  lindner
 * Gopher+1.2beta release
 *
 * Revision 2.1  1993/02/09  22:35:15  lindner
 * Lots of changes.  RC processing now holds the global variables inside
 * its container.  Much more objecty
 *
 * Revision 1.8  1993/01/12  21:16:44  lindner
 * Fixed gopherrc for good!
 *
 * Revision 1.7  1993/01/09  02:53:55  lindner
 * Fixed spelling error on it's
 *
 * Revision 1.6  1993/01/09  02:31:09  lindner
 * Added #define to check for MAXPATHLEN
 *
 * Revision 1.5  1992/12/31  05:46:52  lindner
 * Merged 1.2.1.1 in main code sequence
 *
 * Revision 1.4  1992/12/15  16:54:38  lindner
 * Fixed typo in initial display message.  Also changed message
 * "Press any key to continue" to "Press RETURN to continue", since
 * we're not in raw() mode.
 *
 * Revision 1.3  1992/12/14  20:41:00  lindner
 * .gopherrc was being created with a random permissions mask.  Fixed it
 * Also made it so that gopherrc is created with mode 0644
 *
 * Revision 1.2.1.1  1992/12/31  05:42:26  lindner
 * VMS mods.
 *
 * Revision 1.2  1992/12/11  19:52:59  lindner
 * Added copyright notices when the users starts the client the first time.
 *
 * Revision 1.1  1992/12/10  23:32:16  lindner
 * gopher 1.1 release
 *
 * Revision 1.1  1992/12/10  06:16:51  lindner
 * Initial revision
 *
 *
 *********************************************************************/


#include "gopherrc.h"
#include "CURcurses.h"
#include "conf.h"
#include "globals.h"
#include "ourutils.h"
#include "Malloc.h"
#include "patchlevel.h"
#include "compatible.h"
#include "fileio.h"
#include "util.h"
#include "Stat.h"		/* For testing times of globalrc file */

#include <stdio.h>
#include "Locale.h"

#ifdef VMS
#include <unixlib.h>
#define MAXPATHLEN FILENAME_MAX
#include <file.h>
#else
#include <sys/file.h>
#include <fcntl.h>
#endif

#ifdef M_XENIX
#include <sys/types.h>
#endif

#ifndef MAXPATHLEN
#define MAXPATHLEN 256
#endif

#ifdef mips
char *getenv(const char *);
#endif



/*
 * Definitions for the mapping object 
 */

RCMapObj *
RCMnew(void)
{
     RCMapObj *rcm;

     rcm = (RCMapObj*) STRalloc(NULL, sizeof(RCMapObj));
     
     rcm->view = STRnew();
     rcm->displaycmd = STRnew();
     rcm->printcmd = STRnew();

     return(rcm);
}

void
RCMdestroy(RCMapObj *rcm)
{
     STRdestroy(rcm->view);
     STRdestroy(rcm->displaycmd);
     STRdestroy(rcm->printcmd);
     free(rcm);
}

void
RCMinit(RCMapObj *rcm)
{
     STRinit(rcm->view);
     STRinit(rcm->displaycmd);
     STRinit(rcm->printcmd);
}

	  
void
RCMcpy(RCMapObj *dest, RCMapObj *orig)
{
     STRcpy(dest->view, orig->view);
     STRcpy(dest->displaycmd, orig->displaycmd);
     STRcpy(dest->printcmd, orig->printcmd);
}

/*
 * Callbacks for DAarray that call the function of the same name without "DA"
 */

void *
RCMnewDA(void)
{
     return((void *) RCMnew());
}

void
RCMdestroyDA(void *elem)
{
     RCMdestroy((RCMapObj *) elem);
}

void
RCMcpyDA(void *dest, void *orig)
{
     (void) RCMcpy((RCMapObj *) dest, (RCMapObj *) orig);
}



/*
 * Substitue filename for %s in zeline and return the command in "line", which
 * is a buffer of size bytes.  zeline can be NULL.
 *
 * Returns FALSE and empties line if the result doesn't fit.
 */

static boolean
RCMsubst_percent_s(const char *filename, char *line, size_t size,
		   const char *zeline)
{
     char   *start = line;
     const char *piece;
     size_t len;

     if (zeline == NULL)
	  zeline = "";

     while (*zeline != '\0') {
	  if (*zeline == '%' && *(zeline+1) == 's') {
	       piece = filename;
	       len = strlen(filename);
	       zeline += 2;
	  } else {
	       piece = zeline;
	       len = 1;
	       zeline++;
	  }

	  /** Leave room for the terminator **/
	  if (len >= size) {
	       *start = '\0';
	       return(FALSE);
	  }
	  memcpy(line, piece, len);
	  line += len;
	  size -= len;
     }

     *line = '\0';
     return(TRUE);
}



/*
 * Construct a command line for displaying.
 */


boolean
RCMdisplayCommand(RCMapObj *rcm, const char *filename, char *line, size_t size)
{
     return(RCMsubst_percent_s(filename, line, size, RCMgetDisplaycmd(rcm)));
}




/*
 * Construct a command line for printing.
 */


boolean
RCMprintCommand(RCMapObj *rcm, const char *filename, char *line, size_t size)
{
     return(RCMsubst_percent_s(filename, line, size, RCMgetPrintcmd(rcm)));
}



/*
 * Find the item that contains "view"
 */

int
RCMAviewSearch(RCMAarray *rcma, const char *view)
{
     int i;
     RCMapObj *temp;
     char *name;
     size_t len = strcspn(view, " ");	/* Ignore the language */

     /*** Linear search.  Ick. ***/
     
     for (i=0; i< RCMAgetNumEntries(rcma); i++) {
	  temp = RCMAgetEntry(rcma,i);
	  
	  name = RCMgetView(temp);
	  if (name != NULL && ASCIIncasecmp(view, name, len)==0 &&
	      strlen(name) == len)
	       return(i);
     }
     return(-1);
}

/*
 * Map: "view","display command","print command"
 */

boolean
RCMAfromLine(RCMAarray *rcma, char *line)
{
     char *cp;
     RCMapObj *rcm;
     char *view, *dcmd, *pcmd;
     int num;

     view = line;

     cp = strchr(line, ',');
     if (cp == NULL)
	  return(FALSE);

     *cp = '\0';
     dcmd = cp+1;

     cp = strchr(dcmd, ',');
     if (cp == NULL)
	  return(FALSE);

     *cp = '\0';
     pcmd = cp+1;
     
     if ((num = RCMAviewSearch(rcma, view)) >=0)
	  rcm = RCMAgetEntry(rcma, num);
     else
	  rcm = RCMnew();

     RCMsetView(rcm, view);
     RCMsetDisplaycmd(rcm, dcmd);
     RCMsetPrintcmd(rcm, pcmd);

     if (num <0) {
	  RCMAadd(rcma, rcm);
	  RCMdestroy(rcm);
     }

     return(TRUE);
}


/*
 * Set the display and print commands for a view.  Returns FALSE and changes
 * nothing if they don't fit in a line of gopherrc.
 */

boolean
RCMAsetCommands(RCMAarray *rcma, const char *view, const char *display,
		const char *print)
{
     char line[RCLINESIZE - sizeof("map: ")];

     if (!BUFprintf(line, sizeof(line), "%s,%s,%s", view, display, print))
	  return(FALSE);

     return(RCMAfromLine(rcma, line));
}


/*
 * Writes out the .gopherrc file.
 */

void
RCMAtoFile(RCMAarray *rcma, FileIO *fio)
{
     int i;
     RCMapObj *rcm;
     char tmpstr[RCLINESIZE + 1];

     for (i = 0 ; i<RCMAgetNumEntries(rcma); i++) {
	  rcm = RCMAgetEntry(rcma, i);
	  if (BUFprintf(tmpstr, sizeof(tmpstr), "map: %s,%s,%s\n",
			RCMgetView(rcm), RCMgetDisplaycmd(rcm),
			RCMgetPrintcmd(rcm)))
	       FIOwritestring(fio, tmpstr);
     }

}

#ifndef VMS
/*
 * Make the path of a file in the home directory.  The caller frees it.
 * Returns NULL if HOME isn't set.
 */

static char *
RChomefile(const char *name)
{
     char   *home = getenv("HOME");
     char   *path;
     size_t size;

     if (home == NULL)
	  return(NULL);

     size = strlen(home) + strlen(name) + 2;
     path = STRalloc(NULL, size);
     (void) BUFprintf(path, size, "%s/%s", home, name);
     return(path);
}
#endif

/**********************************************************
*  Generic RC stuff follows
*
*/

#ifdef SECURE_MAPS_GLOBALRC_ONLY
static BOOLEAN SettingRCdefs = FALSE;
#endif


RCobj *
RCnew(void)
{
     RCobj *rc;

     rc = (RCobj *) (STRalloc(NULL, sizeof(RCobj)));
     
     rc->commands  = RCMAnew();
     rc->Bookmarks = NULL;
     rc->Home	   = NULL;
     rc->ChangedDefs = FALSE;

     rc->SearchBolding = TRUE;
     rc->ANSIprinter   = FALSE;
     rc->Charset       = STRnew();
     rc->Hostsets      = NULL;

#ifdef SECURE_MAPS_GLOBALRC_ONLY
     SettingRCdefs = TRUE;
#endif
       RCsetdefs(rc);
#ifdef SECURE_MAPS_GLOBALRC_ONLY
     SettingRCdefs = FALSE;
#endif

     return(rc);
}


/*
 * Set the character set for text from servers that isn't UTF-8.  An empty
 * name is for the default.
 *
 * Returns FALSE if we don't support it, and changes nothing but the name.
 */

boolean
RCsetCharset(RCobj *rc, const char *name)
{
     const CHRset *set;

     STRset(rc->Charset, name);
     if (CHRgetmode() == CHR_RAW)
	  return(TRUE);

     set = (*name == '\0') ? NULL : CHRlookup(name);
     if (set == NULL && *name != '\0')
	  return(FALSE);
     CHRsetfallback(set);
     return(TRUE);
}


/*
 * Set the character set of a server from text such as "host:70 koi8-r".
 * The port is optional.  This replaces an earlier line for the same server.
 *
 * Returns FALSE if something is wrong with the text, or we don't support the
 * character set.
 */

boolean
RCsetHostset(RCobj *rc, const char *line)
{
     struct hostset_struct *hs, **end;
     size_t     len = strcspn(line, " \t");
     const char *name = line + len + strspn(line + len, " \t");
     const char *colon;
     char       *host;
     int        port = 0;

     if (len == 0 || *name == '\0')
	  return(FALSE);

     host = STRdupl(line);
     host[len] = '\0';

     /* An IPv6 address has more than one colon, and needs brackets if there's
	a port */
     colon = strrchr(host, ':');
     if (colon != NULL && (colon == strchr(host, ':') ||
			   (colon > host && colon[-1] == ']'))) {
	  len  = (size_t) (colon - host);
	  port = atoi(colon + 1);
	  if (len == 0 || port < 1 || port > 65535 ||
	      strspn(colon + 1, "0123456789") != strlen(colon + 1)) {
	       free(host);
	       return(FALSE);
	  }
	  host[len] = '\0';
     }
     len = strlen(host);
     if (*host == '[' && host[len - 1] == ']') {
	  memmove(host, host + 1, len - 2);
	  host[len - 2] = '\0';
     }

     for (end = &rc->Hostsets; (hs = *end) != NULL; end = &hs->next)
	  if (hs->port == port && ASCIIcasecmp(hs->host, host) == 0)
	       break;
     if (hs == NULL) {
	  hs = (struct hostset_struct *) STRalloc(NULL, sizeof(*hs));
	  hs->host = host;
	  hs->port = port;
	  hs->next = NULL;
	  *end = hs;
     } else {
	  free(host);
	  free(hs->name);
     }

     hs->name = STRdupl(name);
     hs->set  = (CHRgetmode() == CHR_RAW) ? NULL : CHRlookup(name);
     return(hs->set != NULL || CHRgetmode() == CHR_RAW);
}


/*
 * Get the character set of a server, or NULL if there isn't one in gopherrc.
 * A line with the port wins over one without it.
 */

const CHRset *
RCgetHostset(RCobj *rc, const char *host, int port)
{
     const struct hostset_struct *hs;
     const CHRset *set = NULL;

     if (host == NULL)
	  return(NULL);

     for (hs = rc->Hostsets; hs != NULL; hs = hs->next)
	  if (ASCIIcasecmp(hs->host, host) == 0) {
	       if (hs->port == port && hs->set != NULL)
		    return(hs->set);
	       if (hs->port == 0)
		    set = hs->set;
	  }
     return(set);
}


/*
 * Write the lines for HostCharset
 */

static void
RCwriteHostsets(RCobj *rc, FileIO *rcfile)
{
     const struct hostset_struct *hs;
     boolean brackets;
     char    port[16];

     for (hs = rc->Hostsets; hs != NULL; hs = hs->next) {
	  brackets = strchr(hs->host, ':') != NULL;
	  FIOwritestring(rcfile, "HostCharset: ");
	  FIOwritestring(rcfile, brackets ? "[" : "");
	  FIOwritestring(rcfile, hs->host);
	  FIOwritestring(rcfile, brackets ? "]" : "");
	  if (hs->port != 0) {
	       /* The buffer has room for any int */
	       (void) BUFprintf(port, sizeof(port), ":%d", hs->port);
	       FIOwritestring(rcfile, port);
	  }
	  FIOwritestring(rcfile, " ");
	  FIOwritestring(rcfile, hs->name);
	  FIOwritestring(rcfile, "\n");
     }
}


/*
 * Complain about a line in the gopherrc file
 */

static void
RCbadline(const char *line)
{
     printf(Gtxt("Warning, bad line in gopherrc: %s\n",215), line);
     sleep(2);
}



static FileIO *
rcopen(int flags)
{
#ifndef VMS
     char   *rcfilename = RChomefile(".gopherrc");
     FileIO *fio;

     if (rcfilename == NULL)
	  return(NULL);

     fio = FIOopenUFS(rcfilename, flags, 0644);
     free(rcfilename);
     return(fio);
#else
     return(FIOopenUFS("sys$login:gopherrc", flags, 0644));
#endif  /* VMS */
}     


void
RCfromFile(RCobj *rc, FileIO *rcfio)
{
     char inputline[RCLINESIZE];
     char *title;

     while (FIOreadline(rcfio, inputline, sizeof(inputline))) {

	  if (*inputline == '#')
	       continue;

	  ZapCRLF(inputline);
	  if (ASCIIncasecmp(inputline, "bookmarks:", 9)==0) {
	      
	       if (RCgetBookmarkDir(rc) == NULL)
		    RCinitBookmarkDir(rc, 32);
	       
	       GDfromLink(RCgetBookmarkDir(rc), rcfio, "localhost", 70);
	       
	       title = CHRlocaltodisplay(Gtxt("Bookmarks",67));
	       GDsetTitle(RCgetBookmarkDir(rc), title);
	       free(title);
	  } else if (ASCIIncasecmp(inputline, "home:",5)==0) {
	       if (RCgetHome(rc) == NULL) {
		    RCsetHome(rc, GSnew());
		    GSfromLink(RCgetHome(rc), rcfio, "localhost", 70);
	       }
	  } else if (ASCIIncasecmp(inputline, "searchbolding: ",15)==0) {
	       if (ASCIIcasecmp(inputline+15, "yes")==0)
		    RCsetSearchBolding(rc, TRUE);
	       else
		    RCsetSearchBolding(rc, FALSE);
	  } else if (ASCIIncasecmp(inputline, "useansiprinter: ", 16) == 0) {
	       if (ASCIIcasecmp(inputline+16, "yes") == 0)
		    RCsetANSIprinter(rc, TRUE);
	       else
		    RCsetANSIprinter(rc, FALSE);
	  } else if (ASCIIncasecmp(inputline, "charset:", 8) == 0) {
	       if (!RCsetCharset(rc, skip_whitespace(inputline+8)))
		    RCbadline(inputline);
	  } else if (ASCIIncasecmp(inputline, "hostcharset:", 12) == 0) {
	       if (!RCsetHostset(rc, skip_whitespace(inputline+12)))
		    RCbadline(inputline);
#ifdef SECURE_MAPS_GLOBALRC_ONLY
	  } else if (ASCIIncasecmp(inputline, "map: ", 5)==0 &&
		     (SettingRCdefs || !(SecureMode || NoShellMode))) {
#else
	  } else if (ASCIIncasecmp(inputline, "map: ", 5)==0) {
#endif
	       if (RCMAfromLine(rc->commands, inputline+5) == FALSE) {
		    /** Error parsing **/
		    RCbadline(inputline);
	       }
	  }

     }
}


/*
 * Set the print command of a view, or the display command if print is FALSE,
 * from the value of an environment variable.  If addfile is TRUE, " %s" is
 * added to a command that isn't "builtin" and doesn't have a %s.
 *
 * A NULL or empty value is ignored.  Returns FALSE and changes nothing if the
 * command can't go in a "map:" line of gopherrc.
 */

static boolean
RCsetprogram(RCobj *rc, const char *view, const char *value, boolean print,
	     boolean addfile)
{
     char       command[RCLINESIZE];
     const char *other = NULL;
     RCMapObj   *rcm;
     int        num;

     if (value == NULL || *value == '\0')
	  return(TRUE);

     /* A comma would end the display command, and a newline the line. */
     if (strpbrk(value, print ? "\r\n" : ",\r\n") != NULL)
	  return(FALSE);

     if (ASCIIncasecmp(value, "builtin", 7) == 0 ||
	 strstr(value, "%s") != NULL)
	  addfile = FALSE;
     if (!BUFprintf(command, sizeof(command), "%s%s", value,
		    addfile ? " %s" : ""))
	  return(FALSE);

     num = RCMAviewSearch(rc->commands, view);
     if (num >= 0) {
	  rcm = RCMAgetEntry(rc->commands, num);
	  other = print ? RCMgetDisplaycmd(rcm) : RCMgetPrintcmd(rcm);
     }
     if (other == NULL)
	  other = "";

     return(RCMAsetCommands(rc->commands, view, print ? other : command,
			    print ? command : other));
}

/*
 * Permit key environment variables:
 * 	GOPHER_PRINTER	Print command for text files.
 * 	GOPHER_TELNET	Telnet command.
 * 	GOPHER_TN3270	tn3270 command.
 * 	GOPHER_HTML	External HTML browser.
 *
 * On VMS these are environment logicals, and PAGER is the pager for text
 * files.
 *
 * On Unix this does nothing with -s or -S, since those restrict the commands
 * that a user can run.
 */

void
RCfromENV(RCobj *rc)
{
     static const struct {
	  const char *variable;
	  const char *view;
	  boolean    print;
	  boolean    addfile;
     } programs[] = {
	  {"GOPHER_PRINTER", "Text", TRUE, TRUE},
	  {"GOPHER_PRINTER", "Text/plain", TRUE, TRUE},
#ifdef VMS
	  {"PAGER", "Text", FALSE, TRUE},
	  {"PAGER", "Text/plain", FALSE, TRUE},
#endif
	  {"GOPHER_TELNET", "Terminal/telnet", FALSE, TRUE},
	  {"GOPHER_TN3270", "Terminal/tn3270", FALSE, TRUE},
	  {"GOPHER_HTML", "text/html", FALSE, FALSE}
     };
     size_t     i;
     const char *warned = NULL;
     boolean    failed = FALSE;

#ifndef VMS
     if (SecureMode || NoShellMode)
	  return;
#endif

     for (i = 0; i < sizeof(programs) / sizeof(programs[0]); i++)
	  if (!RCsetprogram(rc, programs[i].view,
			    getenv(programs[i].variable), programs[i].print,
			    programs[i].addfile)) {
	       if (warned == NULL ||
		   strcmp(warned, programs[i].variable) != 0) {
		    printf("Warning, the value of %s is not a valid command\n",
			   programs[i].variable);
		    warned = programs[i].variable;
	       }
	       failed = TRUE;
	  }

     if (failed) {
	  fflush(stdout);
	  sleep(2);
     }
}


/*
 * Process the User's .gopherrc file and read it into rc, or create it and
 * show a notice if there isn't one.
 */

static void
RCfromUserFile(RCobj *rc)
{
     FileIO *rcfile;
#ifndef VMS
     char *home;
     home = getenv("HOME");

     if (home == NULL)
	  return;
#endif
     rcfile = rcopen(O_RDONLY);

     if (rcfile == NULL) {
	  /*** Make the .gopherrc file ***/
	  if (!NoShellMode) { /*  No point in telling a user with no shell 
				about a file they cant get at! */
	       rcfile = rcopen(O_CREAT);
	       FIOclose(rcfile);
	       fputs(Gtxt("Welcome to the wonderful world of Gopher!\n\n",1),
		     stdout);
	       fputs(Gtxt("Gopher has limitations on its use and "
			  "comes without\n",2), stdout);
	       fputs(Gtxt("a warranty.  Please refer to the file "
			  "'Copyright' included\n",3), stdout);
	       fputs(Gtxt("in the distribution.\n\n",4), stdout);
	       printf(Gtxt("Internet Gopher Information Client %s.%s patch%d (%s)\n",6),
		      GOPHER_MAJOR_VERSION, GOPHER_MINOR_VERSION, PATCHLEVEL,
		      GOPHER_NICKNAME);
	       fputs(Gtxt("Copyright (C) 1991-2000 by the Regents of the "
			  "University of Minnesota\n"
			  "Copyright (C) 2000-2026 John Goerzen and the "
			  "gopher developers\n\n",5), stdout);
	       fputs(Gtxt("Press RETURN to continue\n",7), stdout);
	       while ('\n' != getchar())
		    ;
	  } /*NoShellMode*/
	  return;    /*** No such file ***/
     }
     else {
	  RCfromFile(rc, rcfile);
     }
     FIOclose(rcfile);
}


/*
 * Process the User's .gopherrc file, then the environment variables, which
 * take precedence.
 */

void
RCfromUser(RCobj *rc)
{
     RCfromUserFile(rc);
     RCfromENV(rc);
}


void
RCreadGlobalRC(RCobj *rc)
{
     FileIO *rcfile;

     if (RemoteUser)
	  rcfile = FIOopenUFS(REMOTERC, O_RDONLY, 0);
     else
	  rcfile = FIOopenUFS(GLOBALRC, O_RDONLY, 0);

     if (rcfile != NULL) {
	  RCfromFile(rc, rcfile);
	  
	  FIOclose(rcfile);
     }
}




/*
 * Set up some useful definitions for RCfiles 
 */

void
RCsetdefs(RCobj *rc)
{
     char printer[RCLINESIZE];
     char telnetcmd[RCLINESIZE];
     char tn3270cmd[RCLINESIZE];
     const char *image;

     if (!BUFprintf(printer, sizeof(printer), "%s %%s", PRINTER_COMMAND) ||
	 !BUFprintf(telnetcmd, sizeof(telnetcmd), "%s %%s", TELNET_COMMAND) ||
	 !BUFprintf(tn3270cmd, sizeof(tn3270cmd), "%s %%s", TN3270_COMMAND)) {
	  fprintf(stderr, "A command from conf.h is too long\n");
	  exit(-1);
     }

     image = ASCIIncasecmp(IMAGE_COMMAND, "- none -", 8) == 0 ? "" : printer;

     if (!RCMAsetCommands(rc->commands, "Text", PAGER_COMMAND, printer) ||
	 !RCMAsetCommands(rc->commands, "Text/plain", PAGER_COMMAND,
			  printer) ||
	 !RCMAsetCommands(rc->commands, "Audio/basic", PLAY_COMMAND, "") ||
	 !RCMAsetCommands(rc->commands, "Image", IMAGE_COMMAND, image) ||
	 !RCMAsetCommands(rc->commands, "Terminal/telnet", telnetcmd, "") ||
	 !RCMAsetCommands(rc->commands, "Terminal/tn3270", tn3270cmd, "") ||
	 !RCMAsetCommands(rc->commands, "text/html", HTML_COMMAND, "")) {
	  fprintf(stderr, "A command from conf.h is too long\n");
	  exit(-1);
     }

     RCreadGlobalRC(rc);
}     

void
RCtoFile(RCobj *rc)
{
     FileIO *rcfile;
     char   *rcfilename;
#ifndef VMS
     char   *oldrcfilename;
#endif /* not VMS */

     /* In NoShellMode we just stop writing of map: stuff */
     if (SecureMode)
	  return;

     /** First, let's find out if there is a rc file **/

#ifndef VMS
     rcfilename    = RChomefile(".gopherrc");
     oldrcfilename = RChomefile(".gopherrc~");
     if (rcfilename == NULL || oldrcfilename == NULL)
	  return;

     rcfile = FIOopenUFS(rcfilename, O_RDONLY, 0);

     if (rcfile != NULL)
	  if (rename(rcfilename, oldrcfilename)<0) {
	       CursesErrorMsg(Gtxt("Aborting gopher configuration save!!",216));
	       FIOclose(rcfile);
	       free(rcfilename);
	       free(oldrcfilename);
	       return;
	  }

     FIOclose(rcfile);
     free(oldrcfilename);

#else
     rcfilename = STRdupl("sys$login:gopherrc");
#endif
 
     rcfile = FIOopenUFS(rcfilename, O_WRONLY|O_CREAT|O_TRUNC, 0644);
     free(rcfilename);

     if (rcfile ==NULL) {
#ifdef VMS
          fputs(Gtxt("Can't write gopher configuration file!!",8), stderr);
#else
	  CursesErrorMsg(Gtxt("Can't write gopher configuration file!!",8));
#endif
	  return;    
     }

     FIOwritestring(rcfile, "RCversion: 1.1\n");

     if (!NoShellMode)  
	  RCMAtoFile(rc->commands, rcfile);
     if (!NoShellMode) {
	  FIOwritestring(rcfile, "SearchBolding: ");
	  if (RCsearchBolding(rc))
	       FIOwritestring(rcfile, "yes\n");
	  else
	       FIOwritestring(rcfile, "no\n");
     }

     if (!NoShellMode) {
	  FIOwritestring(rcfile, "UseANSIprinter: ");
	  if (RCuseANSIprinter(rc))
	       FIOwritestring(rcfile, "yes\n");
	  else
	       FIOwritestring(rcfile, "no\n");
     }

     if (RCgetCharset(rc) != NULL && *RCgetCharset(rc) != '\0') {
	  FIOwritestring(rcfile, "Charset: ");
	  FIOwritestring(rcfile, RCgetCharset(rc));
	  FIOwritestring(rcfile, "\n");
     }
     RCwriteHostsets(rc, rcfile);

     if (RCgetHome(rc) != NULL) {
	  FIOwritestring(rcfile, "\nhome:\n");
	  GStoLink(RCgetHome(rc), FIOgetfd(rcfile), FALSE);
     }

     if (RCgetBookmarkDir(GlobalRC) != NULL) {
	  FIOwritestring(rcfile, "\nbookmarks:\n");
	  GDtoLink(RCgetBookmarkDir(GlobalRC), FIOgetfd(rcfile));
     }

     FIOwritestring(rcfile, "\n");
     FIOclose(rcfile);
#ifdef VMS
     while (unlink("sys$login:gopherrc.;-1") == 0) ;        /* purge/keep=1  */
     rename("sys$login:gopherrc.;","sys$login:gopherrc.;1");/* reset version */
#endif
}


/*
 * Get the display command for a view without replacing any %s.  Returns NULL
 * if there isn't one.
 */

const char *
RCgetDisplaycmd(RCobj *rc, const char *view)
{
     int num = RCMAviewSearch(rc->commands, view);

     if (num < 0)
	  return(NULL);
     return(RCMgetDisplaycmd(RCMAgetEntry(rc->commands, num)));
}


/*
 * This makes a display command for the client.
 *
 * It returns TRUE and fills line with a command if one is found.  It returns
 * FALSE and empties line if there isn't one, or if it doesn't fit.
 */

boolean 
RCdisplayCommand(RCobj *rc, const char *view, const char *filename, char *line,
		 size_t size)
{
     int num;  

     num = RCMAviewSearch(rc->commands, view);

     if (num >=0)
	  return(RCMdisplayCommand(RCMAgetEntry(rc->commands, num), filename,
				   line, size));

     *line = '\0';
     return(FALSE);
}

/*
 * This makes a print command for the client.
 *
 * It returns TRUE and fills line with a command if one is found.  It returns
 * FALSE and empties line if there isn't one, or if it doesn't fit.
 */

boolean 
RCprintCommand(RCobj *rc, const char *view, const char *filename, char *line,
		 size_t size)
{
     int num;  

     num = RCMAviewSearch(rc->commands, view);

     if (num >=0)
	  return(RCMprintCommand(RCMAgetEntry(rc->commands, num), filename,
				   line, size));

     *line = '\0';
     return(FALSE);
}


/*
 * This function tests to see whether the global gopherrc file has changed... 
 */

boolean
RCisGlobalNew(void)
{
     FileIO *fiolocal;
     FileIO *fioglobal;
     struct stat lbuf, gbuf;
     
     fiolocal = rcopen(O_RDONLY);

     if (fiolocal == NULL) 
	  return(FALSE);


     fioglobal = FIOopenUFS(GLOBALRC, O_RDONLY, 0644);

     if (fioglobal == NULL) {
          FIOclose(fiolocal);
	  return(FALSE);
     }

     if (fstat(FIOgetfd(fiolocal), &lbuf)) {
          FIOclose(fiolocal);
          FIOclose(fioglobal);
	  return(FALSE);
     }

     if (fstat(FIOgetfd(fioglobal), &gbuf)) {
          FIOclose(fiolocal);
          FIOclose(fioglobal);
	  return(FALSE);
     }
     
     FIOclose(fioglobal);
     FIOclose(fiolocal);

     if (gbuf.st_mtime > lbuf.st_mtime)
	  return(TRUE);
     else
	  return(FALSE);
}

