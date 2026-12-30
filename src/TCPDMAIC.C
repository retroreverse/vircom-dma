/***************************************************************************
 *                                                                         *
 *   TCPDMAIC.C                                                            *
 *                                                                         *
 *   Vircom DMA Client for ICO, version 1.02 (Worldgroup DOS and NT).      *
 *                                                                         *
 *   Passes a user on to a module page of another Worldgroup system that   *
 *   runs Vircom's DMA (Distributed MajorBBS Architecture) server, and     *
 *   relays the session.  Built along the lines of Galacticomm's Rlogin    *
 *   client (RLOGIN.C).                                                    *
 *                                                                         *
 *   Reconstructed from TCPDMAIC.DLL.  The names of the entry point, the   *
 *   messages and the text variables are the original ones.                *
 *                                                                         *
 ***************************************************************************/

#include "gcomm.h"
#include "majorbbs.h"
#include "tcpip.h"
#include "tcport.h"
#include "dmamsg.h"
#include "tcpdmaic.h"

#ifdef GCWINNT
#define PORTINUSE   47             /* (sic) not Winsock's WSAEADDRINUSE    */
#define userLingo(n) ((USHORT)usroff(n)->lingo)
#define userBaud(n) (usroff(n)->baud)
#else
#define usroff(n)   (&user[n])     /* names used by the NT headers         */
#define usrcls      class
#define btuTicker() ticker
#define PORTINUSE   EADDRINUSE
#define userLingo(n) (extoff(n)->lingo)
#define userBaud(n) (extoff(n)->baud)
#endif

VOID EXPORT init__tcpdmaic(VOID);
static GBOOL dmainp(VOID);
static GBOOL dmacall(VOID);
static VOID begcon(struct dmainf *dma);
static GBOOL sendlogon(VOID);
static VOID abtcon(VOID);
static VOID decdma(VOID);
static VOID endcon(INT msgnum,...);
static VOID fincon(VOID);
static VOID dmasts(VOID);
static VOID dmahup(VOID);
static VOID dmarcv(struct dmainf *dma);
static INT dmasbf(CHAR *bytes,INT nbytes);
static GBOOL dmasnd(struct dmainf *dma);
static INT dmadial(struct in_addr inaddr,UINT port,UINT fromport,INT *psocket);
static GBOOL oneserver(VOID);
static INT chkact(INT nusers);
static ULONG dmacrc(CHAR *bytes,INT nbytes);
UINT nextport(VOID);
static VOID setmodname(CHAR *name,INT state,INT substt);
static CHAR *tvothmod(VOID);
static CHAR *tvusrmod(VOID);
static VOID setbinary(VOID);
static VOID setascii(VOID);

struct module dmamodule={          /* module interface block               */
     "",                           /*    name used to refer to this module */
     NULL,                         /*    user logon supplemental routine   */
     dmainp,                       /*    input routine if selected         */
     dmasts,                       /*    status-input routine if selected  */
     NULL,                         /*    "injoth" routine for this module  */
     NULL,                         /*    user logoff supplemental routine  */
     dmahup,                       /*    hangup (lost carrier) routine     */
     NULL,                         /*    midnight cleanup routine          */
     NULL,                         /*    delete-account routine            */
     NULL,                         /*    finish-up (sys shutdown) routine  */
};

static INT dmastt;                 /* DMA client module state number       */
static HMCVFILE dmamb;             /* message file handle                  */
static VOID (*olddec)(VOID);       /* previous (*decusr)() vector          */
static INT rwconn;                 /* receive window for a connection      */
static INT rbempt;                 /* btuoba() value when output is empty  */
static INT dmahys;                 /* hysteresis for window growth         */
static SHORT contwt;               /* time to wait for a connection        */
static SHORT dmachg;               /* surcharge in credits per minute      */
static LONG dmakchg;               /* charge per 1K bytes of traffic       */
static CHAR **endmsgs;             /* per channel, notice of disconnection */
static GBOOL activated;            /* is the activation code good?         */
static struct modinf *modinf;      /* per channel, module name to show     */
static struct server servers[NSERVERS]; /* servers that have answered      */
static CHAR actbuf[1024];          /* work area of chkact()                */

