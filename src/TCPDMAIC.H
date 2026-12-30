/***************************************************************************
 *                                                                         *
 *   TCPDMAIC.H                                                            *
 *                                                                         *
 *   Vircom DMA Client for ICO: constants and structures.                  *
 *                                                                         *
 ***************************************************************************/

#ifndef __TCPDMAIC_H
#define __TCPDMAIC_H

#define DMAPORT     999            /* TCP port of a DMA server             */
#define DMASIZ      2048           /* size of the send buffer              */
#define HSTSIZ      256            /* maximum size of a host name          */
#define PWDSIZ      16             /* maximum size of the DMA password     */
#define PAGSIZ      64             /* maximum size of a page and its #desc */
#define MAXRUI      26             /* longest User-ID that takes a suffix  */
#define MAXLPS      3              /* number of bind retries per cycle     */
#define PRVPRT      1023           /* highest privileged local port        */
#define PRVEND      512            /* first port below the range tried     */

                                   /* substates besides the prompt numbers */
#define DMAWAIT     -1             /*   wait for output to finish          */
#define DMAEXIT     -2             /*   leave the DMA client               */
#define BNDNEXT     -3             /*   try to bind the next local port    */
#define DSCTMO      (5*16)         /* wait up to 5 sec for output to finish*/

                                   /* first byte from client and server    */
#define DMAHELLO    "\xB0"         /*   hello, as sent                     */
#define DMAACK      0xB0           /*   hello, as received                 */
#define REPSIZ      14             /* size of the server's reply           */
#define REPMRK      '*'            /* marks both ends of the server's id   */
                                   /* bytes with which a server sets mode  */
#define SETASCII    0x90           /*   line mode, echo and edit here      */
#define SETBINARY   0x91           /*   binary                             */
#define SETPERMBIN  0x92           /*   binary for good                    */

                                   /* reason codes shown with DMAREJ2      */
#define REJSIZE     2              /*   reply has the wrong size           */
#define REJMARK     3              /*   reply is not marked as an id       */
#define REJCOPY     4              /*   same id at two addresses           */

                                   /* how keystrokes are passed            */
#define PERMBIN     0              /*   as binary, for good                */
#define BINARY      1              /*   as binary                          */
#define ASCII       2              /*   line by line                       */

                                   /* who echoes                           */
#define ECHODFT     0              /*   the server's own default           */
#define ECHOSUB     1              /*   the sub-BBS                        */
#define ECHOMAIN    2              /*   the master BBS                     */

#define SFXNONE     '0'            /* no suffix                            */
#define SFXBAD      0xFF           /* suffix out of range                  */

struct dmainf {                    /* DMA session (in the VDA)             */
     CHAR luserid[UIDSIZ];         /*   local User-ID                      */
     CHAR ruserid[HSTSIZ];         /*   User-ID on the sub-BBS             */
     CHAR host[HSTSIZ];            /*   IP address of the sub-BBS          */
     CHAR buffer[DMASIZ];          /*   data waiting to be sent            */
     INT rcvwin;                   /*   receive window size                */
     INT sockt;                    /*   socket (-1=none)                   */
     UINT rport;                   /*   remote port (not used)             */
     UINT lport;                    /*   local port (0=any)                 */
     UINT bufcnt;                  /*   number of bytes in buffer          */
     USHORT sttime;                /*   start of the current wait          */
     USHORT inptim;                /*   time of the last keystroke         */
     ULONG tckonl;                 /*   time of connection                 */
     ULONG byttfc;                 /*   bytes sent and received            */
     CHAR page[PAGSIZ];            /*   page to run, with optional #desc   */
     CHAR passwd[PWDSIZ];          /*   DMA password                       */
     CHAR suffix;                  /*   User-ID suffix (128+n for 10-127)  */
     CHAR autolof:1;               /*   log off when leaving the page?     */
     CHAR autospc:1;               /*   special commands off on arrival?   */
     CHAR echo:2;                  /*   ECHODFT, ECHOSUB, ECHOMAIN         */
     CHAR mode:2;                  /*   PERMBIN, BINARY, ASCII             */
     CHAR accepted:1;              /*   server has accepted the session    */
};

#define dmaptr ((struct dmainf *)vdaptr)

struct modinf {                    /* module name shown for a channel      */
     CHAR name[MNMSIZ];            /*   name (empty=use the module's own)  */
     INT state;                    /*   state in which the name holds      */
     INT substt;                   /*   substate in which the name holds   */
};

#define RGNSIZ      9              /* size of a registration number        */
#define NSERVERS    50             /* number of servers remembered         */

struct server {                    /* server that has answered before      */
     CHAR regno[RGNSIZ];           /*   its registration number            */
     INT unit;                     /*   its two-digit number               */
     ULONG addr;                   /*   its IP address                     */
};

#endif                             /* __TCPDMAIC_H                         */
