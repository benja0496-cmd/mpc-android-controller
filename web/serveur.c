/* MPC Navigateur : petit serveur web sur la MPC. ABRACADABJA.
   Sert la page, puis relie le navigateur (WebSocket) a un port MIDI de la MPC (sequenceur ALSA). Un seul navigateur a la fois.
   usage : serveur [port]. L'idee du port ALSA sans bibliotheque vient de MPC Sidekick (jhirn, licence MIT). */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <sound/asequencer.h>
#include "fichiers.h"
typedef uint8_t u8; typedef uint32_t u32;
#define NOM "MPC Navigateur"
#define NC 12
#define SORTIE_MAX (1<<19)
_Static_assert(sizeof(struct snd_seq_event)==28&&sizeof(struct snd_seq_client_info)==188&&sizeof(struct snd_seq_port_info)==168,"tailles ALSA");
static struct{int f,ws,fin,en;u8 e[9000],*s;int ns,ms;const u8*fic;int nf,pf;double t;}cl[NC];
static int actif=-1,seq=-1,faux,abo=-1;static struct snd_seq_addr moi;static u8 tenues[16][128];
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void dire(const char*f,...){va_list a;time_t t=time(0);char h[32];strftime(h,32,"%d/%m %H:%M:%S",localtime(&t));printf("%s ",h);va_start(a,f);vprintf(f,a);va_end(a);putchar('\n');fflush(stdout);}