VOID EXPORT
init__tcpdmaic(VOID)               /* initialize the DMA client            */
{
     init__tcpip();
     stzcpy(dmamodule.descrp,gmdnam("tcpdmaic.mdf"),MNMSIZ);
     dmastt=register_module(&dmamodule);
     dmamb=opnmsg("tcpdmaic.mcv");
     endmsgs=(CHAR **)alczer(nterms*sizeof(CHAR *));
     dmachg=numopt(LGNCHG,-32767,32767);
     dmakchg=lngopt(LGNKCHG,-2000000000L,2000000000L);
     contwt=numopt(CONTWT,0,2048);
     olddec=decusr;
     decusr=decdma;
     dclvda(sizeof(struct dmainf));
     activated=(chkact(255) > 0);
     rwconn=OUTSIZ/2-1;
     rbempt=OUTSIZ/2-1;
     dmahys=OUTSIZ/4;
     modinf=(struct modinf *)alczer(nterms*sizeof(struct modinf));
     register_textvar("TCP_RL_MOD",tvothmod);
     register_textvar("TCP_RL_MOD2",tvusrmod);
}

static GBOOL
dmainp(VOID)                       /* user input: usually a command string */
{
     GBOOL rc=TRUE;
     CHAR *cp;
     CHAR c;

     setmbk(dmamb);
     if (margc == 1 && sameas(margv[0],"X") && usrptr->substt != CONNED) {
          abtcon();
          return(FALSE);
     }
     if (margc == 0 && usrptr->substt >= DMAPWD && usrptr->substt <= DMAPROT
      && usrptr->substt != CONNED) {
          prfmsg(usrptr->substt);
          outprf(usrnum);
          return(TRUE);
     }
     do {
          bgncnc();
          switch (usrptr->substt) {
          case 0:
               cncchr();
               if (endmsgs[usrnum] != NULL) {
                    free(endmsgs[usrnum]);
                    endmsgs[usrnum]=NULL;
               }
               setmem(dmaptr,sizeof(struct dmainf),0);
               dmaptr->sockt=-1;
               if (!activated) {
                    prfmsg(DMANOAC);
                    rc=FALSE;
               }
               else {
                    stzcpy(dmaptr->luserid,usaptr->userid,UIDSIZ);
                    prfmsg(usrptr->substt=DMAPROT);
               }
               break;
          case DMAPROT:
               if (cncchr() == 'D') {
                    prfmsg(usrptr->substt=DMAPWD);
               }
               else {
                    prfmsg(DMAPROTW);
                    rc=FALSE;
               }
               break;
          case DMAPWD:
               stzcpy(dmaptr->passwd,cncwrd(),PWDSIZ);
               prfmsg(usrptr->substt=DMASFX);
               break;
          case DMASFX:
               cp=strupr(cncwrd());
               if (strlen(cp) == 1) {
                    dmaptr->suffix=*cp;
                    if (!(dmaptr->suffix >= 'A' && dmaptr->suffix <= 'Z')
                     && !(dmaptr->suffix >= '1' && dmaptr->suffix <= '9')) {
                         dmaptr->suffix=SFXNONE;
                    }
               }
               else if (atoi(cp) >= 10 && atoi(cp) <= 127) {
                    dmaptr->suffix=atoi(cp)+128;
               }
               else {
                    dmaptr->suffix=SFXBAD;
               }
               prfmsg(usrptr->substt=ASKHOST);
               break;
          case ASKHOST:
               cp=cncwrd();
               stzcpy(dmaptr->host,cp,HSTSIZ);
               prfmsg(usrptr->substt=ASKLOCU);
               break;
          case ASKLOCU:
               stzcpy(dmaptr->luserid,cncwrd(),UIDSIZ);
               if (dmaptr->luserid[0] == '.' || sameas(dmaptr->luserid,"%u")) {
                    stzcpy(dmaptr->luserid,usaptr->userid,UIDSIZ);
               }
               prfmsg(usrptr->substt=ASKLOGU);
               break;
          case ASKLOGU:
               stzcpy(dmaptr->ruserid,cncwrd(),UIDSIZ);
               if (dmaptr->ruserid[0] == '.' || sameas(dmaptr->ruserid,"%u")) {
                    stzcpy(dmaptr->ruserid,usaptr->userid,UIDSIZ);
               }
               prfmsg(usrptr->substt=DMAALOF);
               break;
          case DMAALOF:
               if (cncchr() == 'Y') {
                    dmaptr->autolof=TRUE;
               }
               prfmsg(usrptr->substt=DMAASOF);
               break;
          case DMAASOF:
               if (cncchr() == 'Y') {
                    dmaptr->autospc=TRUE;
               }
               prfmsg(usrptr->substt=DMAECHO);
               activated=(chkact(255) > 0);
               break;
          case DMAECHO:
               c=cncchr();
               if (c == 'Y') {
                    dmaptr->echo=ECHOSUB;
               }
               else if (c == 'O') {
                    dmaptr->echo=ECHOMAIN;
               }
               else {
                    dmaptr->echo=ECHODFT;
               }
               prfmsg(usrptr->substt=DMAMODE);
               break;
          case DMAMODE:
               c=cncchr();
               if (c == 'A') {
                    dmaptr->mode=ASCII;
                    prfmsg(usrptr->substt=DMAPAGE);
               }
               else if (c == 'B') {
                    dmaptr->mode=BINARY;
                    prfmsg(usrptr->substt=DMAPAGE);
               }
               else if (c == 'P') {
                    dmaptr->mode=PERMBIN;
                    prfmsg(usrptr->substt=DMAPAGE);
               }
               else {
                    prfmsg(DMAMODE);
               }
               break;
          case DMAPAGE:
               stzcpy(dmaptr->page,cncall(),PAGSIZ);
               if (strlen(dmaptr->page) == 0) {
                    stzcpy(dmaptr->page,"N/A",PAGSIZ);
               }
               dmaptr->lport=0;
               if (dmacall()) {
                    prfmsg(CONNING);
                    btuinj(usrnum,CYCLE);
                    rc=TRUE;
               }
               else {
                    usrptr->substt=DMAEXIT;
                    rc=FALSE;
               }
               break;
          case CONNED:
               if (!(usrptr->flags&INJOIP) && dmaptr->accepted) {
                    if (inplen > 0) {
                         dmasbf(input,inplen);
                    }
                    dmasbf("\r",1);
                    dmasnd(dmaptr);
               }
               return(rc);
          case CONNING:
               abtcon();
               prfmsg(CONABE);
          case DMAEXIT:
               cncall();
               setmodname(NULL,0,0);
               rc=FALSE;
               break;
          }
     } while (!endcnc());
     outprf(usrnum);
     rstmbk();
     return(rc);
}

