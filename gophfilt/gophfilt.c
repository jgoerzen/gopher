/********************************************************************
 * 
 * @(#)gophfilt.c	1.2
 *
 *********************************************************************
 * MODULE: gophfilt.c
 * Semi-traditional unix filter for gophering.
 *********************************************************************
 */

#include <stdio.h>
#include "Stdlib.h"
#include <signal.h>
#include <unistd.h>
#include "conf.h"
#include "string.h"
#include "GSgopherobj.h"

static GopherObj *Oneshot;

/* Set by timeout() if no data arrives within the time given with -T */
static volatile sig_atomic_t TimedOut = 0;

void timeout(int sig);


#ifdef VMS
int
DCLsystem(char *command)
{
    if(command && strcmp(command, ""))
        fprintf(stdout, "Cannot execute: %s\n", command);
    else
        fprintf(stdout, "Cannot spawn.\n");
    return(0);
}
#endif /* VMS */

int
main(int argc, char *argv[])
{

  int manual = 0;
  int path = 0;
  int type = 0;
  unsigned timer = 10;
  const char *host = CLIENT1_HOST;
  int port = CLIENT1_PORT;
  const char *item = "";
  int c, x = 0;
  int numread, sockfd;
  boolean eol, bol, failed;
  char buf[1024];

  /* Allocate the Gopher object structure */

  Oneshot = GSnew();

  while ((c = getopt(argc, argv, "h:s:p:i:t:T:")) != -1)
    switch (c) {
      case 's':
	port = atoi(optarg);
	manual++;
        break;
      case 'p':
        GSsetPath(Oneshot, optarg);
	manual++;
	path++;
        break;
      case 'h':
	host = optarg;
	manual++;
        break;
      case 'T':
	timer = (unsigned)atoi(optarg);
	break;
      case 't':
        GSsetType(Oneshot, *optarg);
	manual++;
	type++;
        break;
      case 'i':
	item = optarg;
	manual++;
	break;

      default:
#ifdef VMS
	fprintf(stdout, "Error in parsing command line arguments.\n");
	exit(0);
#else
	return(-1);
#endif
    }

     /**** Get a URL from the command line, if present ****/
     
     if (optind < argc && strchr(argv[optind], ':') != NULL) {

        x=GSfromURL(Oneshot, argv[optind], AFTP_HOST, AFTP_PORT, x);
	manual+=x;
	if (x & G_PATH)
	     path++;
	if (x & G_TYPE)
	     type++;
        if (x & G_HOST)
	     host = GSgetHost(Oneshot);
	if (x & G_PORT)
	     port = GSgetPort(Oneshot);
     }

    /* Set the port to either the default or one provided */

    GSsetPort(Oneshot, port);
    GSsetHost(Oneshot, host);

    /* See if the minimum stuff was provided */

    if (manual && (!path || !type)) {
#ifdef VMS
      fprintf(stdout,
              "Manual operation and insufficient parameters were provided.\n");
      exit(0);
#else
      return(-2);		/* error if not */
#endif
    }

  /* Get the selector item from stdin if not already filled in by hand */

  if (!manual) {
    if (GSfromNet(Oneshot, 0) < 0) {
      /* Error if cannot get it */
#ifdef VMS
      fprintf(stdout,
      	      "Piped operation and unable to read selector from stdin.\n");
      exit(0);
#else
      return(-3);
#endif
    }
  }

   /** Get the kind of file from the first character **/
   /** Filter out files that we can't deal with **/

   switch (GSgetType(Oneshot)) {
     case A_FILE:
     case A_DIRECTORY:
     case A_MACHEX:
     case A_PCBIN:
     case A_CSO:
     case A_INDEX:
     case A_SOUND:
     case A_UNIXBIN:
     case A_GIF:
     case A_HTML:
     case A_MIME:
     case A_IMAGE:
       break;
     default:
#ifdef VMS
       fprintf(stdout, "Unsupported item type requested.\n");
       exit(0);
#else
       return(-4);  
#endif
     }
     

     /* Connect to the specified server */
     if ((sockfd = GSconnect(Oneshot)) <0) {
#ifdef VMS
	  fprintf(stdout,
	        "Unable to connect to specified host and port combination.\n");
	  exit(0);
#else
	  return(-5);
#endif
     }

     /** Send out the request **/

     /* Send a plain Gopher request, even for a Gopher+ item */
     GSsetGplus(Oneshot, FALSE);
     GStransmit(Oneshot, sockfd, (*item != '\0') ? item : NULL, NULL, NULL);

     /* Set an alarm in case we get nothing */

#ifdef VMS
     (void)signal(SIGALRM, timeout);
#else
     {
	  /* No SA_RESTART, so that SIGALRM makes a blocked read() fail */
	  struct sigaction sa;

	  memset(&sa, 0, sizeof(sa));
	  sa.sa_handler = timeout;
	  sigemptyset(&sa.sa_mask);
	  sa.sa_flags = 0;
	  (void)sigaction(SIGALRM, &sa, NULL);
     }
#endif
     (void)alarm(timer);
	  
     switch (GSgetType(Oneshot)) {

     case A_FILE:		/* contents of a plain file */
     case A_DIRECTORY:		/* listing of a directory  */
     case A_MACHEX:		/* results of a search */
     case A_INDEX:
	  /* Text ends with a lonesome '.' on a line */
	  bol = TRUE;
	  /* The timeout is only for reading, so stop the alarm to write */
	  while (!TimedOut && !ferror(stdout) &&
		 readtext(sockfd, buf, sizeof(buf), &eol) > 0) {
	       (void)alarm((unsigned)0);
	       if (bol && *buf == '.' && *(buf+1) == '\0')
		    break;
	       fputs(buf, stdout);
	       if (eol)
		    putc('\n', stdout);
	       bol = eol;
	       if (!TimedOut)
		    (void)alarm(timer);
	  }
	  (void)alarm((unsigned)0);
	  if (!bol)
	       putc('\n', stdout);

	  break;
	  
     case A_SOUND:		/* Binary stuff */
     case A_IMAGE:
     case A_GIF:
     case A_UNIXBIN:
     case A_PCBIN:
	  /* Binary stuff we just read til it's gone */
	  while (!TimedOut && !ferror(stdout) &&
		 (numread = readn(sockfd, buf, sizeof buf)) > 0) {
	       (void)alarm((unsigned)0);
	       fwrite(buf, (size_t) numread, 1, stdout);
	       if (!TimedOut)
		    (void)alarm(timer);
	  }
	  break;
     }

     close(sockfd);
     (void)alarm((unsigned)0);

     /* Some errors only show up when the rest of the buffer is written */
     failed = ferror(stdout) != 0;
     if (fclose(stdout) != 0)
	  failed = TRUE;
     if (failed) {
#ifdef VMS
	  fprintf(stderr, "Error encountered writing to stdout.\n");
	  exit(0);
#else
	  return(-6);
#endif
     }
#ifdef VMS
     exit(1);
#else
     return(TimedOut ? -7 : 0);
#endif
}
/*SUBTTL timeout() - Alarm expired while awaiting data */
/*
 * The SIGALRM handler.  This makes a blocked read() fail, and main() writes
 * whatever arrived and returns -7 (on VMS, it exits here).
 */
void timeout(int sig)
{
#ifdef VMS
  fprintf(stdout, "Timeout occurred while waiting for more data.\n");
  exit(0);
#else
  TimedOut = 1;
#endif
}
