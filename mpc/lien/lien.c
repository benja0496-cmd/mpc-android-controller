/* Reconnexion automatique du telephone sur la MPC. ABRACADABJA.
   Fait ce que fait la page Bluetooth : une courte recherche, puis la connexion si le telephone (deja associe) est vraiment la.
   Parle a bluetoothd par D-Bus, ne touche a aucun autre appareil ni a aucun reglage. usage : lien "nom Bluetooth" */
#include <errno.h>
#include <poll.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#define MIDI "03b80e5a-ede8-4b33-a751-6ce34ec4c700"
#define MAXM (4<<20)
typedef uint8_t u8; typedef uint32_t u32;
static int fd=-1; static u32 serie; static u8 *M; static int corps,fin; static char sigm[256],errm[256];
static double vit=1;                                              /* essais : temps accelere */
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return(t.tv_sec+t.tv_nsec/1e9)*vit;}
static void dors(double s){usleep((useconds_t)(s/vit*1e6));}
static void dire(const char*f,...){va_list a;time_t t=time(0);char h[32];strftime(h,32,"%d/%m %H:%M:%S",localtime(&t));printf("%s ",h);va_start(a,f);vprintf(f,a);va_end(a);putchar('\n');fflush(stdout);}

/* ---- D-Bus, petit boutiste */
static u8 B[4096]; static int n;
static void al(int k){while(n%k)B[n++]=0;}
static void p32(u32 v){al(4);memcpy(B+n,&v,4);n+=4;}
static void ps(const char*s){u32 l=strlen(s);p32(l);memcpy(B+n,s,l+1);n+=l+1;}
static void pg(const char*s){int l=strlen(s);B[n++]=l;memcpy(B+n,s,l+1);n+=l+1;}
static int lit(void*p,int k,double lim){u8*q=p;while(k>0){double r=(lim-now())/vit;struct pollfd f={fd,POLLIN,0};if(r<=0||poll(&f,1,(int)(r*1000)+1)<=0){if(r<=0||errno!=EINTR)return 0;continue;}
  int g=read(fd,q,k);if(g<=0){close(fd);fd=-1;return 0;}q+=g;k-=g;}return 1;}
/* lecture bornee */
static u32 r32(int*i){*i=(*i+3)&~3;if(*i+4>fin){*i=fin;return 0;}u32 v;memcpy(&v,M+*i,4);*i+=4;return v;}
static const char*rs(int*i){u32 l=r32(i);if(l>=(u32)(fin-*i)){*i=fin;return"";}const char*s=(char*)M+*i;*i+=l+1;return M[*i-1]?"":s;}
static const char*rg(int*i){if(*i>=fin)return"";int l=M[*i];if(*i+l+2>fin){*i=fin;return"";}const char*s=(char*)M+*i+1;*i+=l+2;return s[l]?"":s;}
static int ali(char c){return c=='y'||c=='g'||c=='v'?1:c=='n'||c=='q'?2:c=='x'||c=='t'||c=='d'||c=='('||c=='{'?8:4;}
static const char*suiv(const char*s){if(*s=='a')return suiv(s+1);if(*s=='('||*s=='{'){int k=0;do{if(*s=='('||*s=='{')k++;if(*s==')'||*s=='}')k--;if(*s)s++;}while(k&&*s);return s;}return*s?s+1:s;}
static void saute(int*i,const char*s,int prof){                     /* passe une valeur de type s */
  if(prof>20||*i>=fin){*i=fin;return;}int a=ali(*s);*i=(*i+a-1)&~(a-1);
  switch(*s){case'y':*i+=1;break;case'n':case'q':*i+=2;break;case'x':case't':case'd':*i+=8;break;case's':case'o':rs(i);break;case'g':rg(i);break;
    case'v':{const char*g=rg(i);if(*g)saute(i,g,prof+1);else*i=fin;break;}
    case'a':{u32 l=r32(i);int b=ali(s[1]);*i=(*i+b-1)&~(b-1);*i=l>(u32)(fin-*i)?fin:*i+(int)l;break;}
    case'(':case'{':{const char*e=suiv(s)-1;for(s++;s<e&&*i<fin;s=suiv(s))saute(i,s,prof+1);break;}
    default:*i+=4;}
  if(*i>fin)*i=fin;}