/* ---- SHA-1 et base64, pour ouvrir le WebSocket */
static void sha1(const u8*m,int n,u8*o){
  u32 h[5]={0x67452301,0xEFCDAB89,0x98BADCFE,0x10325476,0xC3D2E1F0};u8 b[256]={0};int t=(n+9+63)/64*64;memcpy(b,m,n);b[n]=0x80;for(int i=0;i<4;i++)b[t-1-i]=(u32)n*8>>8*i;
#define R(x,k) ((x)<<(k)|(x)>>(32-(k)))
  for(int p=0;p<t;p+=64){u32 w[80],a=h[0],c=h[1],d=h[2],e=h[3],g=h[4];for(int i=0;i<16;i++)w[i]=(u32)b[p+4*i]<<24|b[p+4*i+1]<<16|b[p+4*i+2]<<8|b[p+4*i+3];for(int i=16;i<80;i++)w[i]=R(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
    for(int i=0;i<80;i++){u32 f=i<20?(c&d)|(~c&e):i<40?c^d^e:i<60?(c&d)|(c&e)|(d&e):c^d^e,k=i<20?0x5A827999:i<40?0x6ED9EBA1:i<60?0x8F1BBCDC:0xCA62C1D6,x=R(a,5)+f+g+k+w[i];g=e;e=d;d=R(c,30);c=a;a=x;}
    h[0]+=a;h[1]+=c;h[2]+=d;h[3]+=e;h[4]+=g;}
  for(int i=0;i<20;i++)o[i]=h[i/4]>>(24-8*(i&3));}
static void b64(const u8*d,int n,char*o){static const char t[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for(int i=0;i<n;i+=3){u32 v=d[i]<<16|(i+1<n?d[i+1]<<8:0)|(i+2<n?d[i+2]:0);*o++=t[v>>18];*o++=t[v>>12&63];*o++=i+1<n?t[v>>6&63]:'=';*o++=i+2<n?t[v&63]:'=';}*o=0;}

/* ---- port MIDI */
static int seq_ouvre(void){
  const char*x=getenv("SEQ_FAUX");if(x){seq=atoi(x);faux=1;return 1;}                        /* essais, sans carte son */
  int f=open("/dev/snd/seq",O_RDWR|O_CLOEXEC|O_NONBLOCK),id;if(f<0)return 0;
  struct snd_seq_client_info c;struct snd_seq_port_info p;memset(&c,0,sizeof c);memset(&p,0,sizeof p);
  if(ioctl(f,SNDRV_SEQ_IOCTL_CLIENT_ID,&id)<0)goto non;
  c.client=id;c.type=USER_CLIENT;strcpy(c.name,NOM);if(ioctl(f,SNDRV_SEQ_IOCTL_SET_CLIENT_INFO,&c)<0)goto non;
  p.addr.client=id;strcpy(p.name,NOM);p.midi_channels=16;p.capability=SNDRV_SEQ_PORT_CAP_READ|SNDRV_SEQ_PORT_CAP_WRITE|SNDRV_SEQ_PORT_CAP_SUBS_READ|SNDRV_SEQ_PORT_CAP_SUBS_WRITE;
  p.type=SNDRV_SEQ_PORT_TYPE_MIDI_GENERIC|SNDRV_SEQ_PORT_TYPE_SOFTWARE|SNDRV_SEQ_PORT_TYPE_APPLICATION;
  if(ioctl(f,SNDRV_SEQ_IOCTL_CREATE_PORT,&p)<0)goto non;
  moi=p.addr;seq=f;dire("port MIDI pret : %d:%d",moi.client,moi.port);return 1;
non:dire("port MIDI refuse : %s",strerror(errno));close(f);return 0;}
static int abonnes(void){                                           /* bit 0 : la MPC nous ecoute ; bit 1 : elle nous ecrit */
  if(faux)return 3;struct snd_seq_port_info p;memset(&p,0,sizeof p);p.addr=moi;return ioctl(seq,SNDRV_SEQ_IOCTL_GET_PORT_INFO,&p)<0?0:(p.read_use>0)|(p.write_use>0)<<1;}
static void seq_envoi(int st,int a,int b){
  static const u8 ty[8]={SNDRV_SEQ_EVENT_NOTEOFF,SNDRV_SEQ_EVENT_NOTEON,SNDRV_SEQ_EVENT_KEYPRESS,SNDRV_SEQ_EVENT_CONTROLLER,SNDRV_SEQ_EVENT_PGMCHANGE,SNDRV_SEQ_EVENT_CHANPRESS,SNDRV_SEQ_EVENT_PITCHBEND,0};
  struct snd_seq_event e;memset(&e,0,sizeof e);int k=st>>4&7,c=st&15;if(k==7||seq<0)return;
  e.type=ty[k];e.queue=SNDRV_SEQ_QUEUE_DIRECT;e.source=moi;e.dest.client=SNDRV_SEQ_ADDRESS_SUBSCRIBERS;e.dest.port=SNDRV_SEQ_ADDRESS_UNKNOWN;
  if(k<3){e.data.note.channel=c;e.data.note.note=a;e.data.note.velocity=b;if(k<2)tenues[c][a]=k==1&&b;}
  else{e.data.control.channel=c;if(k==3){e.data.control.param=a;e.data.control.value=b;}else e.data.control.value=k==6?(a|b<<7)-8192:a;}
  for(int i=0;i<50;i++){if(write(seq,&e,sizeof e)>=0||(errno!=EAGAIN&&errno!=EINTR))return;usleep(200);}}
static void midi_envoi(const u8*p,int n){static int st,k,d;for(int i=0;i<n;i++){int c=p[i];if(c>=0xf8)continue;if(c&0x80){st=c<0xf0?c:0;k=0;continue;}
  if(!st)continue;int deux=(st&0xe0)!=0xc0;if(!k&&deux){d=c;k=1;continue;}k=0;seq_envoi(st,deux?d:c,deux?c:0);}}
static void lacher(void){for(int c=0;c<16;c++)for(int i=0;i<128;i++)if(tenues[c][i])seq_envoi(0x80|c,i,0);}

/* ---- clients */
static void ferme(int i){if(cl[i].f<0)return;close(cl[i].f);free(cl[i].s);cl[i].s=0;cl[i].f=-1;cl[i].ns=cl[i].ms=0;if(actif==i){actif=-1;lacher();dire("navigateur parti");}}
static void pousse(int i){while(cl[i].ns){int k=send(cl[i].f,cl[i].s,cl[i].ns,MSG_NOSIGNAL|MSG_DONTWAIT);if(k<=0){if(k<0&&(errno==EAGAIN||errno==EINTR))return;ferme(i);return;}cl[i].ns-=k;memmove(cl[i].s,cl[i].s+k,cl[i].ns);}
  while(cl[i].pf<cl[i].nf){int k=send(cl[i].f,cl[i].fic+cl[i].pf,cl[i].nf-cl[i].pf,MSG_NOSIGNAL|MSG_DONTWAIT);if(k<=0){if(k<0&&(errno==EAGAIN||errno==EINTR))return;ferme(i);return;}cl[i].pf+=k;cl[i].t=now();}
  if(cl[i].fin)ferme(i);}
static void met(int i,const void*d,int n){if(cl[i].f<0)return;if(cl[i].ns+n>SORTIE_MAX){dire("navigateur trop lent");ferme(i);return;}
  if(cl[i].ns+n>cl[i].ms){int m=(cl[i].ns+n)*2;u8*q=realloc(cl[i].s,m);if(!q){ferme(i);return;}cl[i].s=q;cl[i].ms=m;}memcpy(cl[i].s+cl[i].ns,d,n);cl[i].ns+=n;}
static void trame(int i,int op,const u8*d,int n){u8 h[4]={0x80|op,n<126?n:126,n>>8,n};met(i,h,n<126?2:4);if(n)met(i,d,n);}
static void ws(int i,int t,const u8*d,int n){u8 b[4100];if(n>4096)return;b[0]=t;memcpy(b+1,d,n);trame(i,2,b,n+1);}
static void etat(int i){u8 b=abo;ws(i,2,&b,1);}
static const char*champ(const char*r,const char*n,char*o,int m){int l=strlen(n);*o=0;for(const char*p=strstr(r,"\r\n");p&&p[2];p=strstr(p+2,"\r\n"))if(!strncasecmp(p+2,n,l)&&p[2+l]==':'){p+=3+l;while(*p==' ')p++;int k=0;while(*p&&*p!='\r'&&k<m-1)o[k++]=*p++;o[k]=0;break;}return o;}
static int local(u32 a){a=ntohl(a);return a>>24==127||a>>24==10||a>>16==0xC0A8||a>>16==0xA9FE||(a>>20)==0xAC1;}
static int hote_ok(const char*h){                                    /* une adresse, ou un nom du reseau local : pas un site qui se ferait passer pour nous */
  char n[80];snprintf(n,80,"%s",h);char*c=strrchr(n,':');if(c)*c=0;struct in_addr a;int l=strlen(n);
  return inet_aton(n,&a)||!strcmp(n,"localhost")||(l&&!strchr(n,'.'))||(l>6&&!strcasecmp(n+l-6,".local"))||(l>4&&!strcasecmp(n+l-4,".lan"))||(l>5&&!strcasecmp(n+l-5,".home"));}
static void refuse(int i,const char*q){char b[200];int n=snprintf(b,200,"HTTP/1.1 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",q);met(i,b,n);cl[i].fin=1;pousse(i);}
static void demande(int i){
  char*r=(char*)cl[i].e,ch[100],h[100],o[120],k[100],q[200];if(sscanf(r,"GET %99s HTTP/1.",ch)!=1){refuse(i,"400 Bad Request");return;}
  char*z=strchr(ch,'?');if(z)*z=0;champ(r,"Host",h,100);if(!hote_ok(h)){refuse(i,"403 Forbidden");return;}
  if(!strcmp(ch,"/ws")){
    champ(r,"Origin",o,120);champ(r,"Sec-WebSocket-Key",k,80);snprintf(q,200,"http://%s",h);if(!*k||strcasecmp(o,q)){refuse(i,"403 Forbidden");return;}
    u8 s[20];char a[32];int n=snprintf(q,200,"%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11",k);sha1((u8*)q,n,s);b64(s,20,a);
    n=snprintf(q,200,"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n",a);met(i,q,n);cl[i].ws=1;cl[i].en=0;
    if(actif>=0){int v=actif;ws(v,3,0,0);trame(v,8,0,0);cl[v].fin=1;actif=-1;lacher();pousse(v);}
    actif=i;dire("navigateur connecte");etat(i);pousse(i);return;}
  for(unsigned j=0;j<sizeof fic/sizeof fic[0];j++)if(!strcmp(ch,fic[j].ch)){char b[500];
    champ(r,"If-None-Match",o,60);if(!strcmp(o,fic[j].et)){int n=snprintf(b,500,"HTTP/1.1 304 Not Modified\r\nETag: %s\r\nConnection: close\r\n\r\n",fic[j].et);met(i,b,n);cl[i].fin=1;pousse(i);return;}
    int n=snprintf(b,500,"HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\nContent-Encoding: gzip\r\nETag: %s\r\nCache-Control: no-cache\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n",fic[j].ty,fic[j].n,fic[j].et);
    met(i,b,n);cl[i].fic=fic[j].d;cl[i].nf=fic[j].n;cl[i].pf=0;cl[i].fin=1;pousse(i);return;}
  refuse(i,"404 Not Found");}
static void ws_lit(int i){                                          /* trames masquees, courtes, jamais coupees par notre page */
  while(cl[i].f>=0&&cl[i].en>=6){u8*e=cl[i].e;int n=e[1]&127,h=2;if(!(e[1]&128)||!(e[0]&128)||n==127){ferme(i);return;}
    if(n==126){if(cl[i].en<8)return;n=e[2]<<8|e[3];h=4;}if(n>4096){ferme(i);return;}if(cl[i].en<h+4+n)return;
    u8*m=e+h,*d=m+4;for(int j=0;j<n;j++)d[j]^=m[j&3];int op=e[0]&15;cl[i].t=now();
    if(op==8){trame(i,8,0,0);cl[i].fin=1;pousse(i);return;}
    if(op==9)trame(i,10,d,n<126?n:0);
    if(op==2&&n&&i==actif){if(d[0]==1)midi_envoi(d+1,n-1);if(d[0]==4)ws(i,4,d+1,n-1);}
    if(cl[i].f<0)return;int t=h+4+n;cl[i].en-=t;memmove(e,e+t,cl[i].en);}}
static void seq_lit(void){
  static u8 b[16384];int n=read(seq,b,sizeof b);if(n<=0){if(n<0&&errno==ENOSPC)dire("MIDI recu trop vite : des messages perdus");return;}
  static u8 o[16384];int k=0;
  for(int p=0;p+28<=n;){struct snd_seq_event e;memcpy(&e,b+p,28);p+=28;
    if((e.flags&SNDRV_SEQ_EVENT_LENGTH_MASK)==SNDRV_SEQ_EVENT_LENGTH_VARIABLE){int l=e.data.ext.len&0x3fffffff;if(l>n-p)l=n-p;if(e.type==SNDRV_SEQ_EVENT_SYSEX&&k+l<=(int)sizeof o){memcpy(o+k,b+p,l);k+=l;}p+=(l+27)/28*28;continue;}
    int s=0,x=0,y=0,c=e.data.control.channel&15;
    switch(e.type){case SNDRV_SEQ_EVENT_NOTEON:s=0x90|(e.data.note.channel&15);x=e.data.note.note;y=e.data.note.velocity;break;case SNDRV_SEQ_EVENT_NOTEOFF:s=0x80|(e.data.note.channel&15);x=e.data.note.note;y=e.data.note.velocity;break;
      case SNDRV_SEQ_EVENT_CONTROLLER:s=0xb0|c;x=e.data.control.param;y=e.data.control.value;break;default:continue;}
    if(k+3<=(int)sizeof o){o[k++]=s;o[k++]=x&127;o[k++]=y&127;}}
  if(actif>=0)for(int p=0;p<k;p+=2048)ws(actif,1,o+p,k-p>2048?2048:k-p);
  if(actif>=0)pousse(actif);}
int main(int c,char**v){
  int port=c>1?atoi(v[1]):6741,un=1;signal(SIGPIPE,SIG_IGN);for(int i=0;i<NC;i++)cl[i].f=-1;
  int l=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);setsockopt(l,SOL_SOCKET,SO_REUSEADDR,&un,sizeof un);
  struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(port)};if(bind(l,(void*)&a,sizeof a)||listen(l,16)){dire("port %d impossible : %s",port,strerror(errno));return 1;}
  dire("serveur pret, port %d",port);double ta=0;
  for(;;){
    if(seq<0&&!seq_ouvre()){sleep(2);continue;}
    double t=now();if(t-ta>=1){ta=t;int x=abonnes();if(x!=abo){abo=x;dire("MPC : %s",x==3?"branchee":x?"branchee dans un seul sens":"pas branchee");if(actif>=0)etat(actif);}
      for(int i=0;i<NC;i++)if(cl[i].f>=0&&t-cl[i].t>(cl[i].ws?12:15))ferme(i);}
    struct pollfd p[NC+2]={{l,POLLIN,0},{seq,POLLIN,0}};int q[NC],n=2;for(int i=0;i<NC;i++)if(cl[i].f>=0){q[n-2]=i;p[n++]=(struct pollfd){cl[i].f,POLLIN|(cl[i].ns||cl[i].pf<cl[i].nf?POLLOUT:0),0};}
    if(poll(p,n,1000)<0)continue;
    if(p[1].revents)seq_lit();
    for(int j=2;j<n;j++){int i=q[j-2];if(cl[i].f!=p[j].fd)continue;if(p[j].revents&POLLOUT)pousse(i);if(cl[i].f<0||!(p[j].revents&(POLLIN|POLLHUP|POLLERR)))continue;
      int k=recv(cl[i].f,cl[i].e+cl[i].en,sizeof cl[i].e-1-cl[i].en,MSG_DONTWAIT);if(k<=0){if(k==0||(errno!=EAGAIN&&errno!=EINTR))ferme(i);continue;}
      cl[i].en+=k;if(cl[i].fin){cl[i].en=0;continue;}if(cl[i].ws)ws_lit(i);else{cl[i].e[cl[i].en]=0;if(strstr((char*)cl[i].e,"\r\n\r\n"))demande(i);else if(cl[i].en>8000)ferme(i);}
      if(cl[i].f>=0)pousse(i);}
    if(p[0].revents){struct sockaddr_in d;socklen_t s=sizeof d;int f=accept4(l,(void*)&d,&s,SOCK_CLOEXEC|SOCK_NONBLOCK);if(f>=0){int i=0;while(i<NC&&cl[i].f>=0)i++;
      if(i==NC||!local(d.sin_addr.s_addr))close(f);else{setsockopt(f,IPPROTO_TCP,TCP_NODELAY,&un,sizeof un);memset(&cl[i],0,sizeof cl[i]);cl[i].f=f;cl[i].t=now();}}}
  }}