static GBOOL
dmacall(VOID)                      /* try to connect to the DMA server     */
{                                  /* returns 1=working 0=problem reported */
     INT rc;
     struct in_addr inaddr;

     inaddr.s_addr=inet_addr(dmaptr->host);
     switch (rc=dmadial(inaddr,htons(DMAPORT),dmaptr->lport,&dmaptr->sockt)) {
     case DLERRB:
          if (tcpip_errno == PORTINUSE) {
               usrptr->substt=BNDNEXT;
               return(TRUE);
          }
          else {
               prfmsg(BINDERR,tcpip_errno,strerror(tcpip_errno));
          }
          break;
     case DLERRS:
          prfmsg(SOCKERR,tcpip_errno,strerror(tcpip_errno));
          break;
     case DLERRI:
          prfmsg(IOCLERR,tcpip_errno,strerror(tcpip_errno));
          break;
     case DLCNOW:
     case DLCING:
          setrcvwin(dmaptr->sockt,dmaptr->rcvwin=rwconn);
          sktnfy(TNFCONN,dmaptr->sockt,begcon,dmaptr,usrnum);
          usrptr->substt=CONNING;
          dmaptr->sttime=btuTicker();
          return(TRUE);
     case DLERRC:
          prfmsg(CONNERR,rc,tcpip_errno,strerror(tcpip_errno));
          break;
     default:
          prfmsg(UNKNOWN,rc,tcpip_errno,strerror(tcpip_errno));
          break;
     }
     dmaptr->sockt=-1;
     return(FALSE);
}

static VOID
begcon(                            /* the connection has begun             */
struct dmainf *dma)
{
     INT sktmp;

     if (btuoba(usrnum) != OUTSIZ-1) {
          return;
     }
     dma->tckonl=lngtck;
     dma->byttfc=0L;
     btubsz(usrnum,OUTSIZ/2,OUTSIZ/2);
     setmbk(dmamb);
     usrptr->substt=CONNED;
     prfasc(CONNED);
     if (dma->mode != ASCII) {
          setbinary();
     }
     btutsw(usrnum,0);
     sktmp=dma->sockt;
     if (!sendlogon() || dma->sockt == -1) {
          prfmsg(CONNRFSD);
          usrptr->substt=DMAEXIT;
          btuinj(usrnum,CRSTG);
          fincon();
          if (sktmp != -1) {
               sktcnc(TNFCONN,sktmp);
          }
     }
     else {
          sktnfy(TNFRECV,dma->sockt,dmarcv,dma,usrnum);
          sktcnc(TNFCONN,dma->sockt);
     }
     outprf(usrnum);
     clrprf();
     rstmbk();
}