/* recoit un message ; rend le type, *rep = serie a laquelle il repond */
static int recoit(u32*rep,double lim){
  u8 h[16];if(!lit(h,16,lim))return 0;u32 b,f;memcpy(&b,h+4,4);memcpy(&f,h+12,4);
  if(h[0]!='l'||b>MAXM/2||f>65536){close(fd);fd=-1;return 0;}
  int t=16+((f+7)&~7);memcpy(M,h,16);if(!lit(M+16,t-16+b,now()+5)){if(fd>=0){close(fd);fd=-1;}return 0;}
  *rep=0;sigm[0]=errm[0]=0;int i=16;fin=16+f;
  while(i<fin){i=(i+7)&~7;if(i>=fin)break;int c=M[i++];const char*g=rg(&i);
    if(c==5&&*g=='u')*rep=r32(&i);else if(c==4&&*g=='s')snprintf(errm,256,"%s",rs(&i));else if(c==8&&*g=='g')snprintf(sigm,256,"%s",rg(&i));else if(*g)saute(&i,g,0);else break;}
  corps=t;fin=t+b;return h[1];}
/* appel : le corps est deja dans C (nc octets, signature sg) ; 1 = reponse, 0 = erreur ou delai */
static u8 C[2048]; static int nc;
static int appel(const char*dst,const char*ch,const char*itf,const char*mb,const char*sg,double att){
  if(fd<0)return 0;u32 s=++serie;n=0;B[n++]='l';B[n++]=1;B[n++]=0;B[n++]=1;p32(nc);p32(s);p32(0);
  struct{int c;const char*g,*v;}k[]={{1,"o",ch},{2,"s",itf},{3,"s",mb},{6,"s",dst},{8,"g",sg}};
  for(int j=0;j<(sg[0]?5:4);j++){al(8);B[n++]=k[j].c;pg(k[j].g);if(k[j].g[0]=='g')pg(k[j].v);else ps(k[j].v);}
  u32 f=n-16;memcpy(B+12,&f,4);al(8);memcpy(B+n,C,nc);n+=nc;nc=0;
  if(send(fd,B,n,MSG_NOSIGNAL)!=n){close(fd);fd=-1;return 0;}
  double lim=now()+att;u32 r;int t;snprintf(errm,256,"delai depasse");
  while((t=recoit(&r,lim)))if(r==s&&(t==2||t==3))return t==2;
  if(!errm[0])snprintf(errm,256,fd<0?"liaison D-Bus coupee":"delai depasse");return 0;}
static int ouvre(void){
  const char*p=getenv("LIEN_BUS");struct sockaddr_un a={.sun_family=AF_UNIX};snprintf(a.sun_path,sizeof a.sun_path,"%s",p?p:"/run/dbus/system_bus_socket");
  fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0);if(fd<0)return 0;if(connect(fd,(void*)&a,sizeof a)){close(fd);fd=-1;return 0;}
  char u[16],x[64]="",l[256];snprintf(u,16,"%u",(unsigned)getuid());for(char*c=u;*c;c++)sprintf(x+strlen(x),"%02x",*c);
  int k=snprintf(l,256,"%cAUTH EXTERNAL %s\r\n",0,x);if(send(fd,l,k,MSG_NOSIGNAL)!=k)goto non;
  for(k=0;k<255;k++){if(!lit(l+k,1,now()+5*vit))goto non;if(l[k]=='\n')break;}l[k]=0;
  if(strncmp(l,"OK",2)||send(fd,"BEGIN\r\n",7,MSG_NOSIGNAL)!=7)goto non;
  if(appel("org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","Hello","",5*vit))return 1;
non:if(fd>=0)close(fd);fd=-1;return 0;}

/* ---- etat Bluetooth */
static char NOM[128]="Telephone",tel[256]; static int allume,trouve,lie,vu,midi;
static int etat(void){
  char ad[]="/org/bluez/hci0";allume=trouve=lie=vu=midi=0;tel[0]=0;
  if(!appel("org.bluez","/","org.freedesktop.DBus.ObjectManager","GetManagedObjects","",10)||strcmp(sigm,"a{oa{sa{sv}}}"))return 0;
  int i=corps;u32 l=r32(&i);i=(i+7)&~7;int f1=l>(u32)(fin-i)?fin:i+(int)l;
  while(i<f1){i=(i+7)&~7;if(i>=f1)break;const char*o=rs(&i);l=r32(&i);i=(i+7)&~7;int f2=l>(u32)(fin-i)?fin:i+(int)l;
    while(i<f2){i=(i+7)&~7;if(i>=f2)break;const char*it=rs(&i);l=r32(&i);i=(i+7)&~7;int f3=l>(u32)(fin-i)?fin:i+(int)l;
      int adp=!strcmp(it,"org.bluez.Adapter1")&&!strcmp(o,ad),dev=!strcmp(it,"org.bluez.Device1"),pa=0,co=0,rv=0,mi=0,bl=0;char nom[128]="";
      while(i<f3){i=(i+7)&~7;if(i>=f3)break;const char*p=rs(&i),*g=rg(&i);if(!*g){i=fin;break;}int j=i;
        if(*g=='b'){int v=r32(&j);if(adp&&!strcmp(p,"Powered"))allume=v;if(!strcmp(p,"Paired"))pa=v;if(!strcmp(p,"Connected"))co=v;if(!strcmp(p,"Blocked"))bl=v;}
        else if(*g=='s'&&!strcmp(p,"Alias"))snprintf(nom,128,"%s",rs(&j));
        else if(!strcmp(p,"RSSI"))rv=1;
        else if(!strcmp(g,"as")&&!strcmp(p,"UUIDs")){u32 k=r32(&j);int e=k>(u32)(fin-j)?fin:j+(int)k;while(j<e)if(!strcasecmp(rs(&j),MIDI))mi=1;}
        saute(&i,g,0);}
      if(dev&&pa&&!bl&&strstr(nom,NOM)&&!(trouve&&lie)){trouve=1;lie=co;vu=rv;midi=mi;snprintf(tel,256,"%s",o);}
      i=f3;}
    i=f2;}
  return 1;}
