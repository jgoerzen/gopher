/********************************************************************
 * $Author: jgoerzen $
 * $Revision: 1.5 $
 * $Date: 2002/01/08 20:57:49 $
 * $Source: /home/jgoerzen/tmp/gopher-umn/gopher/head/gopher/download.c,v $
 * $State: Exp $
 *
 * Paul Lindner, University of Minnesota CIS.
 *
 * Copyright 1991, 1992 by the Regents of the University of Minnesota
 * see the file "Copyright" in the distribution for conditions of use.
 *********************************************************************
 * MODULE: download.c
 * Functions relating to downloading data
 *********************************************************************
 * Revision History:
 * $Log: download.c,v $
 * Revision 1.5  2002/01/08 20:57:49  jgoerzen
 * Modified to use HAVE_STRERROR
 *
 * Revision 1.4  2002/01/08 18:05:33  jgoerzen
 *   * download.c: Added cast to long for some *printf's
 *
 * Revision 1.3  2001/01/03 22:27:44  s2mdalle
 * Several compiler warning fixes.
 *
 * Revision 1.2  2000/12/27 21:23:31  s2mdalle
 * Added a few #include's for compilation warnings, and changed a few
 * long args within sprintf's %d => %ld
 *
 * Revision 1.1.1.1  2000/08/19 00:28:56  jgoerzen
 * Import from UMN Gopher 2.3.1 after GPLization
 *
 * Revision 3.26  1995/11/03  21:18:16  lindner
 * ANSIfication
 *
 * Revision 3.25  1994/11/17  18:05:52  lindner
 * Update text string numbers
 *
 * Revision 3.24  1994/11/17  18:02:28  lindner
 * Add estimates for download time
 *
 * Revision 3.23  1994/10/13  05:29:38  lindner
 * Compiler complaint fixes
 *
 * Revision 3.22  1994/07/25  15:01:23  lindner
 * Add parens to illegal chars
 *
 * Revision 3.21  1994/07/25  02:54:18  lindner
 * VMS updates
 *
 * Revision 3.20  1994/07/03  23:11:23  lindner
 * Add internal download feature
 *
 * Revision 3.19  1994/05/17  05:47:54  lindner
 * Massive internationalization change
 *
 * Revision 3.18  1994/05/14  04:13:39  lindner
 * Internationalization...
 *
 * Revision 3.17  1994/05/06  02:26:31  lindner
 * Fix for binhex downloads on vms and use dump command for binary files
 *
 * Revision 3.16  1994/04/25  20:48:19  lindner
 * Proper casts
 *
 * Revision 3.15  1994/04/01  04:48:10  lindner
 * Use FIOsystem() for downloading
 *
 * Revision 3.14  1993/11/29  01:10:26  lindner
 * Do not let user attempt to download an 'i' (Info) menu item.  (Beckett)
 *
 * Revision 3.13  1993/10/26  18:44:12  lindner
 * Fix for people trying to download the help file
 *
 * Revision 3.12  1993/10/07  05:11:00  lindner
 * Fixed spawned process error checking on Unix, add third arg to Save_File
 *
 * Revision 3.11  1993/09/21  03:38:50  lindner
 * change getcwd to getwd
 *
 * Revision 3.10  1993/09/03  03:30:40  lindner
 * The test for spawn success should be !system().  Restore initial
 * default directory, and related mods, to circumvent problems in the
 * logic of this module.  These are preliminary mods, simply to make it
 * actually work.  They do not yet cache temporary files under every
 * circumstance in which the 'D' command might be used, but do for the
 * typical patterns of use. (F.Macrides)
 *
 * Revision 3.9  1993/08/16  17:57:58  lindner
 * Fix for sys$scratch for VMS
 *
 * Revision 3.8  1993/08/09  20:39:55  lindner
 * fix for VMS
 *
 * Revision 3.7  1993/07/30  17:36:54  lindner
 * More secure download in /tmp
 *
 * Revision 3.6  1993/07/29  17:21:05  lindner
 * eliminate non-used variables
 *
 * Revision 3.5  1993/07/23  04:36:03  lindner
 * LocalFile mods
 *
 * Revision 3.4  1993/07/20  23:11:25  lindner
 * downloading now caches the downloaded file too
 *
 * Revision 3.3  1993/04/30  16:01:19  lindner
 * kermit binary mods
 *
 * Revision 3.2  1993/03/24  16:57:37  lindner
 * Fixes for new SaveFile()
 *
 * Revision 3.1.1.1  1993/02/11  18:02:57  lindner
 * Gopher+1.2beta release
 *
 * Revision 1.4  1993/01/14  21:59:30  lindner
 * Filenames generated for zmodem now are a bit better.. should work better
 * on VMS
 *
 * Revision 1.3  1993/01/12  20:42:04  lindner
 * Added <stat.h> stuff for VMS, also changed text download for VMS from
 * cat to type
 *
 * Revision 1.2  1993/01/11  19:26:56  lindner
 * Mods to make it work under VMS
 *
 * Revision 1.1  1993/01/07  22:47:20  lindner
 * Initial revision
 *
 *
 *********************************************************************/