static CHAR logfmt[]=              /* what the server is told of the user  */
     "RLID=%s\r\n"
     "RUID=%s\r\n"
     "LUID=%s\r\n"
     "NAME=%s\r\n"
     "SEX_=%c\r\n"
     "AGE_=%d\r\n"
     "SYST=%d\r\n"
     "LING=%u\r\n"
     "BAUD=%ld\r\n"
     "ANSI=%d\r\n"
     "SCNW=%d\r\n"
     "SCNB=%d\r\n"
     "SCNF=%d\r\n"
     "FLAG=%d\r\n"
     "CLAS=%s\r\n"
     "PAGE=%s\r\n"
     "REGN=%s\r\n"
     "AUTO=%d\r\n"
     "TIME=%s\r\n"
     "SUFX=%c\r\n"
     "CRDT=%u\r\n";                /* (sic) no value is passed for this one*/

static UINT lastport=PRVPRT;       /* local port given out last            */
static CHAR *ownkey="$$majortcpip$$";

static GBOOL
sendlogon(VOID)                    /* send hello and user information      */
{                                  /* returns 0=could not                  */
     GBOOL rc;
     CHAR *page,*desc;
     INT chksum,i;

     dmasbf(DMAHELLO,1);
     rc=dmasnd(dmaptr);
     rc=(rc >= 0);
     if (rc) {
          page=spr("%s",dmaptr->page);
          desc=strchr(page,'#');
          if (desc != NULL) {
               if (desc != page) {
                    desc--;
               }
               *desc='\0';
          }
          if (strlen(dmaptr->ruserid) > MAXRUI) {
               setmbk(dmamb);
               prfmsg(DMASFXE,MAXRUI);
               rstmbk();
               outprf(usrnum);
               clrprf();
          }
          sprintf(vdatmp,logfmt,
                  usaptr->userid,
                  dmaptr->ruserid,
                  dmaptr->luserid,
                  usaptr->usrnam,
                  usaptr->sex ? usaptr->sex : 'M',
                  usaptr->age,
                  usaptr->systyp,
                  userLingo(usrnum),
                  userBaud(usrnum),
                  usaptr->ansifl,
                  usaptr->scnwid,
                  usaptr->scnbrk,
                  usaptr->scnfse,
                  usaptr->flags,
                  usaptr->curcls,
                  strupr(page),
                  bturno,
                  dmaptr->autospc+(dmaptr->autolof<<1)+(dmaptr->echo<<2)
                   +(dmaptr->mode<<4),
                  nctime(now()),
                  dmaptr->suffix);
          chksum=0;
          for (i=0 ; i < strlen(vdatmp) ; i++) {
               if (vdatmp[i] != '\n' && vdatmp[i] != '\r') {
                    chksum+=vdatmp[i];
               }
          }
          for (i=0 ; i < strlen(dmaptr->passwd) ; i++) {
               chksum*=dmaptr->passwd[i];
          }
          strcat(vdatmp,spr("CFRM=%d\r\n",chksum));
          dmasbf(vdatmp,strlen(vdatmp));
          rc=dmasnd(dmaptr);
          rc=(rc >= 0);
     }
     return(rc);
}

static VOID
abtcon(VOID)                       /* close the connection, if any         */
{
     if (dmaptr->sockt != -1) {
          tfcchg(dmaptr->byttfc,dmakchg);
          clsskt(dmaptr->sockt);
          dmaptr->sockt=-1;
     }
}

static VOID
decdma(VOID)                       /* charge for time in the DMA client    */
{
     if (decusp->usrcls == ACTUSR && decusp->state == dmastt) {
          deccst+=(dmachg>>2)+((decusp->minut4&3) < (dmachg&3));
     }
     (*olddec)();
}

static VOID
endcon(                            /* end the connection                   */
INT msgnum,                        /*   notice to the user                 */
...)                               /*   its parameters                     */
{
     va_list args;
     CHAR *stg;

     abtcon();
     dmaptr->bufcnt=0;
     setmbk(dmamb);
     stg=getmsg(msgnum);
     rstmbk();
     va_start(args,msgnum);
     vsprintf(vdatmp,stg,args);
     va_end(args);
     endmsgs[usrnum]=alcdup(vdatmp);
     usrptr->substt=DMAWAIT;
     dmaptr->sttime=btuTicker();
}

