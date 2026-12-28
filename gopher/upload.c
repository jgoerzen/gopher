#include "gopher.h"
#include "fileio.h"
#include <limits.h>
#ifdef VMS
#include <stat.h>
#else
#include <sys/stat.h>
#endif

#ifdef HAVE_TIME_H
#  include <time.h>
#endif /* HAVE_TIME_H */

static const char *const DLnames[] = {
     "Zmodem",
     "Ymodem",
     "Xmodem-CRC",
     "Kermit",
     "Text",
     "WRQ - Reflection",
     NULL
};

static const char *const textorbin[] = {
     "Binary",
     "ASCII",
     NULL
	 
};

static const char *const ULtextcmds[] = {
     "rz ",
     "rb -a ",
     "rx -ac ",
     "kermit -q -r ",
     "false ",
     "unixlnk2 ",
     NULL
};

static const char *const ULbincmds[] = {
     "rz -b ",
     "rb ",
     "rx ",
     "kermit -q -r -i ",
     "false ",
     "unxlink2 ",
     NULL
};


/* Return n, or INT_MAX if n does not fit in an int. */
static int
clamp_int(off_t n)
{
     return (n > (off_t) INT_MAX) ? INT_MAX : (int) n;
}

/*
 * Show the form ulmenu of BuiltinUploadfile(), and run the upload that the
 * user picks
 */

static void
Uploadform(Requestitem **ulmenu)
{
     char    *filename = ulmenu[4]->stowage;
     boolean istext;
     int     ulprotocol;
     const char *command;
     char    *args[2];
     boolean iszmodem;
     time_t  start, end, elapsed;
     struct stat buf;

     if (!CURrequester(CursesScreen, "Upload File", ulmenu)) {
	  ulprotocol = ulmenu[2]->chooseitem;
	  istext     = ulmenu[3]->chooseitem;
	  iszmodem   = (ulprotocol == 0);

	  if (!iszmodem && filename[0] == '\0') {
	       CursesErrorMsg("You must supply a filename");
	       return;
	  }
	  
	  /* The program would take this as an option */
	  if (!iszmodem && filename[0] == '-') {
	       CursesErrorMsg("The file name can't start with \"-\"");
	       return;
	  }

	  command = istext ? ULtextcmds[ulprotocol] : ULbincmds[ulprotocol];
	  args[0] = iszmodem ? NULL : filename;
	  args[1] = NULL;

	  CURexit(CursesScreen);
	  start = time(NULL);

	  if (ulprotocol == 4) { /* Text */
	       FileIO *fio;
	       char inputline[256];
	       
	       printf("Send your text now, enter CTRL-D or a single period to complete upload\n");
	       fio = FIOopenUFS(filename, O_WRONLY|O_CREAT, 0600);
	       if (fio == NULL) {
		    printf("Couldn't open the file %s for writing\n", filename);
		    CURenter(CursesScreen);
		    return;
	       }
	       while(fgets(inputline,sizeof(inputline), stdin)) {
		    ZapCRLF(inputline);
		    if (strcmp(inputline, ".") == 0) 
			 break;
		    FIOwritestring(fio, inputline);
	       }
	       FIOclose(fio);
	  } else {
	       printf("Executing the following command\n%s%s\n", command,
		      iszmodem ? "" : filename);

	       if (FIOsystemargs(command, NULL, args))
		    printf("Upload failed, sorry...\n");
	  }
	 
	  end = time(NULL);

	  /* Call it one second if it was faster, so we don't divide by zero */
	  elapsed = end - start;
	  if (elapsed < 1)
	       elapsed = 1;

	  if (stat(filename, &buf) < 0)
	       printf("Upload failed, try again...\n");
	  else {
	       printf(Gtxt("Upload complete. %d total bytes, %d bytes/sec\n",242),
		      clamp_int(buf.st_size),
		      clamp_int(buf.st_size / (off_t) elapsed));
	  }
	  fputs(Gtxt("Press <RETURN> to continue",120), stdout);

	  fflush(stdout);
	  getchar();
	  CURenter(CursesScreen);
     }
}


/*
 * Ask for a file name, a file type, and a protocol, and receive a file from
 * the user's terminal.
 */

void
BuiltinUploadfile(void)
{
     Requestitem *ulmenu[6];
     int i;

     ulmenu[0] = REQitemnew();
     ulmenu[0]->prompt = "Supply file information for Upload";
     ulmenu[0]->thing  = CUR_LABEL;

     ulmenu[1] = REQitemnew();
     ulmenu[1]->prompt = "";
     ulmenu[1]->thing = CUR_LABEL;
     
     ulmenu[2] = REQitemnew();
     ulmenu[2]->thing = CUR_CHOICE;
     ulmenu[2]->prompt = "Download Protocol";
     ulmenu[2]->choices = DLnames;
     ulmenu[2]->chooseitem = 0;

     ulmenu[3] = REQitemnew();
     ulmenu[3]->thing = CUR_CHOICE;
     ulmenu[3]->prompt = "Type of File";
     ulmenu[3]->choices = textorbin;
     ulmenu[3]->chooseitem = 0;

     ulmenu[4] = REQitemnew();
     ulmenu[4]->prompt = "Save file as";
     ulmenu[4]->thing = CUR_PROMPT;

     ulmenu[5] = NULL;

     Uploadform(ulmenu);

     for (i = 0; ulmenu[i] != NULL; i++) {
	  /* These are constants here, so REQitemdestroy() can't free them */
	  ulmenu[i]->prompt = NULL;
	  ulmenu[i]->choices = NULL;
	  REQitemdestroy(ulmenu[i]);
     }
}