#include "gopher.h"
#include <limits.h>
#include "Stat.h"
#include "download.h"

#ifdef HAVE_TIME_H
#  include <time.h>
#endif /* HAVE_TIME_H */

#ifdef HAVE_UNISTD_H
#  include <unistd.h>
#endif /* HAVE_UNISTD_H */

#ifdef HAVE_SYS_PARAM_H
#  include <sys/param.h>
#endif

#include "fileio.h"		/* For FIOsystem() */

static const char *const DLnames[] = {
     "Zmodem",
     "Ymodem",
     "Xmodem-1K",
     "Xmodem-CRC",
     "Kermit",
     "Text",
     NULL
     };

static const char *const DLcmds[] = { /* Cmds for ascii files: FILE */
     "sz ",
     "sb ",
     "sx -k ",
     "sx ",
     "kermit -q -s ",
#ifdef VMS
     "type ",
#else
     "cat -v ",
#endif
     NULL
     };

static const char *const DLcmdB[] = {     /* Cmds for binary files */
     "sz ",
     "sb ",
     "sx -k ",
     "sx ",
     "kermit -q -i -s ",
#ifdef VMS
     "dump ",
#else
     "cat -v ",
#endif
     NULL
     };

/*
 * Return the name of the working directory, or NULL if we can't get it.  The
 * caller frees it.
 */

static char *
Current_dir(void)
{
#ifdef HAVE_GETCWD
     size_t size = 256;
     char   *dir = NULL;

     for (;;) {
	  dir = STRalloc(dir, size);
	  if (getcwd(dir, size) != NULL)
	       return(dir);
	  if (errno != ERANGE || size > (size_t) INT_MAX / 2) {
	       free(dir);
	       return(NULL);
	  }
	  size *= 2;
     }
#else
#ifdef HAVE_GET_CURRENT_DIR_NAME
     return(get_current_dir_name());
#else
     char *dir = STRalloc(NULL, MAXPATHLEN + 2);

     if (getwd(dir) == NULL) {
	  free(dir);
	  return(NULL);
     }
     return(dir);
#endif /* HAVE_GET_CURRENT_DIR_NAME */
#endif /* HAVE_GETCWD */
}

/*
 * Change to the directory cwd and free cwd
 */

static void
Restore_cwd(char *cwd)
{
     if (cwd != NULL && chdir(cwd) != 0)
	  CursesErrorMsg("Can't change to the previous directory");

     free(cwd);
}