static VOID
fincon(VOID)                       /* give the channel back to the BBS     */
{
     btubsz(usrnum,INPSIZ,OUTSIZ);
     if (dmaptr->mode != ASCII) {
          setascii();
     }
     else {
          btutsw(usrnum,usaptr->scnwid);
     }
     echon();
     usrptr->flags&=~NOINJO;
}

static VOID
dmasts(VOID)                       /* status handler                       */
{
     INT nroom,nactual;
     USHORT now;
     INT i;
     GBOOL abt,abterr=FALSE,more=TRUE;

     if (status == RELOG && usrptr->state == dmastt) {
          abtcon();
          fincon();
          dfsthn();
     }
     if (status != CYCLE) {
          dfsthn();
          return;
     }
     switch (usrptr->substt) {
     case BNDNEXT:
          setmbk(dmamb);
          clrprf();
          for (i=0 ; i < MAXLPS ; i++) {
               if (--dmaptr->lport == 0) {
                    abterr=TRUE;
                    break;
               }
               else if ((abt=dmacall()) == TRUE && dmaptr->sockt >= 0) {
                    abterr=FALSE;
                    break;
               }
               else if (!abt) {
                    abterr=TRUE;
                    break;
               }
          }
          outprf(usrnum);
          rstmbk();
          if (abterr) {
               more=FALSE;
               usrptr->substt=DMAEXIT;
               btuinj(usrnum,CRSTG);
          }
          break;
     case CONNING:
          if (contwt > 0 && btuTicker()-dmaptr->sttime > contwt) {
               endcon(CONTMO,contwt);
          }
          break;
     case CONNED:
          now=btuTicker();
          if (dmaptr->mode != ASCII
           && (nroom=DMASIZ-dmaptr->bufcnt) > 0
           && (nactual=btuica(usrnum,dmaptr->buffer+dmaptr->bufcnt,nroom)) > 0) {
               dmaptr->inptim=now;
               if (nactual > 0) {
                    dmasbf(dmaptr->buffer,nactual);
               }
               if (dmaptr->bufcnt > 0) {
                    dmasnd(dmaptr);
               }
          }
          else if (dmaptr->mode != ASCII) {
               actdet=0;
          }
          rwnadj(dmaptr->sockt,rwconn,btuoba(usrnum),dmahys,&dmaptr->rcvwin);
          break;
     case DMAWAIT:
          if (btuoba(usrnum) >= rbempt || btuTicker()-dmaptr->sttime > DSCTMO) {
               fincon();
               if (endmsgs[usrnum] != NULL) {
                    prf("%s",endmsgs[usrnum]);
                    free(endmsgs[usrnum]);
                    endmsgs[usrnum]=NULL;
               }
               else {
                    prf("");
               }
               outprf(usrnum);
               usrptr->substt=DMAEXIT;
               btuinj(usrnum,CRSTG);
               more=FALSE;
          }
          break;
     default:
          more=FALSE;
          break;
     }
     if (more) {
          btuinj(usrnum,CYCLE);
     }
}

static VOID
dmahup(VOID)                       /* hangup                               */
{
     if (usrptr->state == dmastt) {
          abtcon();
     }
     if (endmsgs[usrnum] != NULL) {
          free(endmsgs[usrnum]);
          endmsgs[usrnum]=NULL;
     }
}

static VOID
dmarcv(                            /* the server has sent something        */
struct dmainf *dma)
{
     INT nroom,nactual;
     INT i,bol;
     CHAR *cp;