static int port(void){                                              /* le port MIDI du telephone existe : tout va bien */
  const char*p=getenv("LIEN_SEQ");FILE*f=fopen(p?p:"/proc/asound/seq/clients","r");char l[256],q[160];int ok=0;if(!f)return 0;snprintf(q,160,": \"%.120s",NOM);
  while(fgets(l,256,f))if(!strncmp(l,"Client",6)&&strstr(l,q))ok=1;fclose(f);return ok;}
static void c32(u32 v){while(nc%4)C[nc++]=0;memcpy(C+nc,&v,4);nc+=4;}
static void cs(const char*s){u32 l=strlen(s);c32(l);memcpy(C+nc,s,l+1);nc+=l+1;}
static void cg(const char*s){int l=strlen(s);C[nc++]=l;memcpy(C+nc,s,l+1);nc+=l+1;}
#define ADP(m,s,t) appel("org.bluez","/org/bluez/hci0","org.bluez.Adapter1",m,s,t)
static int filtre(void){                                            /* seulement le Bluetooth MIDI basse energie */
  nc=0;c32(0);while(nc%8)C[nc++]=0;int d=nc;
  cs("UUIDs");cg("as");c32(0);int a=nc;cs(MIDI);u32 l=nc-a;memcpy(C+a-4,&l,4);
  while(nc%8)C[nc++]=0;cs("Transport");cg("s");cs("le");l=nc-d;memcpy(C,&l,4);return ADP("SetDiscoveryFilter","a{sv}",10);}
static int cherche(double duree){                                   /* 1 = le telephone est la */
  if(!filtre()||!ADP("StartDiscovery","",10)){dire("recherche refusee : %s",errm);return 0;}
  double f=now()+duree;int ok=0;while(now()<f&&fd>=0){dors(.4);if(!etat())break;if(lie||!trouve||!allume)break;if(vu){ok=1;break;}}
  ADP("StopDiscovery","",10);return ok;}
int main(int c,char**v){
  if(c>1&&v[1][0])snprintf(NOM,128,"%s",v[1]);if(getenv("LIEN_VITE"))vit=atof(getenv("LIEN_VITE"));M=malloc(MAXM);if(!M)return 1;
  double t0=now(),sans=0,relie=0;int av=-1,rates=0;dire("assistant lance pour \"%s\"",NOM);
  for(;;){
    if(fd<0&&!ouvre()){dors(3);continue;}
    if(!etat()){dors(3);continue;}
    int e=!allume?0:!trouve?1:lie?(port()?4:3):2;
    if(e!=av){static const char*const T[]={"Bluetooth de la MPC eteint","telephone pas associe","telephone associe, pas connecte","telephone connecte, port MIDI pas encore la","telephone connecte, MIDI present"};
      dire("%s%s",T[e],e==2&&!midi?" (la MPC a oublie son MIDI)":"");if(e==2){t0=now();rates=0;}sans=now();relie=0;av=e;}
    if(e==0||e==1){dors(e?10:3);continue;}
    if(e==4){dors(4);continue;}
    if(e==3){if(now()-sans>40&&(!relie||now()-relie>60)){relie=now();if(!appel("org.bluez",tel,"org.bluez.Device1","Connect","",30))dire("relance du MIDI : %s",errm);}dors(3);continue;}
    if(cherche(5)){double d=now();int ok=appel("org.bluez",tel,"org.bluez.Device1","Connect","",30);
      if(ok)dire("connexion faite en %.1f s",now()-d);else dire("connexion ratee : %s",errm);if(!ok&&++rates>3)dors(20);dors(2);continue;}
    if(lie)continue;
    dors(now()-t0<180?4:25);}                                       /* 3 minutes serrees, puis une courte recherche de temps en temps */
}