void
Download_file(GopherObj *gs)
{
     int    choice;
     char   tmpfilename[512], *cp;
     const char *name;
     char   *args[2];
     char   *curcwd;
     time_t start, end;
     struct stat buf;

     switch (GSgetType(gs)) {
     case A_DIRECTORY:
     case A_CSO:
     case A_ERROR:
     case A_INDEX:
     case A_TELNET:
     case A_TN3270:
     case A_INFO:
     case A_APP:
	  CursesErrorMsg(Gtxt("Sorry, can't download that!",150));
	  return;
     }

     choice = CURChoice(CursesScreen, DisplayedTitle(gs), DLnames, 
			Gtxt("Choose a download method",74), -1);
     
     if (choice == -1)
	  return;
     
     
     /*** Get a reasonable tmp file name ***/
     name = GSgetPath(gs);
     if (name != NULL)
	  name = strrchr(name, '/');
     if (name != NULL)
	  cp = LocalName(name + 1, HostCharset(gs));
     else
	  cp = LocalName(DisplayedTitle(gs), NULL);
     snprintf(tmpfilename, sizeof(tmpfilename), "%s", cp);
     free(cp);

#ifdef VMS
     VMSfile(tmpfilename);
#else
     UNIXfile(tmpfilename);
#endif

     for (cp=tmpfilename; *cp != '\0'; cp++) {
	  switch (*cp) {
	  case ' ':
	  case '\"':
	  case '\'':
	  case '(':
	  case ')':
	       *cp = '_';
	  }
     }

     curcwd = Current_dir();
     if (curcwd == NULL) {
	  CursesErrorMsg("Can't find the current directory");
	  return;
     }

#ifdef VMS
     if (chdir("SYS$SCRATCH")!=0) {
	  CursesErrorMsg(Gtxt("Can't write to SYS$SCRATCH!",69));
	  free(curcwd);
	  return;
     }
#else
     if (chdir("/tmp")!=0) {
	  CursesErrorMsg(Gtxt("Can't write to the /tmp directory!",70));
	  free(curcwd);
	  return;
     }
#endif

     /** Make sure we don't overwrite an existing file ... **/
     while (stat(tmpfilename, &buf) == 0) {
	  size_t len = strlen(tmpfilename);

	  if (len + sizeof("-1") > sizeof(tmpfilename)) {
	       CursesErrorMsg(Gtxt("File didn't transfer successfully",88));
	       Restore_cwd(curcwd);
	       return;
	  }
	  snprintf(tmpfilename + len, sizeof(tmpfilename) - len, "-1");
     }

     /*** Retrieve the file ***/
     Save_file(gs, tmpfilename, NULL);

     /*** Check to see which method they're using to download ***/
     
     if (stat(tmpfilename, &buf) < 0) {
	  CursesErrorMsg(Gtxt("File didn't transfer successfully",88));
	  Restore_cwd(curcwd);
	  return;
     }

     /*** Now start the download ... ***/
     args[0] = tmpfilename;
     args[1] = NULL;
     
     CURexit(CursesScreen);

     printf(Gtxt(" Downloading %d bytes",233), (int)buf.st_size);
     printf(Gtxt("    1200bps: %d minutes\n",234),
            (int) (buf.st_size/(120*60)));
     printf(Gtxt("    2400bps: %d minutes\n",235),
            (int) (buf.st_size/(240*60)));
     printf(Gtxt("   14400bps: %d minutes\n\n",236),
            (int) (buf.st_size/(1440*60)));

     if (choice == 5) {
	  fputs(Gtxt("Start your capture now...\n\n",171), stdout);
	  fputs(Gtxt("Press <RETURN> when you're ready\n",121), stdout);
	  fflush(stdout);
	  getchar();
     } else {
	  fputs(Gtxt("Start your download now...\n",172), stdout);
	  fflush(stdout);
     }

     start = time(NULL);

     if (FIOsystemargs(GSisText(gs, NULL) ? DLcmds[choice] : DLcmdB[choice],
		       NULL, args))
	  fputs(Gtxt("\nDownload could not be completed, sorry... \n",
		     183), stdout);
     else {
	  end = time(NULL);
	  if (end == start)
	       end++;
     
	  printf(Gtxt("\nDownload Complete. %d total bytes, %d bytes/sec\n",182),
		 (int)buf.st_size, (int) (buf.st_size / (end - start)));
     }

     unlink(tmpfilename);
     fputs(Gtxt("Press <RETURN> to continue",120), stdout);
     fflush(stdout);
     getchar();
     CURenter(CursesScreen);
     Restore_cwd(curcwd);
}

#ifndef VMS
#include "Dirent.h"

void
BuiltinDownload(char *dirname)
{
     char **names;
     DIR  *thedir;
     struct dirent *entry = NULL;
     struct stat buf;
     int fcount=0, choice;
     String *path;
     char *cwd;
     GopherObj *gs;

     if (dirname == NULL || chdir(dirname) < 0 ||
	 (thedir = opendir(".")) == NULL) {
	  CursesErrorMsg("Cannot Open the directory");
	  return;
     }

     names = (char **) STRalloc(NULL, sizeof(char *));

     for (entry = readdir(thedir); entry != NULL; entry = readdir(thedir)) {

	  if (*(entry->d_name) ==  '.' || stat(entry->d_name, &buf) < 0 ||
	      S_ISDIR(buf.st_mode))
	       continue;

	  /* Leave room for the NULL at the end */
	  names = (char **) STRalloc((char *) names,
				     ((size_t) fcount + 2) * sizeof(char *));
	  names[fcount++] = STRdupl(entry->d_name);
     }
     closedir(thedir);

     names[fcount] = NULL;
     choice = CURChoice(CursesScreen, "Choose a File to Download",
			(const char *const *) names,
			"Choose a File to Download", 0);

     if (choice != -1) {
	  cwd = Current_dir();
	  if (cwd == NULL)
	       CursesErrorMsg("Can't find the current directory");
	  else {
	       path = STRnew();
	       STRset(path, cwd);
	       STRcat(path, "/");
	       STRcat(path, names[choice]);
	       free(cwd);

	       gs = GSnew();
	       GSplusnew(gs);
	       GSsetPath(gs, names[choice]);
	       GSsetLocalFile(gs, STRget(path));
	       GSsetLocalView(gs, "application/octet-stream");
	       GSsetTitle(gs, names[choice]);
	       GSsetType(gs, '9');
	       GSaddView(gs, "application/octet-stream", "", 0);
	       Download_file(gs);
	       GSsetLocalFile(gs, NULL);
	       GSdestroy(gs);
	       STRdestroy(path);
	  }
     }

     for (fcount = 0; names[fcount] != NULL; fcount++)
	  free(names[fcount]);
     free(names);
}
#else
void
BuiltinDownload(void)
{
     ;
}
#endif     