     nroom=btuoba(usrnum);
     if (nroom > vdasiz) {
          nroom=vdasiz;
     }
     if (dma->mode == ASCII && (btuibw(usrnum) != 0 || nroom < OUTSIZ/2-10)
      && dma->accepted) {
          nroom=0;                 /* user is typing, or output is backed up*/
     }
     rwnmgr(dma->sockt,nroom,&dma->rcvwin);
     if (nroom == 0) {
          actdet=0;
          return;
     }
     if ((nactual=recv(dma->sockt,vdatmp,nroom,0)) < 0) {
          if (tcpip_errno == ECONNRESET) {
               endcon(SVRDISC);
          }
          else {
               endcon(RCVERR,tcpip_errno,strerror(tcpip_errno));
          }
     }
     else if (nactual == 0) {
          endcon(SVREND);
     }
     else {
          dma->byttfc+=nactual;
          if (!dma->accepted) {
               if (vdatmp[0] != DMAACK) {
                    endcon(DMAREJ);
               }
               else if (nactual != REPSIZ) {
                    endcon(DMAREJ2,REJSIZE);
               }
               else if (vdatmp[1] != REPMRK || vdatmp[REPSIZ-1] != REPMRK) {
                    endcon(DMAREJ2,REJMARK);
               }
               else if (!oneserver()) {
                    endcon(DMAREJ2,REJCOPY);
               }
               else {
                    dma->accepted=TRUE;
                    cp=strchr(dma->page,'#');
                    if (cp != NULL) {
                         setmodname(cp+1,dmastt,CONNED);
                    }
               }
               return;
          }
          if (dma->mode != PERMBIN) {
               for (i=0 ; i < nactual ; i++) {
                    if (vdatmp[i] == SETASCII) {
                         dma->mode=ASCII;
                         setascii();
                         vdatmp[i]='\0';
                    }
                    else if (vdatmp[i] == SETBINARY) {
                         dma->mode=BINARY;
                         setbinary();
                         vdatmp[i]='\0';
                    }
                    else if (vdatmp[i] == SETPERMBIN) {
                         dma->mode=PERMBIN;
                         setbinary();
                         vdatmp[i]='\0';
                    }
               }
          }
          if (dma->mode != ASCII) {
               btuxct(usrnum,nactual,vdatmp);
          }
          else {
               bol=0;
               for (i=0 ; i < nactual ; i++) {
                    if (vdatmp[i] == '\n') {
                         vdatmp[i]='\0';
                         if (i > 0) {
                              btuxmt(usrnum,vdatmp+bol);
                         }
                         bol=i+1;
                    }
               }
               if (bol <= nactual) {
                    vdatmp[nactual]='\0';
                    btuxmt(usrnum,vdatmp+bol);
               }
          }
          if (dma->bufcnt > 0) {
               dmasnd(dma);
          }
     }
}

static INT
dmasbf(                            /* put bytes into the send buffer       */
CHAR *bytes,
INT nbytes)
{                                  /* returns the number that went in      */
     INT nbuf;

     if ((nbuf=min(DMASIZ-dmaptr->bufcnt,nbytes)) > 0) {
          movmem(bytes,dmaptr->buffer+dmaptr->bufcnt,nbuf);
          dmaptr->bufcnt+=nbuf;
     }
     else {
          nbuf=0;
     }
     return(nbuf);
}

static GBOOL
dmasnd(                            /* try to send the buffer to the server */
struct dmainf *dma)
{                                  /* returns 1=not done 0=done -1=error   */
     INT rc,result=-1;

     if (dma->sockt != -1) {
          result=sndmgr(dma->buffer,&dma->bufcnt,dma->sockt);
     }
     switch (result) {
     case -1:
          endcon(SNDERR,tcpip_errno,strerror(tcpip_errno));
          rc=-1;
          break;
     case 0:
          sktcnc(TNFSEND,dma->sockt);
          rc=0;
          break;
     case 1:
          sktnfy(TNFSEND,dma->sockt,(VOID (*)())dmasnd,dma,usrnum);
          rc=1;
          break;
     }
     dmaptr->byttfc+=sndact;
     return(rc);
}

static INT
dmadial(                           /* start a TCP connection               */
struct in_addr inaddr,             /*   host IP address                    */
UINT port,                         /*   port number (network byte order)   */
UINT fromport,                     /*   local port number (0=any)          */
INT *psocket)                      /*   where to store the socket          */
{                                  /* returns DLxxxx values in TCPIP.H     */
     INT on=1;
     struct sockaddr_in myaddr,rhaddr;

     if (*psocket >= 0 && *psocket < NUMSOCKETS) {
          clsskt(*psocket);
     }
     if ((*psocket=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)) == -1) {
          return(DLERRS);
     }
     setsndwin(*psocket,sndwin);
     setrcvwin(*psocket,rcvwin);
     myaddr.sin_port=htons(fromport);
     myaddr.sin_addr.s_addr=ipaddrb;
     myaddr.sin_family=AF_INET;
     setmem(myaddr.sin_zero,sizeof(myaddr.sin_zero),0);
     if (bind(*psocket,(struct sockaddr *)&myaddr,sizeof(myaddr)) == -1) {
          clsskt(*psocket);
          *psocket=-1;
          return(DLERRB);
     }
     nonblock(*psocket);
     if (setsockopt(*psocket,SOL_SOCKET,SO_REUSEADDR,(CHAR *)&on,sizeof(on))
                                                                      == -1) {
          clsskt(*psocket);
          *psocket=-1;
          return(DLERRR);
     }
     rhaddr.sin_addr.s_addr=inaddr.s_addr;
     rhaddr.sin_port=port;
     rhaddr.sin_family=AF_INET;
     setmem(rhaddr.sin_zero,sizeof(rhaddr.sin_zero),0);
     if (connect(*psocket,(struct sockaddr *)&rhaddr,sizeof(rhaddr)) == -1) {
          if (tcpip_errno != EINPROGRESS && tcpip_errno != EWOULDBLOCK) {
               clsskt(*psocket);
               *psocket=-1;
               return(DLERRC);
          }
          return(DLCING);
     }
     return(DLCNOW);
}

static GBOOL
oneserver(VOID)                    /* server's id used at one address only?*/
{                                  /* implicit input: reply in vdatmp      */
     INT i,found;
     CHAR regno[RGNSIZ];
     INT unit;
     INT addrlen;
     struct sockaddr_in addr;

     movmem(vdatmp+3,regno,RGNSIZ-1);
     regno[RGNSIZ-1]='\0';
     unit=(vdatmp[11]-'0')*10+vdatmp[12]-'0';
     addrlen=sizeof(addr);
     getpeername(dmaptr->sockt,(struct sockaddr *)&addr,&addrlen);
     for (i=0,found=-1 ; i < NSERVERS ; i++) {
          if (servers[i].unit == unit && sameas(servers[i].regno,regno)) {
               found=i;
               break;
          }
     }
     if (found >= 0) {
          if (servers[found].addr != addr.sin_addr.s_addr) {
               return(FALSE);
          }
          return(TRUE);
     }
     for (i=0 ; i < NSERVERS ; i++) {
          if (servers[i].regno[0] == '\0') {
               strcpy(servers[i].regno,regno);
               servers[i].unit=unit;
               servers[i].addr=addr.sin_addr.s_addr;
               break;
          }
     }
     return(TRUE);
}

/***************************************************************************
 *                                                                         *
 *   Vendor's activation check (option ACTCODE).                           *
 *                                                                         *
 ***************************************************************************/

static INT
chkact(                            /* check the activation code            */
INT nusers)                        /*   number of users asked for          */
{                                  /* returns number allowed, or -1=bad    */
     CHAR *code;
     INT ico;
     ULONG crc;
     INT limit;
#ifdef GCWINNT
     CHAR regno[RGNSIZ];
#endif

     code=getmsg(ACTCODE);
     if (sameas(bturno,"84229825")) {
          return(-1);
     }
     code=strupr(code);
#ifdef GCWINNT
                                   /* the registration number in disguise  */
     if (strlen(code) == 8 && code[2] > '9') {
          setmem(regno,sizeof(regno),0);
          regno[0]=code[0]-'A'+'0';
          regno[1]='Z'-code[1]+'0';
          regno[2]=code[2]-'B'+'0';
          regno[3]=code[3] > 'J' ? 'Z'-code[3]+'0' : code[3]-'A'+'0';
          limit=255;
          if (code[3] > 'J') {
               limit+=769;
          }
          regno[4]='Y'-code[4]+'0';
          regno[5]=code[5]-'C'+'0';
          regno[6]='X'-code[6]+'0';
          regno[7]=limit > 255 ? 'Z'-code[7]+'0' : code[7]-'A'+'0';
          if (stricmp(regno,bturno) != 0) {
               return(-1);
          }
          limit=256;
          nusers=min(nusers,limit);
          return(nusers);
     }
#endif
     if (strlen(code) != 8 || code[0] != 'D') {
          return(-1);
     }
     ico=(code[1] == 'I');         /* client's own code, or the server's   */
     sprintf(actbuf,"DMA/%02d/%s/%s/DMA/%s",ico ? 99 : 1,bturno,ownkey,"NOR");
     crc=dmacrc(actbuf,strlen(actbuf));
     sprintf(actbuf,"12345678901234567890123456789012345678901234567890");
     crc=crc%1000000L;
     sprintf(actbuf,"%c%c%06ld",code[0],code[1],crc);
     if (!sameas(actbuf,code)) {
          return(-1);
     }
     sprintf(actbuf,"123456789");
     limit=256;
     return(min(nusers,limit));
}

/* CRC-32: the entry for n combines those of the bits that are set in n    */
#define CRCBIT(n,bit,crc) (((n)&(bit)) ? (crc) : 0UL)
#define CRCOF(n) (CRCBIT(n,1,0x77073096UL)^CRCBIT(n,2,0xEE0E612CUL) \
                 ^CRCBIT(n,4,0x076DC419UL)^CRCBIT(n,8,0x0EDB8832UL) \
                 ^CRCBIT(n,16,0x1DB71064UL)^CRCBIT(n,32,0x3B6E20C8UL) \
                 ^CRCBIT(n,64,0x76DC4190UL)^CRCBIT(n,128,0xEDB88320UL))
#define CRC2(n) CRCOF(n),CRCOF(n+1)
#define CRC8(n) CRC2(n),CRC2(n+2),CRC2(n+4),CRC2(n+6)

static ULONG crcents[256]={
     CRC8(0),  CRC8(8),  CRC8(16), CRC8(24),
     CRC8(32), CRC8(40), CRC8(48), CRC8(56),
     CRC8(64), CRC8(72), CRC8(80), CRC8(88),
     CRC8(96), CRC8(104),CRC8(112),CRC8(120),
     CRC8(128),CRC8(136),CRC8(144),CRC8(152),
     CRC8(160),CRC8(168),CRC8(176),CRC8(184),
     CRC8(192),CRC8(200),CRC8(208),CRC8(216),
     CRC8(224),CRC8(232),CRC8(240),CRC8(248)
};

static ULONG
dmacrc(                             /* CRC-32, without the final inversion  */
CHAR *bytes,
INT nbytes)
{
     ULONG crc=0xFFFFFFFFUL;
     CHAR c;
     INT i;

     for (i=0 ; i < nbytes ; i++) {
          c=*bytes++;
          crc=crcents[((SHORT)crc^c)&0xFF]^((crc>>8)&0x00FFFFFFUL);
     }
     return(crc);
}

UINT
nextport(VOID)                    /* next local port not in use here      */
{                                  /* (nothing calls this)                 */
     struct dmainf *dma;
     UINT port;
     INT i;

     do {
          for (i=0 ; i < nterms ; i++) {
               if (usroff(i)->state == dmastt) {
                    dma=(struct dmainf *)vdaoff(i);
                    if (dma->lport == lastport) {
                         lastport--;
                         if (lastport == PRVEND) {
                              lastport=PRVPRT;
                         }
                         i=0;
                    }
               }
          }
          port=lastport;
     } while (port == 0);
     return(port);
}

static VOID
setmodname(                        /* set module name to show for the user */
CHAR *name,                        /*   name, up to the first blank (or    */
                                   /*   NULL=none)                         */
INT state,                         /*   state in which it holds            */
INT substt)                        /*   substate in which it holds         */
{
     CHAR *cp;

     modinf[usrnum].state=state;
     modinf[usrnum].substt=substt;
     if (name != NULL) {
          stzcpy(modinf[usrnum].name,name,MNMSIZ);
          cp=strchr(modinf[usrnum].name,' ');
          if (cp != NULL) {
               *cp='\0';
          }
     }
     else {
          modinf[usrnum].name[0]='\0';
     }
}

static CHAR *
tvothmod(VOID)                     /* TCP_RL_MOD: module of user othusn    */
{
     if (othusn < 0 || othusn >= nterms) {
          return(spr("othusn: %d",othusn));
     }
     if (usroff(othusn)->state == modinf[othusn].state
      && usroff(othusn)->substt == modinf[othusn].substt
      && modinf[othusn].name[0] != '\0') {
          return(modinf[othusn].name);
     }
     return(usroff(othusn)->state >= 0 && usroff(othusn)->state < nmods
          ? module[usroff(othusn)->state]->descrp : "");
}

static CHAR *
tvusrmod(VOID)                     /* TCP_RL_MOD2: module of this user     */
{
     if (usrnum < 0 || usrnum >= nterms) {
          return(spr("usrnum: %d",usrnum));
     }
     if (usroff(usrnum)->state == modinf[usrnum].state
      && usroff(usrnum)->substt == modinf[usrnum].substt
      && modinf[usrnum].name[0] != '\0') {
          return(modinf[usrnum].name);
     }
     return(usroff(usrnum)->state >= 0 && usroff(usrnum)->state < nmods
          ? module[usroff(usrnum)->state]->descrp : "");
}

static VOID
setbinary(VOID)                    /* pass the user's keys on as they come */
{
     btutrg(usrnum,OUTSIZ/2);
     usrptr->flags|=NOINJO|NOGLOB;
     btuech(usrnum,0);
}

static VOID
setascii(VOID)                     /* go back to editing lines here        */
{
     btutrg(usrnum,0);
     btuech(usrnum,1);
     usrptr->flags&=~(NOINJO|NOGLOB);
     echon();
     btutsw(usrnum,usaptr->scnwid);
}
