/* Controleur MIDI tactile Bluetooth (BLE-MIDI) pour NanoPi / FriendlyCore.
 * Aucune dependance : framebuffer, evdev, HCI et L2CAP directement. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <net/if.h>
#include <sys/klog.h>
#include <sys/eventfd.h>
#include <pthread.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "font.h"

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
static int demo;
static volatile sig_atomic_t quit_;
static uint32_t now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);}
static int clampi(int v,int a,int b){return v<a?a:v>b?b:v;}

static int enc_ev=-1;                                          /* reveille la boucle principale */
#include "ecran.h"
#include "logo.h"

/* ------------------------------------------------ configuration */
typedef struct{int num,type,mode,col,can;char nom[24];}Ctl;       /* type 0 note 1 CC ; mode 0 momentane 1 bascule ; can 0 = canal general */
static char pl_nom[4][24]={"LIVE 1","LIVE 2","LIVE 3","LIVE 4"};                    /* noms des pages LIVE, au choix */
static char cfg_nom[20]="NanoPi MIDI",cfg_path[200];
#define NTH 12                                                      /* nombre de themes */
static int lum=100,lum_mat=-1;                                      /* luminosite en %, retroeclairage reglable (-1 inconnu, 0 non, 1 oui) */
static int lum_v=100,veille=5,dort,verrou,page_av,enc_vit=1,enc_fin;static u32 actif_t,verrou_t;   /* lum_v : luminosite appliquee ; veille en minutes, 0 jamais */
static int wifi_on=1;static u32 wifi_t;                              /* Wi-Fi voulu, heure du dernier changement */
static int theme,canal=1,nb_boutons=16,velocite=100,tac_x,tac_y,inv_x,inv_y,ech_xy,qsens,qvue8,qpage,mvue16,mvue24,cvue16,eg_l,style,icones;static u32 vues=0xffffff;static int vordre[24]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23};       /* fenetres affichees, un bit chacune */
static int tord[10]={0,1,2,3,4,5,6,7,8,9},ttient=-1;               /* ordre des onglets : 5 en MPC, 5 en MIDI ; onglet tenu */
#define NE 40                                                       /* encodeurs : 0-7 page MIDI, 8-39 les 4 pages LIVE */
static Ctl sl[8],bt[16],xyc[3],ek[NE],eb[NE];                       /* ek : rotation des encodeurs (mode 1 = relatif), eb : poussoirs */
static const int enc_def[8][3]={{8,11,0},{10,12,0},{15,19,0},{16,18,0},{23,29,0},{24,26,0},{13,21,0},{22,31,0}};   /* cablage 2 : poussoirs sur le module ; 33 a 38 ne repondent pas sur cette carte */
static int cablage,enc_n=1,enc_br[8][3]={{8,11,0},{10,12,0},{15,19,0},{16,18,0},{23,29,0},{24,26,0},{13,21,0},{22,31,0}};   /* broches CLK DT SW, 0 = pas de fil */
#define NCOL 12
static const u32 pal[NCOL]={0xff9f1c,0xff4b3e,0xff5fa2,0xb45cff,0x4a7dff,0x2fb8ff,0x1fd1b2,0x45d15a,0xb4e033,0xffdd33,0xf2efe8,0x8d95a1};
static char*trim(char*s){while(*s==' '||*s=='\t')s++;char*e=s+strlen(s);while(e>s&&strchr(" \t\r\n",e[-1]))*--e=0;return s;}
static void setctl(Ctl*c,char*v){               /* numero, nom, note|cc, momentane|bascule, couleur, canal */
  char*f[6]={0};int n=0;
  for(char*p=v;p&&n<6;){char*k=strchr(p,',');if(k)*k++=0;f[n++]=trim(p);p=k;}
  c->num=clampi(atoi(f[0]),0,127);
  if(n>1)snprintf(c->nom,sizeof c->nom,"%s",f[1]);
  if(n>2)c->type=!strcmp(f[2],"cc");
  if(n>3)c->mode=!strcmp(f[3],"bascule");
  if(n>4)c->col=clampi(atoi(f[4]),0,NCOL-1);
  if(n>5)c->can=clampi(atoi(f[5]),0,14);
}
static char pr_nom[8][24];static int pr_la,pr_actif=-1,pr_sel,pr_conf;static u32 pr_t;static char pr_msg[60];   /* presets : noms, occupes (bits), charge, choisi */
static void pr_chemin(char*o,int n,int i){char d[200];snprintf(d,sizeof d,"%s",cfg_path);char*e=strrchr(d,'/');if(e)e[1]=0;else *d=0;snprintf(o,n,"%spreset%d.conf",d,i+1);}
static int hors_preset(const char*k){                         /* propre a l'appareil : jamais change par un preset */
  static const char*h[]={"nom","luminosite","wifi","veille","encodeur_vitesse","encodeur_fin","encodeurs","cablage","tactile_x","tactile_y","inverser_x","inverser_y","echanger_xy"};
  for(unsigned i=0;i<sizeof h/sizeof*h;i++)if(!strcmp(k,h[i]))return 1;
  return !strncmp(k,"broches",7)||!strncmp(k,"preset",6)||!strncmp(k,"mpc_",4);
}
static int config_lire(const char*path,int preset);
static void config(const char*path){
  snprintf(cfg_path,sizeof cfg_path,"%s",path);
  for(int i=0;i<8;i++){char p[220];snprintf(pr_nom[i],24,"Preset %d",i+1);pr_chemin(p,sizeof p,i);if(!access(p,R_OK))pr_la|=1<<i;}
  config_lire(path,0);if(pr_actif>=0&&!(pr_la>>pr_actif&1))pr_actif=-1;if(pr_actif>=0)pr_sel=pr_actif;
}
static int config_lire(const char*path,int preset){
  FILE*f=fopen(path,"r");if(!f&&preset)return 0;
  static const char*xn[3]={"X","Y","Contact"};
  for(int i=0;i<8;i++){sl[i]=(Ctl){20+i,1,0,0,0,""};snprintf(sl[i].nom,24,"CC %d",20+i);}
  for(int i=0;i<16;i++){bt[i]=(Ctl){36+i,0,0,0,0,""};snprintf(bt[i].nom,24,"%d",i+1);}
  for(int i=0;i<3;i++){xyc[i]=(Ctl){28+i,1,0,0,0,""};snprintf(xyc[i].nom,24,"%s",xn[i]);}
  for(int i=0;i<8;i++){ek[i]=(Ctl){102+i,1,1,0,0,""};snprintf(ek[i].nom,24,"Enc %d",i+1);eb[i]=(Ctl){52+i,0,0,0,0,""};snprintf(eb[i].nom,24,"Push %d",i+1);}
  for(int i=0;i<32;i++){static const int lc[4]={0,5,7,2};Ctl*e=&ek[8+i],*b=&eb[8+i];*e=(Ctl){70+i%16,1,1,lc[i/8],i<16?14:13,""};*b=(Ctl){102+i%16,1,0,lc[i/8],i<16?14:13,""};snprintf(e->nom,24,"Live %d",i+1);snprintf(b->nom,24,"Push %d",i+1);}
  if(!f)return 0;
  char l[256];int rel=0;                                       /* rel : fichier deja passe aux encodeurs relatifs */
  while(fgets(l,sizeof l,f)){
    char*k=trim(l),*e;if(!*k||*k=='#'||!(e=strchr(k,'=')))continue;
    *e=0;char*v=trim(e+1);k=trim(k);int n;
    if(preset&&hors_preset(k))continue;
    if(!strcmp(k,"nom"))snprintf(cfg_nom,sizeof cfg_nom,"%s",v);
    else if(!strcmp(k,"canal"))canal=clampi(atoi(v),1,14);
    else if(!strcmp(k,"boutons"))nb_boutons=atoi(v)<=8?8:16;
    else if(!strcmp(k,"bascule")){for(int i=0;i<16;i++)bt[i].mode=atoi(v)!=0;}
    else if(!strcmp(k,"velocite"))velocite=clampi(atoi(v),1,127);
    else if(!strcmp(k,"qlink_colonnes"))qsens=atoi(v)!=0;
    else if(!strcmp(k,"qlink_vue"))qvue8=atoi(v)==8;
    else if(!strcmp(k,"luminosite"))lum=clampi(atoi(v),10,100);
    else if(!strcmp(k,"veille"))veille=clampi(atoi(v),0,60);
    else if(!strcmp(k,"encodeur_vitesse"))enc_vit=clampi(atoi(v),0,2);
    else if(!strcmp(k,"encodeur_fin"))enc_fin=atoi(v)!=0;
    else if(!strcmp(k,"wifi"))wifi_on=atoi(v)!=0;
    else if(!strcmp(k,"theme"))theme=(unsigned)atoi(v)<NTH?atoi(v):0;
    else if(!strcmp(k,"style"))style=atoi(v)==1;
    else if(!strcmp(k,"icones"))icones=atoi(v)==1;
    else if(!strcmp(k,"ecran_qlink"))eg_l=clampi(atoi(v),0,2);
    else if(!strcmp(k,"clips_vue"))cvue16=atoi(v)==16;
    else if(!strcmp(k,"mixer_vue")){mvue16=atoi(v)==16;mvue24=atoi(v)==24;}
    else if(!strcmp(k,"vues")){vues=strtoul(v,0,16)&0xffffff;if(!vues)vues=0xffffff;}
    else if(!strcmp(k,"vues_ordre")){int o[24],n=0;u32 vu=0;char*p=v,*e;
      for(;n<24;p=e+(*e==',')){long x=strtol(p,&e,10);if(e==p)break;if(x>=0&&x<24&&!(vu>>x&1)){vu|=1u<<x;o[n++]=x;}}
      for(int i=0;i<24;i++)if(!(vu>>i&1))o[n++]=i;memcpy(vordre,o,sizeof o);}
    else if(!strcmp(k,"onglets")){int o[10],m=0,p=0,q=0;char*z=v;while(p<10&&sscanf(z,"%d%n",&o[p],&q)==1){z+=q;if(*z==',')z++;if(o[p]<0||o[p]>9||o[p]/5!=p/5)break;m|=1<<o[p++];}
      if(p==10&&m==1023)memcpy(tord,o,sizeof tord);}
    else if(!strcmp(k,"tactile_x"))tac_x=atoi(v);
    else if(!strcmp(k,"tactile_y"))tac_y=atoi(v);
    else if(!strcmp(k,"inverser_x"))inv_x=atoi(v)!=0;
    else if(!strcmp(k,"inverser_y"))inv_y=atoi(v)!=0;
    else if(!strcmp(k,"echanger_xy"))ech_xy=atoi(v)!=0;
    else if(!strcmp(k,"ecran_place"))rs_pos=clampi(atoi(v),0,5);
    else if(!strcmp(k,"mpc_adresse")){if(*v)snprintf(rs_ip,sizeof rs_ip,"%s",v);}
    else if(!strcmp(k,"mpc_mot_de_passe"))snprintf(rs_mdp,sizeof rs_mdp,"%s",v);
    else if(!strcmp(k,"preset_charge"))pr_actif=clampi(atoi(v),0,8)-1;
    else if(sscanf(k,"preset%d",&n)==1&&n>=1&&n<=8){if(*v)snprintf(pr_nom[n-1],24,"%s",v);}
    else if(sscanf(k,"slider%d",&n)==1&&n>=1&&n<=8)setctl(&sl[n-1],v);
    else if(sscanf(k,"bouton%d",&n)==1&&n>=1&&n<=16)setctl(&bt[n-1],v);
    else if(!strcmp(k,"encodeurs_relatifs"))rel=atoi(v);
    else if(!strcmp(k,"cablage"))cablage=atoi(v);
    else if(!strcmp(k,"encodeurs"))enc_n=clampi(atoi(v),0,8);
    else if(sscanf(k,"encodeur%d",&n)==1&&n>=1&&n<=8)setctl(&ek[n-1],v);
    else if(sscanf(k,"poussoir%d",&n)==1&&n>=1&&n<=8)setctl(&eb[n-1],v);
    else if(sscanf(k,"live_nom%d",&n)==1&&n>=1&&n<=4){if(*v)snprintf(pl_nom[n-1],24,"%.14s",v);}
    else if(sscanf(k,"live_enc%d",&n)==1&&n>=1&&n<=32)setctl(&ek[n+7],v);
    else if(sscanf(k,"live_push%d",&n)==1&&n>=1&&n<=32)setctl(&eb[n+7],v);
    else if(sscanf(k,"broches%d",&n)==1&&n>=1&&n<=8)sscanf(v,"%d ,%d ,%d",&enc_br[n-1][0],&enc_br[n-1][1],&enc_br[n-1][2]);
    else if(!strcmp(k,"xy_x"))setctl(&xyc[0],v);
    else if(!strcmp(k,"xy_y"))setctl(&xyc[1],v);
    else if(!strcmp(k,"xy_contact"))setctl(&xyc[2],v);
  }
  fclose(f);
  for(int i=0;i<8;i++)sl[i].type=1;
  for(int i=0;i<NE;i++){ek[i].type=1;if(!rel)ek[i].mode=1;}             /* une seule fois : ensuite chaque choix est garde */
  for(int i=5;i<9;i++)if(tord[i]==9){for(;i<9;i++)tord[i]=tord[i+1];tord[9]=9;}       /* OPTIONS n'est plus un onglet */
  for(int i=0;i<3;i++)xyc[i].type=1;
  if(cablage<2){memcpy(enc_br,enc_def,sizeof enc_br);cablage=2;}
  return 1;
}
static void wctl(FILE*f,const char*k,const Ctl*c){
  fprintf(f,"%s = %d, %s, %s, %s, %d, %d\n",k,c->num,c->nom,c->type?"cc":"note",c->mode?"bascule":"momentane",c->col,c->can);
}
static int config_vers(const char*dest){
  char t[240],k[20];snprintf(t,sizeof t,"%s.neuf",dest);FILE*f=fopen(t,"w");if(!f)return 0;
  fprintf(f,"# Reglages du controleur, ecrits par la page OPTIONS\n# commande = numero, nom, note|cc, momentane|bascule, couleur 0-11, canal (0 = general)\n\n");
  fprintf(f,"nom = %s\ncanal = %d\nboutons = %d\nvelocite = %d\nqlink_colonnes = %d\nqlink_vue = %d\nclips_vue = %d\nmixer_vue = %d\necran_qlink = %d\nstyle = %d\nicones = %d\nluminosite = %d\nwifi = %d\ntheme = %d\nvues = %06x\nvues_ordre = ",cfg_nom,canal,nb_boutons,velocite,qsens,qvue8?8:16,cvue16?16:8,mvue16?16:mvue24?24:8,eg_l,style,icones,lum,wifi_on,theme,vues);for(int i=0;i<24;i++)fprintf(f,"%d%s",vordre[i],i<23?",":"\nonglets = ");for(int i=0;i<10;i++)fprintf(f,"%d%s",tord[i],i<9?",":"\n\n");
  if(!strcmp(dest,cfg_path)){fchmod(fileno(f),0600);fprintf(f,"mpc_adresse = %s\nmpc_mot_de_passe = %s\n",rs_ip,rs_mdp);}   /* jamais dans un preset */
  fprintf(f,"ecran_place = %d\n",rs_pos);
  fprintf(f,"preset_charge = %d\n",pr_actif+1);for(int i=0;i<8;i++)fprintf(f,"preset%d = %s\n",i+1,pr_nom[i]);
  fprintf(f,"veille = %d\nencodeur_vitesse = %d\nencodeur_fin = %d\n",veille,enc_vit,enc_fin);
  for(int i=0;i<8;i++){snprintf(k,20,"slider%d",i+1);wctl(f,k,&sl[i]);}
  for(int i=0;i<16;i++){snprintf(k,20,"bouton%d",i+1);wctl(f,k,&bt[i]);}
  fprintf(f,"\n# encodeurs branches, puis broches CLK, DT, SW de chacun (0 = pas de fil)\nencodeurs = %d\nencodeurs_relatifs = 1\ncablage = %d\n",enc_n,cablage);
  for(int i=0;i<8;i++)fprintf(f,"broches%d = %d,%d,%d\n",i+1,enc_br[i][0],enc_br[i][1],enc_br[i][2]);
  for(int i=0;i<8;i++){snprintf(k,20,"encodeur%d",i+1);wctl(f,k,&ek[i]);snprintf(k,20,"poussoir%d",i+1);wctl(f,k,&eb[i]);}
  for(int i=0;i<4;i++)fprintf(f,"live_nom%d = %s\n",i+1,pl_nom[i]);
  for(int i=0;i<32;i++){snprintf(k,20,"live_enc%d",i+1);wctl(f,k,&ek[8+i]);snprintf(k,20,"live_push%d",i+1);wctl(f,k,&eb[8+i]);}
  fprintf(f,"\n");wctl(f,"xy_x",&xyc[0]);wctl(f,"xy_y",&xyc[1]);wctl(f,"xy_contact",&xyc[2]);
  fprintf(f,"\ntactile_x = %d\ntactile_y = %d\nechanger_xy = %d\ninverser_x = %d\ninverser_y = %d\n",tac_x,tac_y,ech_xy,inv_x,inv_y);
  int ok=!fflush(f)&&!ferror(f)&&!fsync(fileno(f));fclose(f);return ok&&!rename(t,dest);
}
static void config_ecrire(void){config_vers(cfg_path);}

/* ------------------------------------------------ dessin */
static int W=800,H=480,dirty=1;static u32*px;
typedef struct{const char*nom;u32 bg,pan,lin,txt,mut,acc,okc,vid,ico,gri;}Theme;
static const Theme themes[NTH]={      /* fond, panneau, contour, texte, texte discret, accent, connecte, case vide, fond d'icone, gris d'icone */
  {"ORANGE",0x0e1013,0x1c2026,0x343a43,0xece9e2,0x949aa4,0xff9f1c,0x4fd18b,0x14171b,0x2a3038,0x6b7480},
  {"BLEU NUIT",0x0a1020,0x142038,0x2a3d63,0xe6eefc,0x8ea3c8,0x4aa8ff,0x4fd18b,0x0e172b,0x1e2e50,0x647aa6},
  {"VERT TERMINAL",0x050a06,0x0d1a10,0x1f4028,0xc9f7d2,0x72a880,0x3df06a,0x3df06a,0x08110a,0x163020,0x4f8560},
  {"ROUGE SCÈNE",0x0c0506,0x1f0d10,0x4a1e24,0xffe3e0,0xb58387,0xff3b3b,0x4fd18b,0x140809,0x331419,0x8c5a60},
  {"VIOLET",0x100b1a,0x1f1633,0x3d2e61,0xf0e9ff,0xa596c4,0xb77cff,0x4fd18b,0x160f25,0x2e2249,0x7b6aa3},
  {"TURQUOISE",0x071012,0x10262a,0x234a4f,0xe2f7f5,0x86aeb0,0x21d9c4,0x21d9c4,0x0b191c,0x1a383d,0x5b8a8e},
  {"CLAIR",0xe4e6ea,0xffffff,0xb4bac4,0x1b1f26,0x5a6270,0xf07800,0x149a55,0xd8dbe1,0xe9ecf1,0x99a1ae},
  {"CONTRASTE",0x000000,0x101010,0x8a8a8a,0xffffff,0xd0d0d0,0xffe600,0x00ff66,0x000000,0x202020,0x9a9a9a},
  /* contrastes forts : panneaux noirs, contours vifs, couleurs moins attenuees (voir mel) */
  {"CYAN FORT",0x000000,0x000000,0x00b8d4,0xffffff,0xc8f6ff,0x00e5ff,0x00ff66,0x000000,0x062a30,0x8fd8e4},
  {"BLANC FORT",0x000000,0x000000,0xd8d8d8,0xffffff,0xf0f0f0,0xffffff,0x00ff66,0x000000,0x262626,0xb8b8b8},
  {"VERT FORT",0x000000,0x000000,0x00b82e,0xffffff,0xc9ffd6,0x39ff14,0x39ff14,0x000000,0x052b0c,0x8fe0a0},
  {"ROSE FORT",0x000000,0x000000,0xd6249f,0xffffff,0xffd0ef,0xff3ec8,0x00ff66,0x000000,0x33081f,0xe59ac9}};
#define BG themes[theme].bg
#define PAN themes[theme].pan
#define LIN themes[theme].lin
#define TXT themes[theme].txt
#define MUT themes[theme].mut
#define ACC themes[theme].acc
#define OKC themes[theme].okc
#define VID themes[theme].vid
#define ICO themes[theme].ico
#define GRI themes[theme].gri
#define FON (theme>7?ICO:LIN)                                       /* fond gris : sombre dans les contrastes forts */
static void rect(int x,int y,int w,int h,u32 c){
  int x1=clampi(x+w,0,W),y1=clampi(y+h,0,H);x=clampi(x,0,W);y=clampi(y,0,H);
  for(;y<y1;y++)for(int i=x;i<x1;i++)px[y*W+i]=c;
}
static void frame(int x,int y,int w,int h,int t,u32 c){rect(x,y,w,t,c);rect(x,y+h-t,w,t,c);rect(x,y,t,h,c);rect(x+w-t,y,t,h,c);}
static void disc(int cx,int cy,int r,u32 c){for(int y=-r;y<=r;y++){int d=(int)sqrt(r*r-y*y);rect(cx-d,cy+y,2*d+1,1,c);}}
/* formes lissees du style RELIEF */
static void mpt(int x,int y,u32 c,int a){                     /* melange un point, a de 0 a 255 */
  if(a<=0||x<0||y<0||x>=W||y>=H)return;u32*p=px+y*W+x;if(a>=255){*p=c;return;}
  u32 b=*p;*p=((b&0xff00ff)*(256-a)+(c&0xff00ff)*a>>8&0xff00ff)|((b&0xff00)*(256-a)+(c&0xff00)*a>>8&0xff00);
}
static void rondf(float cx,float cy,float r,float t,u32 c){    /* disque, ou anneau d'epaisseur t si t>0 */
  for(int y=(int)(cy-r-1);y<=cy+r+1;y++){float dy=y-cy;for(int x=(int)(cx-r-1);x<=cx+r+1;x++){float dx=x-cx,d2=dx*dx+dy*dy;
    if(d2>(r+1)*(r+1))continue;if(t<=0&&d2<(r-1)*(r-1)&&r>1){mpt(x,y,c,255);continue;}
    if(t>0&&r-t>1&&d2<(r-t-1)*(r-t-1))continue;
    float d=sqrtf(d2),a=r-d+.5f;if(t>0){float b=d-(r-t)+.5f;if(b<a)a=b;}mpt(x,y,c,a>=1?255:(int)(a*255));}}
}
static void trait(float x0,float y0,float x1,float y1,float e,u32 c){  /* trait a bouts ronds */
  float r=e/2,dx=x1-x0,dy=y1-y0,l=dx*dx+dy*dy;
  for(int y=(int)(fminf(y0,y1)-r-1);y<=fmaxf(y0,y1)+r+1;y++)for(int x=(int)(fminf(x0,x1)-r-1);x<=fmaxf(x0,x1)+r+1;x++){
    float t=l>0?((x-x0)*dx+(y-y0)*dy)/l:0;t=t<0?0:t>1?1:t;float ex=x-x0-t*dx,ey=y-y0-t*dy,a=r-sqrtf(ex*ex+ey*ey)+.5f;mpt(x,y,c,a>=1?255:(int)(a*255));}
}
static void rrect(int x,int y,int w,int h,int r,u32 c){        /* rectangle aux coins ronds */
  if(w<=0||h<=0)return;if(r>w/2)r=w/2;if(r>h/2)r=h/2;
  rect(x,y+r,w,h-2*r,c);
  for(int j=0;j<r;j++){float dy=r-j-.5f;int i=0;
    for(;i<r;i++){float dx=r-i-.5f,a=r-sqrtf(dx*dx+dy*dy)+.5f;if(a>=1)break;int v=(int)(a*255);
      mpt(x+i,y+j,c,v);mpt(x+w-1-i,y+j,c,v);mpt(x+i,y+h-1-j,c,v);mpt(x+w-1-i,y+h-1-j,c,v);}
    rect(x+i,y+j,w-2*i,1,c);rect(x+i,y+h-1-j,w-2*i,1,c);}
}
static void pave(int x,int y,int w,int h,u32 c){if(style)rrect(x,y,w,h,7,c);else rect(x,y,w,h,c);}
static void boite(int x,int y,int w,int h,int t,u32 f,u32 b){  /* fond + contour */
  if(style){rrect(x,y,w,h,9,b);rrect(x+t,y+t,w-2*t,h-2*t,9-t,f);}else{rect(x,y,w,h,f);frame(x,y,w,h,t,b);}
}
static int nextc(const char**s){
  int c=(u8)*(*s)++;
  if(c>=0xc0&&**s){int d=(u8)*(*s)++;c=((c&31)<<6)|(d&63);}
  if(c>=32&&c<127)return c-32;
  if(c>=160&&c<256)return c-160+95;
  return '?'-32;
}
static int textw(const Font*f,const char*s){int w=0;while(*s)w+=f->g[nextc(&s)].adv;return w;}
static void text(const Font*f,int x,int y,const char*s,u32 c){
  while(*s){const Glyph*g=&f->g[nextc(&s)];const u8*d=f->d+g->off;
    for(int j=0;j<f->h;j++)for(int i=0;i<g->w;i++){
      int a=d[j*g->w+i],X=x+i,Y=y+j;if(!a||X<0||Y<0||X>=W||Y>=H)continue;
      u32 b=px[Y*W+X],o=0;
      for(int k=0;k<24;k+=8){int B=b>>k&255,C=c>>k&255;o|=(u32)(B+(C-B)*a/255)<<k;}
      px[Y*W+X]=o;}
    x+=g->adv;}
}
static void ctext(const Font*f,int cx,int cy,const char*s,u32 c,int maxw){
  char b[80];snprintf(b,sizeof b,"%s",s);
  while(maxw&&*b&&textw(f,b)>maxw){int n=strlen(b)-1;while(n>0&&((u8)b[n]&0xc0)==0x80)n--;b[n]=0;}
  text(f,cx-textw(f,b)/2,cy-f->h/2,b,c);
}

/* ------------------------------------------------ MIDI et file d'envoi */
static int conn=-1,abonne,mtu=23,absent=1;
static struct{u8 st,a,b;}pl[96];static int npend;                   /* CC continus : seule la derniere valeur compte */
static struct{u8 st,a,b;}fifo[256];static int fh,ft;                /* notes, boutons, commandes : tout part, dans l'ordre */
static void q_clear(void){npend=0;fh=ft=0;}
static void ccq(int ch,int n,int v){
  if(!abonne)return;
  for(int i=0;i<npend;i++)if(pl[i].st==(0xb0|ch)&&pl[i].a==n){pl[i].b=v;return;}
  if(npend<96){pl[npend].st=0xb0|ch;pl[npend].a=n;pl[npend++].b=v;}
}
static void fq(int st,int a,int b){
  if(!abonne||((ft+1)&255)==fh)return;
  fifo[ft].st=st;fifo[ft].a=a;fifo[ft].b=b;ft=(ft+1)&255;
}
static void sccc(int c,int v){fq(0xbf,c,v);}                        /* vers le script : canal 16 */
static int chan(const Ctl*c){return (c->can?c->can:canal)-1;}
static void envoi_bouton(const Ctl*c,int on){
  if(c->type)fq(0xb0|chan(c),c->num,on?127:0);else fq((on?0x90:0x80)|chan(c),c->num,on?velocite:0);
}
#define H_MIDI 8
static int notify_(const u8*d,int n){
  if(demo){printf("MIDI");for(int i=0;i<n;i++)printf(" %02x",d[i]);puts("");return 1;}
  u8 p[256]={0x1b,H_MIDI,0};memcpy(p+3,d,n);
  return send(conn,p,n+3,MSG_DONTWAIT|MSG_NOSIGNAL)==n+3;
}
static void flush_(void){
  int max=clampi(mtu-3,20,200);
  while(abonne&&(fh!=ft||npend)){
    u8 p[200];int n=1,h=fh,k=0;u32 t=now()&0x1fff;p[0]=0x80|t>>7;
    while(h!=ft&&n+4<=max){p[n++]=0x80|(t&127);p[n++]=fifo[h].st;p[n++]=fifo[h].a;p[n++]=fifo[h].b;h=(h+1)&255;}
    while(h==ft&&k<npend&&n+4<=max){p[n++]=0x80|(t&127);p[n++]=pl[k].st;p[n++]=pl[k].a;p[n++]=pl[k++].b;}
    if(!notify_(p,n))return;           /* tampon plein : on reessaie, sans perte */
    fh=h;npend-=k;memmove(pl,pl+k,npend*sizeof pl[0]);
  }
}

/* ------------------------------------------------ etat */
enum{P_CL,P_QL,P_MX,P_VU,P_LE,P_SL,P_BT,P_XY,P_EN,P_OP,P_INFO,P_L1};                   /* P_L1 a P_L1+3 : pages LIVE */
static int secv;static int sect(int p){return p<P_SL?0:p<P_OP?1:p>=P_L1?2:-1;}        /* rubrique : MPC, MIDI, LIVE ; -1 = Connecte et OPTIONS */
static const char*pnom[]={"CLIPS","Q-LINK","MIXER","VUES","LECTURE","SLIDERS","BOUTONS","XY","ENCODEURS","OPTIONS","",pl_nom[0],pl_nom[1],pl_nom[2],pl_nom[3]};
static u32 lien_t,annonce_t,lien_n,relance_t,mpc_t;static int lien_essais,lien_ok,coupures,relances,relances_tot;   /* liaison Bluetooth */
static int annonce_attente(void){return annonce_t!=0;}
static char ble_msg[90]="Bluetooth : démarrage",app_msg[60]="Appairage : aucun";
static int page=P_CL,derniere[3]={P_CL,P_SL,P_L1};
static int sv[8],bon[16],bhold[16],xv=64,yv=64,xon;
static int BAR,M;
#define NT 10
static struct{int on,x,y,t,arg,x0,y0,v0,bouge;u32 t0;}tc[NT];
/* donnees venues du script */
#define GC 8
#define GR 6
static u8 cst[96],cc1[96],cc2[96];static int clw=8,clv,clmsg;static u8 pc1[16],pc2[16],pcok,scv;static u32 clt;     /* clw : pistes affichees, confirme par le script ; clv : script 3.1 */
static char cnom[16][9];static int gpis,gsce,gsel=127;
static u32 sc_t,sc_h;static int sc_ok,sc_mode;
static int eroue[NE],evv[NE],eacc[NE],eon[NE],etient[8];static u32 etf[NE];                 /* encodeurs : valeur, poussoir allume, tenu, dernier fader tourne */
static char qn[16][20],qv[16][16];static int qpos[16],qacc[16],qstep[16];
static struct{int fl,c1,c2,v,db;}mx[16];static u32 mxbas;static int mxhaut,mparam,maction;
static int tplay,trec,tover,tmet,tloop,tbpm,tvue=127,tmix;static char tnom[24],tpre[28];static u32 tcol=0x8d95a1;
/* options */
static int op_cat,op_i,op_lp,sale;                             /* op_lp : page LIVE en cours de reglage */
static int enc_de(int i){return page>=P_L1?8+(page-P_L1)*8+i:page==P_OP&&op_cat==9?8+op_lp*8+i:i;}static u32 sale_t;
static int evr=-1;                                            /* cadenas : page MIDI ou LIVE dont les encodeurs restent actifs partout, -1 aucune */
static int enc_vers(int i){return evr<0?enc_de(i):evr>=P_L1?8+(evr-P_L1)*8+i:i;}
static int kb,kb_maj,kb_pr;                                    /* kb_pr : le clavier nomme un preset */
static char kb_t[24];

/* zones tactiles : chaque dessin declare les siennes, le toucher les relit */
enum{A_NON,A_PAGE,A_SEC,A_CC,A_SL,A_BT,A_XY,A_QL,A_FD,A_STOP,A_MPAR,A_MACT,A_OCAT,A_OIDX,A_OSET,A_PM,A_KEY,A_QVUE,A_QPAGE,A_OVUE,A_MVUE,A_VUE,A_THEME,A_EK,A_WIFI,A_ARRET,A_LUM,A_PSEL,A_PACT,A_RS,A_RSO,A_RSX,A_RSK,A_RSB,A_QMODE,A_STYLE,A_OPT,A_LPG,A_PLEIN,A_CVUE,A_CLIP};
static struct{short x,y,w,h;int a,arg;}hz[320];static int nhz;
static void zone(int x,int y,int w,int h,int a,int arg){if(nhz>=320)fprintf(stderr,"ERREUR trop de zones\n");else{hz[nhz].x=x;hz[nhz].y=y;hz[nhz].w=w;hz[nhz].h=h;hz[nhz].a=a;hz[nhz++].arg=arg;}}
static u32 mel(u32 c,int p){u32 f=BG;if(theme>7&&p<100)p=p*14/10>92?92:p*14/10;int q=100-p;                   /* p % de c, le reste en couleur de fond */
  return (u32)(((c>>16&255)*p+(f>>16&255)*q)/100)<<16|(((c>>8&255)*p+(f>>8&255)*q)/100)<<8|((c&255)*p+(f&255)*q)/100;}
static u32 contraste(u32 c){return (c>>16&255)*3+(c>>8&255)*6+(c&255)>1300?0x101214:0xffffff;}
static u32 coul(int a,int b){int v=a<<7|b,R=(v>>9&31)*255/31,G=(v>>4&31)*255/31,B=(v&15)*17;if(R+G+B<60)R=G=B=110;return (u32)R<<16|G<<8|B;}
static int appuye(int a,int arg){for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==a&&tc[i].arg==arg)return 1;return 0;}
static void tri(int cx,int cy,int r,int d,u32 c){          /* pointe : 0 gauche 1 droite 2 haut 3 bas */
  for(int i=0;i<r;i++){int o=d&1?r/2-i:i-r/2;
    if(d<2)rect(cx+o,cy-i,1,2*i+1,c);else rect(cx-i,cy+o,2*i+1,1,c);}
}
static void bouton(int x,int y,int w,int h,const char*s,int on,u32 c,int a,int arg){
  int ap=appuye(a,arg);
  if(style){boite(x,y,w,h,2,on?c:ap?FON:PAN,on?c:ap?c:LIN);if(!on&&h>30)rect(x+9,y+3,w-18,1,mel(TXT,18));}
  else{rect(x,y,w,h,on?c:ap?FON:PAN);if(!on)frame(x,y,w,h,2,ap?c:LIN);}
  if(s)ctext(textw(&FS,s)>w-8?&FT:&FS,x+w/2,y+h/2,s,on?contraste(c):TXT,w-6);
  zone(x,y,w,h,a,arg);
}
static void fleche(int x,int y,int w,int h,int d,int a,int arg){bouton(x,y,w,h,0,0,ACC,a,arg);tri(x+w/2,y+h/2,13,d,TXT);}
#define CMD(cc,v) A_CC,((cc)|(v)<<8)

/* ------------------------------------------------ pages MPC (script) */
static int sc_vit(void){return sc_ok&&now()-sc_t<7000;}
static u32 stopt;static int stopid=-1;
static void prise(int cx,int cy,u32 c){                       /* fiche : ouvrir le plugin de la piste */
  rect(cx-7,cy-15,4,9,c);rect(cx+3,cy-15,4,9,c);rect(cx-11,cy-7,22,8,c);
  for(int k=0;k<6;k++)rect(cx-10+k,cy+1+k,20-2*k,1,c);rect(cx-2,cy+6,4,9,c);
}
static void barre_pistes(int y,int h){char b[40];
  if(page==P_MX){                                             /* plus serree, pour loger la prise */
    snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+(mvue16?16:GC));fleche(M,y,60,h,0,CMD(60,127));
    ctext(textw(&FS,b)>126?&FT:&FS,M+126,y+h/2,b,TXT,128);fleche(M+192,y,60,h,1,CMD(61,127));
    bouton(M+260,y,52,h,0,0,ACC,CMD(70,6));prise(M+286,y+h/2,TXT);return;}
  fleche(M,y,80,h,0,CMD(60,127));snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+(page==P_MX&&mvue16?16:GC));
  ctext(&FS,M+80+70,y+h/2,b,TXT,136);fleche(M+220,y,80,h,1,CMD(61,127));
}
static void nom2(int cx,int y,const char*n,u32 c,int w){        /* nom sur une ou deux lignes, h 28 */
  if(textw(&FT,n)<=w){ctext(&FT,cx,y+15,n,c,w);return;}
  if(textw(&FP,n)<=w){ctext(&FP,cx,y+14,n,c,w);return;}
  char a[9];snprintf(a,sizeof a,"%s",n);int L=strlen(a),k=0;for(int i=1;i<L;i++)if(a[i]==' ')k=i;
  if(k)a[k++]=0;else k=(L+1)/2;
  char h[9];snprintf(h,sizeof h,"%.*s",k,a);ctext(&FP,cx,y+7,h,c,w);ctext(&FP,cx,y+21,n+k,c,w);
}
static int csel=-1;                                          /* clip selectionne sur la MPC */
static void clip_cmd(int n){if(n<48)sccc(n,127);else sccc(54,n);}
static u32 coul_piste(int c){                                  /* couleur envoyee par le script 3.2, sinon celle du premier clip de la piste */
  if(pcok)return pc1[c]|pc2[c]?coul(pc1[c],pc2[c]):PAN;
  for(int l=0;l<GR;l++){int i=c/8*48+l*8+c%8;if(cst[i]>1)return coul(cc1[i],cc2[i]);}
  return PAN;}
static void draw_clips(void){
  int nc=clw,g=nc>8?4:5,scw=nc>8?48:76,cw=(W-2*M-scw-nc*g)/nc,y0=BAR+32,ch=(H-60-y0-(GR-1)*g)/GR,ph=now()/250&1;char b[40];
  for(int c=0;c<=nc;c++)for(int l=0;l<GR;l++){
    int x=M+c*(cw+g),y=y0+l*(ch+g),w=c==nc?W-M-x:cw,h=ch,i=c/8*48+l*8+c%8;
    if(c==nc){snprintf(b,sizeof b,"%d",gsce+l+1);bouton(x,y,w,h,0,0,ACC,CMD(48+l,127));ctext(&FM,x+w/2,y+h/2,b,TXT,0);continue;}
    if(!l){int se=c==gsel;u32 k=coul_piste(c),tn=cnom[c][0]?se&&k!=PAN?contraste(k):TXT:MUT;        /* bandeau a la couleur de la piste, plein si choisie */
      if(cnom[c][0]){pave(x,BAR+2,w,28,se?k==PAN?FON:k:k==PAN?PAN:mel(k,40));if(se)frame(x-1,BAR+1,w+2,30,2,TXT);}
      if(nc>8)nom2(x+w/2,BAR+2,cnom[c],tn,w-2);else ctext(textw(&FS,cnom[c])>w-6?&FT:&FS,x+w/2,BAR+16,cnom[c],tn,w-6);
      zone(x,BAR,w,32,CMD(73,c));}
    int st=cst[i];u32 full=coul(cc1[i],cc2[i]),dim=mel(full,45);zone(x,y,w,h,A_CLIP,i);
    if(st<=1){pave(x,y,w,h,st?PAN:VID);
      for(int f=0;st&&f<NT;f++)if(tc[f].on&&tc[f].t==A_CLIP&&!tc[f].bouge&&tc[f].arg==i&&now()-tc[f].t0>200){   /* se remplit : nouveau clip */
        u32 k=coul_piste(c);if(k==PAN)k=ACC;int m=clampi((now()-tc[f].t0)*h/1000,0,h);rect(x,y+h-m,w,m,mel(k,45));rect(x+w/2-9,y+h/2-1,19,3,TXT);rect(x+w/2-1,y+h/2-9,3,19,TXT);}}
    else if(st==2){pave(x,y,w,h,dim);if(style)rect(x+7,y+3,w-14,2,mel(full,80));}
    else if(st==4){boite(x,y,w,h,3,full,TXT);tri(x+w/2,y+h/2,nc>8?11:13,1,contraste(full));}
    else if(st==3||st==5)pave(x,y,w,h,ph?full:dim);
    else if(st==7||st==10){pave(x,y,w,h,0xd8322c);disc(x+w/2,y+h/2,9,contraste(0xd8322c));}
    else pave(x,y,w,h,ph?0xd8322c:mel(0xd8322c,35));
    if(st>1&&i==csel){frame(x,y,w,h,3,ACC);for(int k=0;k<11;k++)rect(x+w-14+k,y+3+k,11-k,1,ACC);}                 /* clip selectionne sur la MPC : coin de couleur */
    if(st>1&&st<6)for(int f=0;f<NT;f++)if(tc[f].on&&tc[f].t==A_CLIP&&!tc[f].bouge&&tc[f].arg==i&&now()-tc[f].t0>400){  /* doigt garde */
      int d=now()-tc[f].t0,ro=d>=2000,m=clampi(ro?(d-2000)*w/1000:(d-400)*w/1600,0,w);u32 k=ro?0xd8322c:0x2f7dff;
      pave(x,y,w,h,mel(k,30));rect(x,y,m,h,k);
      if(ro)for(int q=-9;q<10;q++){rect(x+w/2+q-1,y+h/2+q-1,3,3,0xffffff);rect(x+w/2+q-1,y+h/2-q-1,3,3,0xffffff);}
      else for(int q=0;q<14;q++)rect(x+w/2-8+(q<5?q:4+(q-4)),y+h/2+(q<5?q-1:3-(q-4)),3,3,0xffffff);}}
  int y=H-50,h=42;
  fleche(M,y,60,h,0,CMD(60,127));snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+nc);ctext(textw(&FS,b)>120?&FT:&FS,M+124,y+h/2,b,TXT,124);fleche(M+188,y,60,h,1,CMD(61,127));
  fleche(276,y,60,h,2,CMD(62,127));fleche(468,y,60,h,3,CMD(63,127));
  if(clmsg&&now()-clt<6000){rrect(120,190,560,90,10,ACC);u32 k=contraste(ACC);ctext(&FM,400,218,"Script de la MPC trop ancien",k,540);
    snprintf(b,sizeof b,scv?"version %d.%d, il faut la 3.5":"il faut la 3.5",scv/10,scv%10);ctext(&FS,400,254,b,k,540);}
  else clmsg=0;
  {snprintf(b,sizeof b,"Scènes %d-%d",gsce+1,gsce+GR);ctext(textw(&FS,b)>126?&FT:&FS,402,y+h/2,b,TXT,130);}
  for(int k=0;k<2;k++)bouton(540+k*56,y,52,h,k?"16":"8",(nc>8)==k,ACC,A_CVUE,k);
  bouton(660,y,W-M-660,h,"STOP TOUT",stopid>=0,0xd8322c,A_STOP,0);
}
static void gros_potard(int cx,int cy,int r,int v,u32 c){     /* gros points, capuchon en relief ; r = rayon de la couronne */
  int n=r>38?15:r>30?15:13;float pr=r*(r>30?.14f:.145f),rc=r-pr*2-r*.07f;u32 off=mel(LIN,theme>7?38:theme==7?45:85);
  for(int k=0;k<n;k++){float a=(-225+k*270.f/(n-1))*.0174533f,x=cx+cosf(a)*r,y=cy+sinf(a)*r;int on=k*127<=v*(n-1)&&(v||!k);
    rondf(x,y,on?pr+.4f:pr-.8f,0,on?c:off);}
  rondf(cx,cy+2,rc+1,0,mel(LIN,40));rondf(cx,cy,rc,0,mel(TXT,30));rondf(cx,cy+1,rc-2,0,ICO);rondf(cx,cy,rc*.68f,1.6f,mel(TXT,22));
  float a=(-225+v*270/127.f)*.0174533f;trait(cx+cosf(a)*rc*.38f,cy+sinf(a)*rc*.38f,cx+cosf(a)*(rc-5),cy+sinf(a)*(rc-5),r>38?6:4.5f,TXT);
}
static void potard(int cx,int cy,int r,int v,u32 c){
  if(style){gros_potard(cx,cy,r+2,v,c);return;}   /* couronne de points de -135 a +135 degres */
  disc(cx,cy,r-13,ICO);
  for(int k=0;k<=30;k++){float a=(-225+k*9)*.0174533f;disc(cx+(int)lroundf(cosf(a)*r),cy+(int)lroundf(sinf(a)*r),3,k*127<=v*30&&(v||!k)?c:LIN);}
  float a=(-225+v*270/127.f)*.0174533f;
  for(int k=r-32;k<r-16;k++)disc(cx+(int)lroundf(cosf(a)*k),cy+(int)lroundf(sinf(a)*k),2,TXT);
}
static void choix816(int x,int y,int h,int seize,int act){for(int k=0;k<2;k++)bouton(x+k*62,y,58,h,k?"16":"8",seize==k,ACC,act,k);}
static void draw_qlink8(void){                                /* memes places que les 8 encodeurs */
  int g=8,cw=(W-2*M-3*g)/4,y0=BAR+8,ch=(H-58-y0-g)/2;
  for(int l=0;l<2;l++)for(int c=0;c<4;c++){
    int i=qpage*8+l*4+c,x=M+c*(cw+g),y=y0+l*(ch+g),vide=!qn[i][0],ap=appuye(A_QL,i);
    boite(x,y,cw,ch,2,vide?VID:PAN,ap?ACC:vide?PAN:LIN);
    char b[8];snprintf(b,sizeof b,"%d",i+1);text(&FT,x+8,y+6,b,ap?ACC:MUT);
    if(!vide){ctext(&FS,x+cw/2+6,y+19,qn[i],TXT,cw-48);potard(x+cw/2,y+ch/2+8,44,qpos[i],ACC);ctext(&FM,x+cw/2,y+ch-20,qv[i],ACC,cw-12);}
    zone(x,y,cw,ch,A_QL,i);}
}
static void draw_qlink(void){
  if(qvue8)draw_qlink8();else{
  int g=8,cw=(W-2*M-3*g)/4,y0=BAR+8,ch=(H-58-y0-3*g)/4;
  for(int l=0;l<4;l++)for(int c=0;c<4;c++){
    int i=qsens?c*4+l:l*4+c,x=M+c*(cw+g),y=y0+l*(ch+g),vide=!qn[i][0],ap=appuye(A_QL,i),gris=enc_n&&evr<0&&i/8!=qpage;   /* gris : pas pilote par les encodeurs */
    u32 gk=theme>6?mel(TXT,theme>7?30:42):MUT,k=gris?gk:ACC;boite(x,y,cw,ch,2,vide||gris?VID:PAN,ap?ACC:vide||gris?PAN:LIN);
    char b[8];snprintf(b,sizeof b,"%d",i+1);text(&FT,style?x+cw-8-textw(&FT,b):x+8,y+6,b,ap||!gris&&i%8<enc_n?ACC:MUT);
    if(!vide&&style){int w2=cw-82,xm=x+76+w2/2;potard(x+40,y+ch/2+4,ch/2-15>30?30:ch/2-15,qpos[i],k);
      ctext(textw(&FS,qn[i])>w2?&FT:&FS,xm,y+ch/2-9,qn[i],gris?gk:TXT,w2);ctext(textw(&FM,qv[i])>w2?&FS:&FM,xm,y+ch/2+18,qv[i],k,w2);}
    else if(!vide){ctext(&FS,x+cw/2+8,y+17,qn[i],gris?gk:TXT,cw-44);ctext(&FM,x+cw/2,y+48,qv[i],k,cw-12);
      rect(x+8,y+ch-14,cw-16,7,FON);rect(x+8,y+ch-14,(cw-16)*qpos[i]/127,7,k);}
    zone(x,y,cw,ch,A_QL,i);}
  }
  int y=H-50,h=42;
  fleche(M,y,60,h,0,CMD(107,1));pave(M+64,y,140,h,mel(tcol,40));ctext(&FS,M+134,y+h/2,tnom[0]?tnom:"-",TXT,134);fleche(M+208,y,60,h,1,CMD(107,2));
  for(int k=0;k<2;k++){fleche(M+276+k*102,y,42,h,k,A_QMODE,k);}
  ctext(&FT,M+348,y+h/2,"MODE",appuye(A_QMODE,0)||appuye(A_QMODE,1)?TXT:ACC,58);
  for(int k=0;k<2;k++)zone(M+274+k*74,y-4,74,h+8,A_QMODE,k);                    /* moitie gauche : precedent, droite : suivant */
  bouton(M+428,y,86,h,"PLUGIN",0,ACC,CMD(70,6));
  if(qvue8||enc_n)for(int k=0;k<2;k++)bouton(M+520+k*66,y,62,h,k?"9-16":"1-8",qpage==k,ACC,A_QPAGE,k);
  choix816(668,y,h,!qvue8,A_QVUE);
}
static const char*mpn[6]={"VOLUME","PAN","SEND 1","SEND 2","SEND 3","SEND 4"},*man[4]={"MUTE","SOLO","ARMER","SÉLECTION"};
static u32 mac_(int i){static const u32 m[3]={0xff9f1c,0x4a7dff,0xd8322c};return i<3?m[i]:TXT;}
static int plein;                                             /* mixeur en plein ecran : sans barre du haut ni du bas */
static int plmx(void){return plein&&page==P_MX&&!rs_on&&!verrou&&sc_vit();}
#define BAS (plmx()?2:58)
#define FY0 (BAR+44)
#define FH (H-BAS-88-FY0)
#define FH16 ((H-BAS-BAR-16)/2-(mvue24?40:48))
static u32 eteint(u32 k,int c){return mx[c].fl&1?mel(TXT,32):k;}     /* piste en mute : grise, seul son bandeau reste en couleur */
static void cadenas(int cx,int cy,u32 c){                      /* petit cadenas, 12 x 15 */
  rect(cx-4,cy-7,8,2,c);rect(cx-5,cy-6,2,6,c);rect(cx+3,cy-6,2,6,c);rect(cx-6,cy-1,12,9,c);}
static void coins(int cx,int cy,u32 c,int sort){               /* quatre coins : plein ecran, ou retour */
  for(int a=-1;a<2;a+=2)for(int b=-1;b<2;b+=2){int x=cx+a*(sort?4:11),y=cy+b*(sort?3:8),u=sort?a:-a,v=sort?b:-b;
    rect(u>0?x:x-7,y-1,8,3,c);rect(x-1,v>0?y:y-6,3,7,c);}
}
static void choisie(int x,int y,int w,int h){frame(x-3,y-3,w+6,h+6,3,TXT);}
static void valeur_mixer(char*b,int n,int c){int v=mx[c].v;
    if(mparam==0){int d=mx[c].db-1000;if(d<=-990)snprintf(b,n,"-inf");else snprintf(b,n,"%s%d.%d",d<0?"-":"+",abs(d)/10,abs(d)%10);}
    else if(mparam==1){int p=(v-8192)*100/8192;if(abs(p)<1)snprintf(b,n,"C");else snprintf(b,n,"%s%d",p<0?"L":"R",abs(p)/2);}
    else snprintf(b,n,"%d %%",(v*100+8191)/16383);
}
static void capuchon(int x,int y,int w,u32 c){                /* tete de fader */
  if(!style){rect(x,y,w,10,c);return;}
  rrect(x,y-3,w,16,5,c);rect(x+8,y+4,w-16,2,contraste(c));
}
static void draw_mixer16(int nc){                             /* deux rangees de nc (8, ou 4 comme les encodeurs), M S R toujours visibles */
  int sw=(W-2*M+6)/nc,ch=(H-BAS-BAR-16)/2;char b[24];static const char*let[3]={"M","S","R"};
  for(int c=0;c<nc*2;c++){
    int x=M+c%nc*sw,w=sw-6,y0=BAR+8+c/nc*(ch+8);if(!(mx[c].fl&8)){pave(x,y0,w,ch,VID);continue;}
    u32 k=coul(mx[c].c1,mx[c].c2);int se=c==gsel,fw=nc==4?92:40,hb=nc==4?36:26,fy=y0+hb+4,fh=FH16,wn=plmx()&&c==nc-1?w-40:w;u32 kb=k;k=eteint(k,c);
    pave(x,y0,wn,hb,se?kb:mel(kb,40));u32 tn=se?contraste(kb):TXT;
    if(nc==4){snprintf(b,sizeof b,"%d",c+1);text(&FS,x+7,y0+hb/2-9,b,tn);ctext(textw(&FM,cnom[c])>wn-34?&FS:&FM,x+wn/2+9,y0+hb/2,cnom[c],tn,wn-30);}
    else ctext(textw(&FS,cnom[c])>wn-6?&FT:&FS,x+wn/2,y0+hb/2,cnom[c],tn,wn-4);zone(x,y0-4,wn,hb+6,CMD(73,c));
    int v=mx[c].v,y=fy+(fh-10)-v*(fh-10)/16383;pave(x,fy,fw,fh,PAN);
    if(mparam==1){int m=fy+fh/2,a=y+5<m?y+5:m,z=y+5<m?m:y+5;rect(x+fw/2-9,a,18,z-a,mel(k,70));rect(x,m,fw,1,LIN);}
    else if(style)rrect(x,y,fw,fy+fh-y,7,mel(k,45));else rect(x,y+5,fw,fy+fh-y-5,mel(k,45));
    capuchon(x,y,fw,appuye(A_FD,c)?TXT:k);
    valeur_mixer(b,sizeof b,c);u32 vc=mx[c].fl&1?mel(TXT,55):TXT;
    if(nc==4){int vy=y>fy+fh-42?y-18:fy+fh-16;                 /* valeur dans le fader : en bas, ou au-dessus de la tete si elle y est */
      for(int d=0;d<9;d++)if(d!=4)ctext(&FM,x+fw/2+(d%3-1)*2,vy+(d/3-1)*2,b,PAN,fw+4);
      ctext(&FM,x+fw/2,vy,b,vc,fw+4);}
    else ctext(&FT,x+fw/2,y0+ch-9,b,vc,fw+4);zone(x,fy-2,fw,ch-hb-2,A_FD,c);
    int bx=x+fw+4,bw=w-fw-4,hh=ch-hb-4,hm=nc==4?hh-44:hh-76;                             /* MUTE en grand (carre en 2 x 4), S et R plus petits dessous */
    bouton(bx,fy,bw,hm,0,mx[c].fl&1,mac_(0),CMD(74,c));ctext(&FM,bx+bw/2,fy+hm/2,nc==4?"MUTE":"M",mx[c].fl&1?contraste(mac_(0)):TXT,bw-4);
    for(int i=1;i<3;i++){int bh=nc==4?hh-hm-4:34;
      bouton(nc==4?bx+(i-1)*(bw/2+2):bx,nc==4?fy+hm+4:fy+hm+4+(i-1)*38,nc==4?bw/2-2:bw,bh,let[i],mx[c].fl>>i&1,mac_(i),CMD(74+i,c));}
    if(se)choisie(x,y0,wn<w?w:w,ch);
  }
  if(nc==4||plmx())return;
  int vide=1,y=BAR+8+ch+8+ch/2;for(int c=8;c<16;c++)if(mx[c].fl&8)vide=0;
  if(vide&&mxhaut)ctext(&FS,W/2,y,"Pas d'autres pistes dans ce projet",MUT,0);
  else if(vide&&mxbas&&now()-mxbas>6000){ctext(&FM,W/2,y-18,"Ancien script encore actif sur la MPC",ACC,W-30);
    ctext(&FS,W/2,y+18,"Copie le nouveau nanopi.lua, puis redémarre la MPC",TXT,W-30);}
}
static void draw_mixer(void){
  if(mvue24||mvue16)draw_mixer16(mvue24?4:8);else{
  int sw=(W-2*M+6)/8;char b[24];
  for(int c=0;c<8;c++){
    int x=M+c*sw,w=sw-6;if(!(mx[c].fl&8)){pave(x,BAR+8,w,H-BAS-8-BAR,VID);continue;}
    u32 k=coul(mx[c].c1,mx[c].c2);int se=c==gsel;
    int wn=plmx()&&c==7?w-40:w;u32 kb=k;k=eteint(k,c);pave(x,BAR+8,wn,30,se?kb:mel(kb,40));ctext(textw(&FS,cnom[c])>wn-6?&FT:&FS,x+wn/2,BAR+23,cnom[c],se?contraste(kb):TXT,wn-4);zone(x,BAR+2,wn,38,CMD(73,c));
    int v=mx[c].v,y=FY0+(FH-10)-v*(FH-10)/16383,ap=appuye(A_FD,c);pave(x,FY0,w,FH,PAN);
    if(mparam==1){int m=FY0+FH/2,a=y+5<m?y+5:m,z=y+5<m?m:y+5;rect(x+w/2-11,a,22,z-a,mel(k,70));rect(x,m,w,1,LIN);}
    else if(style)rrect(x,y,w,FY0+FH-y,7,mel(k,45));else rect(x,y+5,w,FY0+FH-y-5,mel(k,45));
    capuchon(x,y,w,ap?TXT:k);
    int tx=x+4;static const char*let[3]={"M","S","R"};
    for(int i=0;i<3;i++)if(mx[c].fl&1<<i){rect(tx,FY0+4,22,20,mac_(i));ctext(&FT,tx+11,FY0+14,let[i],contraste(mac_(i)),0);tx+=25;}
    valeur_mixer(b,sizeof b,c);
    ctext(&FS,x+w/2,FY0+FH+13,b,mx[c].fl&1?mel(TXT,55):TXT,w);zone(x,FY0,w,FH+22,A_FD,c);
    int on=maction<3?mx[c].fl>>maction&1:se;
    bouton(x,H-BAS-60,w,56,man[maction],on,mac_(maction),CMD(maction==3?73:74+maction,c));
    if(se)choisie(x,BAR+8,w,H-BAS-BAR-12);
  }
  }
  if(plmx()){int kx=W-M-40;bouton(kx,3,38,38,0,0,ACC,A_PLEIN,0);coins(kx+19,22,TXT,1);zone(kx-4,0,W-kx+4,46,A_PLEIN,0);return;}
  int y=H-50,h=42,gd=mvue16||mvue24,fw=gd?230:114,x2=332+fw+4;barre_pistes(y,h);bouton(566,y,46,h,0,0,ACC,A_PLEIN,1);coins(589,y+h/2,TXT,0);
  char t[32];bouton(332,y,fw,h,0,0,ACC,A_MPAR,0);snprintf(t,sizeof t,gd?"FADER : %s":"F. : %s",mpn[mparam]);ctext(gd?&FS:textw(&FT,t)>fw-8?&FP:&FT,332+fw/2,y+h/2,t,ACC,fw-6);
  if(!gd){bouton(x2,y,fw-2,h,0,0,ACC,A_MACT,0);snprintf(t,sizeof t,"T. : %s",man[maction]);ctext(textw(&FT,t)>fw-10?&FP:&FT,x2+fw/2-1,y+h/2,t,mac_(maction),fw-6);}
  static const char*vm[3]={"2 x 4","8","16"};
  for(int k=0;k<3;k++)bouton(618+k*58,y,54,h,vm[k],k==(mvue24?0:1+mvue16),ACC,A_MVUE,k);
}
/* petites images des fenetres, dessinees sur une grille 40 x 26 */
static const char*vnom[24]={"Principal","Arrangement","Matrice clips","Éditeur clip","Grille","Liste",
 "Plugin / piste","Mixeur pistes","Mixeur pads","XYFX","Step séq.","Vue pistes",
 "Mute pistes","Mute pads","Édit. sample","Sampler","Looper","Navigateur",
 "Sounds","Édit. Q-Link","MIDI Learn","MIDI Control","Song","Arpégiateur"};
/* second jeu d'icones : symboles au trait, dessines pour ce boitier, grille 40 x 26 */
static void icone2(int n,int X,int Y,float S){
  static const u8 fam[24]={0,1,1,1,1,1,2,3,3,2,4,3,5,5,2,2,4,0,2,2,5,5,1,4};
  static const u32 fc[6]={0xffb020,0xff7a3c,0x4aa8ff,0x35d0a0,0xb98cff,0xff5a6e};
  int fort=theme>=7&&theme<12;u32 A=fc[fam[n]],T=fort?0xffffff:TXT,B=mel(A,theme==6?26:22);float e=S*1.7f>2?S*1.7f:2;
#define PX(a) (X+(a)*S)
#define PY(a) (Y+(a)*S)
#define L(c,x0,y0,x1,y1) trait(PX(x0),PY(y0),PX(x1),PY(y1),e,c)
#define D(c,x,y,r) rondf(PX(x),PY(y),(r)*S,0,c)
#define C(c,x,y,r) rondf(PX(x),PY(y),(r)*S,e,c)
#define P(c,x,y,w,h) rrect((int)PX(x),(int)PY(y),(int)((w)*S+.5f),(int)((h)*S+.5f),(int)(S*1.2f)+1,c)
  rrect(X,Y,(int)(40*S),(int)(26*S),(int)(3.5f*S)+2,B);
  int i,j;
  switch(n){
  case 0:P(A,10,4,9,8);P(T,21,4,9,8);P(T,10,14,9,8);P(T,21,14,9,8);break;
  case 1:P(T,6,5,12,4);P(A,12,11,17,4);P(T,8,17,9,4);P(T,20,17,13,4);L(A,31,3,31,23);break;
  case 2:for(i=0;i<4;i++)for(j=0;j<3;j++)P((i+j*2)%5==1?A:T,7+i*7,4+j*6.5f,5,4.6f);break;
  case 3:L(T,6,5,34,5);L(T,6,21,34,21);P(A,8,8.5f,9,3.4f);P(T,18,13.5f,7,3.4f);P(A,27,8.5f,6,3.4f);break;
  case 4:for(i=0;i<4;i++)L(T,8+i*8,4,8+i*8,22);L(T,8,10,32,10);L(T,8,16,32,16);D(A,12,13,2.2f);D(A,20,19,2.2f);D(A,28,7,2.2f);break;
  case 5:for(i=0;i<3;i++){D(i==1?A:T,9,6+i*7,1.9f);L(i==1?A:T,15,6+i*7,i==2?26:32,6+i*7);}break;
  case 6:L(A,17,3.5f,17,8);L(A,23,3.5f,23,8);P(T,13,8,14,6);D(T,20,14,5);L(A,20,19,20,23);break;
  case 7:for(i=0;i<3;i++){static const float h[3]={15,8,12};L(T,11+i*9,4,11+i*9,22);P(A,7.7f+i*9,h[i]-2,6.6f,4);}break;
  case 8:for(i=0;i<2;i++)for(j=0;j<2;j++)P(i==j?A:T,6+i*9,4.5f+j*9,7.5f,7.5f);L(T,30,4,30,22);P(A,26.7f,9,6.6f,4);break;
  case 9:L(T,20,3,20,23);L(T,7,13,33,13);D(B,26,8,4.4f);D(A,26,8,3.2f);break;
  case 10:for(i=0;i<4;i++)for(j=0;j<2;j++)P((i*3+j)%4==0||i==2&&j?A:T,5+i*7.8f,5+j*9,6,7);break;
  case 11:for(i=0;i<3;i++){D(A,9,6+i*7,2.4f);P(T,14,4+i*7,i==1?13:19,4);}break;
  case 12:P(T,8,10,5,6);for(i=0;i<8;i++)L(T,13+i*.8f,10-i*.7f,13+i*.8f,16+i*.7f);L(A,25,9,33,17);L(A,33,9,25,17);break;
  case 13:for(i=0;i<3;i++)for(j=0;j<3;j++)P(T,11+i*6.5f,3.6f+j*6.5f,5,5);L(B,8,23.5f,32,2.5f);L(A,9,22,31,4);break;
  case 14:for(i=0;i<9;i++){static const float h[9]={2,5,9,6,10,7,4,6,2};L(i>2&&i<6?A:T,8+i*3,13-h[i]*.9f,8+i*3,13+h[i]*.9f);}break;
  case 15:P(A,16.5f,3,7,12);D(A,20,6,3.4f);D(A,20,12,3.4f);L(T,12.5f,11,14,15);L(T,14,15,20,18);L(T,20,18,26,15);L(T,26,15,27.5f,11);L(T,20,18,20,22.5f);L(T,15.5f,22.5f,24.5f,22.5f);break;
  case 16:C(T,20,13,9);D(A,20,13,2.8f);for(i=0;i<6;i++)L(A,26+i*.6f,8.5f+i*.1f,29-i*.0f,13-i*.6f);break;
  case 17:P(T,7,5,11,6);P(T,7,8,26,14);P(A,9.5f,12,21,7.5f);break;
  case 18:L(T,16,18,16,5);L(T,16,5,28,3.5f);L(T,28,3.5f,28,16);D(A,13,19,3.6f);D(A,25,17,3.6f);break;
  case 19:for(i=0;i<9;i++){float a=(-225+i*33.75f)*.0174533f;D(i<6?A:T,20+cosf(a)*10.2f,14+sinf(a)*10.2f,1.45f);}D(T,20,14,6);L(B,20,14,23.2f,10.8f);break;
  case 20:case 21:C(T,14,13,9);for(i=0;i<5;i++){float a=(180+i*45)*.0174533f;D(A,14+cosf(a)*5,14+sinf(a)*5,1.4f);}
    if(n==20){L(A,31,8,31,18);L(A,26,13,36,13);}else{L(T,31,4,31,22);P(A,27.7f,8,6.6f,4);}break;
  case 22:P(A,6,5,8,7);P(T,16,5,8,7);P(T,26,5,8,7);L(T,8,19,31,19);L(T,27,15.5f,31.5f,19);L(T,27,22.5f,31.5f,19);break;
  case 23:{static const float h[5]={20,15,9,5,11};for(i=0;i<4;i++)L(T,8+i*6,h[i],14+i*6,h[i+1]);for(i=0;i<5;i++)D(A,8+i*6,h[i],2.5f);}break;
  }
#undef PX
#undef PY
#undef L
#undef D
#undef C
#undef P
}
static void icone(int n,int X,int Y,int S){               /* S = echelle x 10 */
  if(icones){icone2(n,X,Y,S/10.f);return;}
  const u32 C[9]={ICO,GRI,TXT,ACC,0x4a9dff,0x45d15a,0xff4b3e,0xb45cff,0xffdd33};
#define R(c,x,y,w,h) rect(X+(x)*S/10,Y+(y)*S/10,((x)+(w))*S/10-(x)*S/10,((y)+(h))*S/10-(y)*S/10,C[c])
#define O(c,x,y,r) disc(X+(x)*S/10,Y+(y)*S/10,(r)*S/10,C[c])
  int i,j;R(1,-1,-1,42,28);R(0,0,0,40,26);
  switch(n){
  case 0:R(4,2,2,17,7);R(1,21,2,17,7);R(1,2,11,17,13);R(3,21,11,17,13);R(2,4,4,9,2);R(2,23,14,13,2);R(2,23,18,8,2);break;
  case 1:R(4,2,4,14,4);R(4,20,4,10,4);R(3,7,10,20,4);R(5,2,16,9,4);R(5,14,16,22,4);R(7,12,21,14,3);R(2,18,1,1,24);break;
  case 2:for(i=0;i<5;i++)for(j=0;j<4;j++)R((i*3+j*5)%4?1+(i%5)+2:1,2+i*7+(i>0),2+j*6,6,4);break;
  case 3:for(i=0;i<6;i++){R(2,1,1+i*4,5,3);R(1,7,4+i*4,32,1);}R(3,9,17,7,3);R(3,17,13,5,3);R(3,23,9,8,3);R(3,32,5,6,3);break;
  case 4:for(i=0;i<8;i++)R(1,3+i*5,1,1,24);R(8,4,3,3,4);R(8,19,3,3,4);R(8,29,3,3,4);R(5,9,10,3,4);R(5,24,10,3,4);for(i=0;i<7;i++)R(6,4+i*5,18,3,4);break;
  case 5:for(i=0;i<5;i++){R(i==2?3:1,3,2+i*5,34,3);R(2,4,3+i*5,5,1);R(2,14,3+i*5,8,1);}break;
  case 6:for(i=0;i<4;i++){O(2,6+i*9,8,3);O(3,6+i*9,18,3);R(0,6+i*9,5,1,3);R(0,6+i*9,15,1,3);}R(4,2,1,36,2);break;
  case 7:for(i=0;i<5;i++){static const int h[5]={7,12,4,15,9};R(1,5+i*7,3,2,20);R(4+(i==2)*2,3+i*7,3+h[i],6,4);}break;
  case 8:for(i=0;i<4;i++)for(j=0;j<2;j++)R(3,2+i*5,14+j*6-0,4,5);for(i=0;i<3;i++){R(1,26+i*5,3,1,20);R(2,25+i*5,6+i*5,3,3);}R(1,2,3,19,8);break;
  case 9:R(1,26,1,1,24);R(1,1,9,38,1);O(3,26,9,4);O(8,26,9,2);break;
  case 10:for(i=0;i<8;i++)for(j=0;j<3;j++)R((i+j*3)%4==0?(j==0?3:j==1?4:5):1,2+i*5-(i>3?0:1),3+j*7,4,5);break;
  case 11:for(i=0;i<4;i++){R(4+i,2,2+i*6,10,4);R(1,14,2+i*6,24,4);R(4+i,15+i*2,3+i*6,8,2);}break;
  case 12:for(i=0;i<4;i++)for(j=0;j<2;j++)R((i+j)%3==1?6:4,2+i*9+(i>1),3+j*11,8,9);R(2,14,4,2,6);R(2,17,4,2,6);break;
  case 13:for(i=0;i<4;i++)for(j=0;j<4;j++)R((i*2+j)%5==1?6:3,8+i*6,2+j*6,5,4);break;
  case 14:for(i=0;i<18;i++){static const int h[18]={3,7,12,20,16,22,14,10,18,12,7,9,5,8,4,3,2,1};R(4,2+i*2,13-h[i]/2,1,h[i]);}R(3,8,1,1,24);R(3,28,1,1,24);break;
  case 15:R(2,16,3,8,12);O(2,20,4,4);O(2,20,14,4);R(2,19,18,2,4);R(2,14,22,12,2);O(6,34,5,3);break;
  case 16:O(3,20,13,11);O(0,20,13,7);O(6,20,13,3);R(0,30,2,3,8);tri(X+29*S/10,Y+7*S/10,7*S/10,1,C[3]);break;
  case 17:R(8,4,5,12,4);R(8,4,8,32,15);R(3,4,11,32,12);R(2,8,14,16,2);R(2,8,18,11,2);break;
  case 18:for(i=0;i<3;i++){R(5+i,2+i*13,4,10,18);O(2,7+i*13,11,3);R(2,4+i*13,18,6,1);}break;
  case 19:for(i=0;i<4;i++)for(j=0;j<2;j++){O(j?1:3,7+i*9,7+j*11,3);R(0,7+i*9,4+j*11,1,3);}R(2,1,13,38,1);break;
  case 20:case 21:O(2,n==20?20:13,13,11);O(0,n==20?20:13,13,9);{int c=n==20?20:13;O(2,c-6,13,1);O(2,c+6,13,1);O(2,c-4,8,1);O(2,c+4,8,1);O(2,c,6,1);}
    if(n==20){R(3,30,17,8,2);R(3,33,14,2,8);}else{R(1,31,3,2,20);R(3,28,9,8,4);}break;
  case 22:for(i=0;i<4;i++){R(4+i,3,2+i*6,7,4);R(2,13,3+i*6,14+(i%2)*6,2);R(1,35,2+i*6,3,4);}break;
  case 23:for(i=0;i<6;i++){static const int h[6]={18,13,8,3,8,13};R(3,3+i*6,h[i],5,4);R(1,3+i*6,23,5,1);}break;
  }
#undef R
#undef O
}
static int vtient=-1,vpose;                                    /* vue tenue par un doigt ; ecran a jour depuis le dernier echange */
static void draw_vues(void){                                  /* se redimensionne au nombre de fenetres choisies */
  int l[24],n=0,g=8,LW=W-2*M,LH=H-BAR-18,cols=1,best=0;
  for(int i=0;i<24;i++)if(vues>>vordre[i]&1)l[n++]=vordre[i];
  for(int c=1;c<=6&&c<=n;c++){int r=(n+c-1)/c,cw=(LW-(c-1)*g)/c,ch=(LH-(r-1)*g)/r,lab=ch>170?44:ch>120?34:28;
    int e=(cw-14)*10/42,f=(ch-lab-10)*10/28;if(f<e)e=f;if(e>best){best=e;cols=c;}}
  int rows=(n+cols-1)/cols,cw=(LW-(cols-1)*g)/cols,ch=(LH-(rows-1)*g)/rows,lab=ch>170?44:ch>120?34:28,S=clampi(best,10,70);
  const Font*f=ch>170&&cw>230?&FM:ch>120&&cw>150?&FS:&FT;
  int d=-1;if(vtient>=0)for(int k=0;k<NT;k++)if(tc[k].on&&tc[k].t==A_VUE&&tc[k].arg==vtient)d=k;
  for(int q=0;q<=n;q++){int k=q,vol=0;if(q==n){if(d<0)break;vol=1;for(k=0;k<n-1&&l[k]!=vtient;k++);}int i=l[k],r=k/cols,der=r==rows-1?n-r*cols:cols;      /* derniere rangee centree */
    int x=M+(LW-der*cw-(der-1)*g)/2+k%cols*(cw+g),y=BAR+9+r*(ch+g),on=i==tvue,ap=vol||appuye(A_VUE,i);
    if(vol){x=clampi(tc[d].x-cw/2,0,W-cw);y=clampi(tc[d].y-ch/2-12,BAR,H-ch);rect(x+6,y+6,cw,ch,0);}
    else if(d>=0&&i==vtient){zone(x,y,cw,ch,A_VUE,i);rect(x,y,cw,ch,VID);frame(x,y,cw,ch,2,mel(ACC,45));continue;}
    boite(x,y,cw,ch,on?3:2,on?mel(ACC,28):ap?FON:PAN,on||ap?ACC:LIN);
    icone(i,x+(cw-40*S/10)/2,y+(ch-lab-26*S/10)/2+3,S);
    static const char*pm[5]={0,"Pan / Volume","Entrée/Sortie","Send","Effets"};      /* pages du mixeur, un appui chacune */
    const char*nm=i==7&&on&&tmix?pm[tmix]:vnom[i];
    if(i==7)for(int z=0;z<4;z++)disc(x+cw-7,y+10+z*9,3,on&&tmix==z+1?ACC:GRI);
    ctext(textw(f,nm)>cw-10?&FT:f,x+cw/2,y+ch-lab/2-1,nm,on?TXT:TXT,cw-6);if(!vol)zone(x,y,cw,ch,A_VUE,i);}
  vpose=1;
}
static void draw_lecture(void){
  char b[40];int y=BAR+12,h=66,mw=(W-2*M-12)/2,x2=M+mw+12;
  fleche(M,y,80,h,0,CMD(107,1));pave(M+86,y,mw-172,h,mel(tcol,40));ctext(&FM,M+mw/2,y+h/2,tnom[0]?tnom:"-",TXT,mw-180);fleche(M+mw-80,y,80,h,1,CMD(107,2));
  bouton(x2,y,80,h,0,0,ACC,CMD(109,127));ctext(&FL,x2+40,y+h/2-2,"-",TXT,0);bouton(x2+mw-80,y,80,h,0,0,ACC,CMD(109,1));ctext(&FL,x2+mw-40,y+h/2-2,"+",TXT,0);
  snprintf(b,sizeof b,"%d.%d",tbpm/10,tbpm%10);ctext(&FL,x2+mw/2,y+26,b,TXT,0);ctext(&FT,x2+mw/2,y+56,"BPM",MUT,0);
  y+=h+10;h=56;
  fleche(M,y,80,h,0,CMD(108,1));pave(M+86,y,mw-172,h,PAN);ctext(&FT,M+mw/2,y+13,"PRESET",MUT,0);ctext(&FS,M+mw/2,y+36,tpre[0]?tpre:"-",TXT,mw-180);fleche(M+mw-80,y,80,h,1,CMD(108,2));
  bouton(x2,y,mw/2-5,h,"TAP TEMPO",0,ACC,CMD(71,8));bouton(x2+mw/2+5,y,mw-mw/2-5,h,"MÉTRONOME",tmet,ACC,CMD(71,6));
  y+=h+12;h=(H-12-y-10)/2;int w=(W-2*M-30)/4;
  const struct{const char*n;int id;u32 c;}t[8]={{"LECTURE",1,0x45d15a},{"DU DÉBUT",2,0x45d15a},{"STOP",3,ACC},{"REC",4,0xd8322c},{"OVERDUB",5,0xd8322c},{"BOUCLE",7,0x4a9dff},{"ANNULER",9,ACC},{"RÉTABLIR",10,ACC}};
  int ph=now()/250&1;
  for(int i=0;i<8;i++){int on=i==0?tplay:i==3?trec==2||(trec==1&&ph):i==4?tover==2||(tover==1&&ph):i==5?tloop:0;
    bouton(M+i%4*(w+10),y+i/4*(h+10),w,h,t[i].n,on,t[i].c,CMD(71,t[i].id));}
}
/* ------------------------------------------------ pages MIDI (a soi) */
static void draw_sliders(void){
  int s=(W-2*M)/8,y=BAR+M+34,h=H-y-M-28;char b[8];
  for(int i=0;i<8;i++){int w=s-16,x=M+i*s+8,f=sv[i]*(h-6)/127;u32 k=pal[sl[i].col];
    snprintf(b,sizeof b,"%d",sv[i]);ctext(&FM,x+w/2,y-20,b,TXT,0);
    if(style){rrect(x,y,w,h,10,PAN);rrect(x,y+h-f-6,w,f+6,8,mel(k,50));int yc=clampi(y+h-f-10,y,y+h-18);rrect(x,yc,w,18,6,k);rect(x+10,yc+8,w-20,2,contraste(k));}
    else{rect(x,y,w,h,PAN);rect(x,y+h-f-6,w,f+6,mel(k,50));rect(x,y+h-f-6,w,6,k);}
    ctext(&FS,x+w/2,y+h+16,sl[i].nom,MUT,w+14);zone(M+i*s,BAR+4,s,H-BAR-4,A_SL,i);}
}
static void draw_boutons(void){
  int g=10,r=nb_boutons/4,w=(W-2*M-3*g)/4,h=(H-BAR-2*M-(r-1)*g)/r;
  for(int i=0;i<nb_boutons;i++){int x=M+i%4*(w+g),y=BAR+M+i/4*(h+g);u32 k=pal[bt[i].col];
    if(style){boite(x,y,w,h,3,bon[i]?k:mel(k,20),bon[i]?TXT:mel(k,70));if(!bon[i])rrect(x+w/2-w/6,y+h-13,w/3,5,2,mel(k,85));}
    else{rect(x,y,w,h,bon[i]?k:mel(k,16));if(!bon[i])frame(x,y,w,h,2,mel(k,55));}
    ctext(&FM,x+w/2,y+h/2,bt[i].nom,bon[i]?contraste(k):TXT,w-12);
    if(bt[i].mode)ctext(&FT,x+w-14,y+13,"B",bon[i]?contraste(k):mel(k,80),0);
    zone(x,y,w,h,A_BT,i);}
}
static void xygeo(int*x,int*y,int*w,int*h){*x=M;*y=BAR+M;*w=W-2*M-170;*h=H-BAR-2*M;}
static void draw_xy(void){
  int x,y,w,h;char b[8];u32 k=pal[xyc[0].col];xygeo(&x,&y,&w,&h);pave(x,y,w,h,PAN);
  for(int i=1;i<4;i++){rect(x+w*i/4,y,1,h,LIN);rect(x,y+h*i/4,w,1,LIN);}
  int cx=x+22+xv*(w-44)/127,cy=y+h-22-yv*(h-44)/127,rx=x+w+85;
  rect(cx-1,y,2,h,mel(k,55));rect(x,cy-1,w,2,mel(k,55));disc(cx,cy,xon?22:14,k);
  ctext(&FS,rx,y+30,xyc[0].nom,MUT,150);snprintf(b,sizeof b,"%d",xv);ctext(&FL,rx,y+66,b,TXT,0);
  ctext(&FS,rx,y+140,xyc[1].nom,MUT,150);snprintf(b,sizeof b,"%d",yv);ctext(&FL,rx,y+176,b,TXT,0);
  ctext(&FS,rx,y+250,xyc[2].nom,MUT,150);disc(rx,y+284,12,xon?k:LIN);
  zone(x,y,w,h,A_XY,0);
}
/* ------------------------------------------------ options */
enum{O_TYPE,O_MODE,O_COL=16,O_NB=40,O_SENS=44,O_QV=48,O_MV=52,O_VE=56,O_EV=60,O_FIN=64};              /* arg de A_OSET : champ | valeur */
#define OPB (op_cat==9?8+op_lp*8:0)
static Ctl*op_ctl(void){return op_cat==0?&bt[op_i]:op_cat==1?&sl[op_i]:op_cat==6||op_cat==9?(op_i<8?&ek[OPB+op_i]:&eb[OPB+op_i-8]):&xyc[op_i%3];}
static int enc_refaire,wifi_change,arret;static volatile int lum_redess;static void setlum(int X);static u32 arret_t;       /* arret : 0 non, 1 a confirmer, 2 demande, 3 lance */
static int op_bouton(void){return op_cat==0||((op_cat==6||op_cat==9)&&op_i>7);}
static void moinsplus(int x,int y,int w,const char*v,int champ){
  bouton(x,y,64,48,0,0,ACC,A_PM,champ<<1);ctext(&FM,x+32,y+22,"-",TXT,0);
  ctext(&FM,x+w/2,y+23,v,TXT,w-136);bouton(x+w-64,y,64,48,0,0,ACC,A_PM,champ<<1|1);ctext(&FM,x+w-32,y+22,"+",TXT,0);
}
static void assombrir(int x,int y,int w,int h,int p){for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)px[j*W+i]=mel(px[j*W+i],p);}
enum{V_NUM,V_CAN,V_GCAN,V_VEL,V_ENC};
static void moinsplus(int x,int y,int w,const char*v,int champ);
static int mod_ici(void);
static void roue(int cx,int cy,int r,int pos,u32 k){          /* encodeur relatif : roue crantee sans butee, un seul point, de la couleur choisie pour cet encodeur */
  float rc=r*.70f;u32 off=mel(LIN,theme>7?38:theme==7?45:85);
  for(int i=0;i<20;i++){float a=(i*18-90)*.0174533f,c=cosf(a),s=sinf(a);
    trait(cx+c*(rc-5),cy+s*(rc-5),cx+c*rc,cy+s*rc,r*.125f,mel(TXT,40));       /* dents */
    if(i!=pos)rondf(cx+c*r,cy+s*r,r*.09f,0,off);}
  rondf(cx,cy,rc-2.5f,0,mel(TXT,40));rondf(cx,cy+1,rc-4.5f,0,ICO);rondf(cx,cy,rc*.55f,1.6f,mel(TXT,22));
  float a=(pos*18-90)*.0174533f;rondf(cx+cosf(a)*r,cy+sinf(a)*r,r*.17f,0,k);rondf(cx+cosf(a)*rc*.66f,cy+sinf(a)*rc*.66f,r*.095f,0,k);
}
static void draw_encodeurs(void){                             /* memes places que les 8 encodeurs */
  int g=8,cw=(W-2*M-3*g)/4,y0=BAR+8,ch=(H-12-y0-g)/2;char b[24];
  for(int q=0;q<8;q++){int i=enc_de(q),x=M+q%4*(cw+g),y=y0+q/4*(ch+g),la=q<enc_n;u32 k=la?pal[ek[i].col]:MUT;
    boite(x,y,cw,ch,2,la?PAN:VID,appuye(A_EK,i)?k:LIN);
    snprintf(b,sizeof b,"%d",q+1);text(&FT,x+8,y+6,b,MUT);ctext(&FS,x+cw/2+4,y+17,ek[i].nom,la?TXT:MUT,cw-44);
    if(ek[i].mode&&la)roue(x+cw/2,y+ch/2-(style?14:9),style?44:38,eroue[i],k);
    else if(ek[i].mode)ctext(&FM,x+cw/2,y+ch/2-10,"- / +",k,0);
    else{potard(x+cw/2,y+ch/2-(style?14:9),style?43:36,evv[i],k);snprintf(b,sizeof b,"%d",evv[i]);ctext(&FS,x+cw-26,y+ch-52,b,k,0);}
    u32 c=pal[eb[i].col];boite(x+8,y+ch-34,cw-16,26,1,eon[i]?c:mel(c,16),mel(c,55));
    ctext(&FT,x+cw/2,y+ch-20,eb[i].nom,eon[i]?contraste(c):la?TXT:MUT,cw-30);
    zone(x,y,cw,ch,A_EK,i);}
}
static void draw_choix_vues(int x0,int ww){
  int g=5,cw=(ww-5*g)/6,ch=82,n=0;char b[40];
  for(int i=0;i<24;i++){int x=x0+i%6*(cw+g),y=BAR+8+i/6*(ch+g),on=vues>>i&1;n+=on;
    rect(x,y,cw,ch,PAN);icone(i,x+cw/2-30,y+10,15);ctext(textw(&FT,vnom[i])>cw-6?&FP:&FT,x+cw/2,y+ch-14,vnom[i],TXT,cw-4);
    if(on){frame(x,y,cw,ch,3,ACC);rect(x+cw-24,y,24,22,ACC);for(int k=0;k<5;k++)rect(x+cw-19+k,y+10+k,2,3,BG);for(int k=0;k<8;k++)rect(x+cw-15+k,y+14-k,2,3,BG);}
    else{assombrir(x,y,cw,ch,32);frame(x,y,cw,ch,2,LIN);}
    zone(x,y,cw,ch,A_OVUE,i);}
  int y=BAR+8+4*(ch+g)+2,h=H-10-y;snprintf(b,sizeof b,"%d sur 24 affichées",n);ctext(&FS,x0+100,y+h/2,b,TXT,0);
  bouton(x0+ww-200,y,200,h,"TOUT AFFICHER",0,ACC,A_OVUE,99);
}
static void draw_themes(int x0,int ww){                        /* style et icones, puis chaque carte est un petit apercu dans ses propres couleurs */
  int g=7,cw=(ww-3*g)/4,y1=BAR+54,ch=(H-y1-10-2*g)/3,wb=(ww-2*62-3*g)/4;
  static const char*sn[4]={"CLASSIQUE","RELIEF","DESSINS","SYMBOLES"};
  for(int k=0;k<4;k++){int x=x0+(k>1)*(62+2*wb+2*g)+62+(k&1)*(wb+g)-(k>1)*0;if(!(k&1))text(&FT,x-62,BAR+22,k?"Icônes":"Style",MUT);
    bouton(x,BAR+8,wb,38,sn[k],k>1?icones==(k&1):style==(k&1),ACC,A_STYLE,k);}
  for(int i=0;i<NTH;i++){const Theme*t=&themes[i];int x=x0+i%4*(cw+g),y=y1+i/4*(ch+g),w=cw-16;
    rect(x,y,cw,ch,t->bg);rect(x+5,y+5,cw-10,10,t->pan);rect(x+5,y+5,w/3,10,t->acc);
    for(int k=0;k<4;k++){int fx=x+8+k*(w+4)/4,fw=(w-12)/4,fh=34,v=(int[]){17,27,11,22}[k];rect(fx,y+20,fw,fh,t->pan);rect(fx,y+20+fh-v,fw,v,t->lin);rect(fx,y+20+fh-v,fw,4,t->acc);}
    rect(x+8,y+59,w/2-3,13,t->acc);rect(x+8+w/2+3,y+59,w/2-3,13,t->pan);frame(x+8+w/2+3,y+59,w/2-3,13,2,t->lin);
    ctext(textw(&FS,t->nom)>cw-10?&FT:&FS,x+cw/2,y+ch-17,t->nom,t->txt,cw-6);
    frame(x,y,cw,ch,i==theme?4:2,i==theme?t->acc:LIN);zone(x,y,cw,ch,A_THEME,i);}
}

static void draw_presets(int x0,int ww){
  int w=(ww-10)/2,h=60,la=pr_la>>pr_sel&1;char b[60];
  for(int i=0;i<8;i++){int x=x0+(i/4)*(w+10),y=BAR+10+i%4*(h+7),o=pr_la>>i&1,c=i==pr_actif;
    rect(x,y,w,h,o?PAN:VID);if(c)rect(x,y,46,h,ACC);frame(x,y,w,h,i==pr_sel?3:2,i==pr_sel?ACC:LIN);
    snprintf(b,sizeof b,"%d",i+1);ctext(&FM,x+24,y+h/2,b,c?contraste(ACC):o?TXT:MUT,0);
    if(o)text(&FS,x+58,y+(c?10:20),pr_nom[i],TXT);else text(&FS,x+58,y+20,"Vide",MUT);
    if(c)text(&FT,x+58,y+34,"Chargé",ACC);
    zone(x,y,w,h,A_PSEL,i);}
  int y=BAR+10+4*(h+7)+6;
  if(la){int k=(ww-20)/3;bouton(x0,y,k,56,"CHARGER",0,ACC,A_PACT,0);bouton(x0+k+10,y,k,56,pr_conf?"REMPLACER ?":"ENREGISTRER",pr_conf,0xd8322c,A_PACT,1);bouton(x0+2*k+20,y,k,56,"RENOMMER",0,ACC,A_PACT,2);}
  else bouton(x0,y,ww,56,"ENREGISTRER LES RÉGLAGES ACTUELS ICI",0,ACC,A_PACT,1);
  text(&FS,x0,y+66,*pr_msg?pr_msg:pr_conf?"Toucher encore une fois pour remplacer":la?"ENREGISTRER remplace ce preset par les réglages actuels":"Choisir une case, puis enregistrer",*pr_msg||pr_conf?ACC:MUT);
}
static void draw_options(void){
  static const char*cat[10]={"BOUTONS","SLIDERS","XY","GÉNÉRAL","VUES","THÈMES","ENCODEURS","CONFORT","PRESETS","LIVE"};static const int pos[10]={0,1,2,5,6,7,3,8,9,4};char b[40];int x0=160,ww=W-M-x0;
  for(int i=0;i<10;i++)bouton(M,BAR+8+pos[i]*39,132,35,cat[i],op_cat==i,ACC,A_OCAT,i);
  if(op_cat==4)draw_choix_vues(x0,ww);
  ctext(&FT,M+66,H-14,sale?"Enregistrement...":"Enregistré",sale?ACC:MUT,0);
  if(op_cat==5)draw_themes(x0,ww);
  if(op_cat==4||op_cat==5)return;
  if(op_cat==8){draw_presets(x0,ww);return;}
  if(op_cat==7){
    static const char*n[3]={"Veille de l'écran","Vitesse des encodeurs","Réglage fin"};
    static const char*q[3][4]={{"JAMAIS","2 MIN","5 MIN","15 MIN"},{"LENTE","NORMALE","RAPIDE"},{"NON","OUI"}};
    static const char*aide[3][2]={{"La lumière baisse quand on ne touche plus à rien.","Le premier toucher rallume, sans rien déclencher."},
      {"LENTE : un cran = un pas, même en tournant vite.","RAPIDE : accélère deux fois plus que NORMALE."},
      {"Tourner en gardant le bouton enfoncé : très petits pas.","Dans le MIXEUR, le mute part alors en relâchant."}};
    int val[3]={veille<1?0:veille<4?1:veille<10?2:3,enc_vit,enc_fin},op[3]={O_VE,O_EV,O_FIN},nb[3]={4,3,2};
    for(int i=0;i<3;i++){int y=BAR+14+i*122,w=(ww-240-(nb[i]-1)*8)/nb[i];text(&FS,x0,y+14,n[i],TXT);
      for(int k=0;k<nb[i];k++)bouton(x0+240+k*(w+8),y,w,48,q[i][k],val[i]==k,ACC,A_OSET,op[i]+k);
      text(&FT,x0,y+60,aide[i][0],MUT);text(&FT,x0,y+80,aide[i][1],MUT);}
    text(&FS,x0,H-38,"Verrouiller : garder le doigt 2 s sur « Connecté »",TXT);return;}
  if(op_cat==3){
    static const char*n[6]={"Canal MIDI général","Vélocité des boutons","Nombre de boutons","Vue Q-Link","Vue Mixeur","Ordre des 16 Q-Link"};
    static const char*q[4][2]={{"8","16"},{"8","16"},{"8","16"},{"EN LIGNES","EN COLONNES"}};
    int val[4]={nb_boutons==16,!qvue8,mvue16,qsens},op[4]={O_NB,O_QV,O_MV,O_SENS},w=(ww-310)/2,p=63;
    for(int i=0;i<6;i++)text(&FS,x0,BAR+24+i*p,n[i],TXT);
    snprintf(b,sizeof b,"%d",canal);moinsplus(x0+300,BAR+10,ww-300,b,V_GCAN);
    snprintf(b,sizeof b,"%d",velocite);moinsplus(x0+300,BAR+10+p,ww-300,b,V_VEL);
    for(int i=0;i<4;i++)if(i!=2)for(int k=0;k<2;k++)bouton(x0+300+k*(w+10),BAR+10+(i+2)*p,w,48,q[i][k],val[i]==k,ACC,A_OSET,op[i]+k);
    for(int k=0,w3=(ww-320)/3;k<3;k++)bouton(x0+300+k*(w3+10),BAR+10+4*p,w3,48,k?k>1?"16":"8":"2 x 4",k==(mvue24?0:1+mvue16),ACC,A_OSET,O_MV+k);
    ctext(&FT,x0+ww/2,H-18,"Canaux 15 et 16 réservés au script de la MPC",MUT,0);return;}
  int lv=op_cat==9;if(lv)for(int k=0;k<4;k++){int w=(ww-124)/4,x=x0+k*(w+6);bouton(x,BAR+8,w,34,0,op_lp==k,ACC,A_LPG,k);ctext(textw(&FS,pl_nom[k])>w-8?&FT:&FS,x+w/2,BAR+25,pl_nom[k],op_lp==k?contraste(ACC):TXT,w-6);}
  if(lv){bouton(x0+ww-98,BAR+8,98,34,0,0,ACC,A_KEY,998);ctext(&FP,x0+ww-49,BAR+25,"RENOMMER",ACC,94);}
  int n=op_cat==0?nb_boutons:op_cat==6||lv?16:op_cat==1?8:3;if(op_i>=n)op_i=0;
  for(int i=0;i<n;i++){Ctl*c=op_cat==0?&bt[i]:op_cat==1?&sl[i]:op_cat==6||lv?(i<8?&ek[OPB+i]:&eb[OPB+i-8]):&xyc[i];int k=n==3?3:8,w=(ww-(k-1)*6)/k,x=x0+i%k*(w+6),y=BAR+10+i/k*44+lv*40;
    rect(x,y,w,38,i==op_i?pal[c->col]:mel(pal[c->col],25));if(i==op_i)frame(x,y,w,38,3,TXT);
    ctext(&FT,x+w/2,y+19,c->nom,i==op_i?contraste(pal[c->col]):TXT,w-8);zone(x,y,w,38,A_OIDX,i);}
  Ctl*c=op_ctl();int y=BAR+(n>8?106:62)+lv*38,d=(H-12-y)/4,m=(ww-12)/2,x2=x0+m+12;
  text(&FT,x0,y+16,"Nom",MUT);bouton(x0+70,y,m-70,48,0,0,ACC,A_KEY,999);ctext(&FS,x0+70+(m-70)/2,y+24,c->nom,TXT,m-84);
  text(&FT,x2,y+16,c->type?"CC":"Note",MUT);snprintf(b,sizeof b,"%d",c->num);moinsplus(x2+60,y,m-60,b,V_NUM);y+=d;
  int pb=op_bouton();
  if(pb){text(&FT,x0,y+16,"Envoie",MUT);bouton(x0+70,y,(m-78)/2,48,"NOTE",!c->type,ACC,A_OSET,O_TYPE);bouton(x0+78+(m-78)/2,y,(m-78)/2,48,"CC",c->type,ACC,A_OSET,O_TYPE+8);}
  text(&FT,x2,y+16,"Canal",MUT);if(c->can)snprintf(b,sizeof b,"%d",c->can);else snprintf(b,sizeof b,"Gén.");moinsplus(x2+60,y,m-60,b,V_CAN);y+=d;
  if((op_cat==6||lv)&&!pb){text(&FT,x0,y+16,"Mode",MUT);int w=(ww-78)/2;bouton(x0+70,y,w,48,"ABSOLU (0 à 127)",!c->mode,ACC,A_OSET,O_MODE);bouton(x0+78+w,y,w,48,"RELATIF (+1 / -1)",c->mode,ACC,A_OSET,O_MODE+8);y+=d;}
  if(pb){text(&FT,x0,y+16,"Mode",MUT);int w=(ww-78)/2;bouton(x0+70,y,w,48,"MOMENTANÉ (tant qu'on appuie)",!c->mode,ACC,A_OSET,O_MODE);bouton(x0+78+w,y,w,48,"BASCULE (marche / arrêt)",c->mode,ACC,A_OSET,O_MODE+8);y+=d;}
  text(&FT,x0,y+16,"Couleur",MUT);int w=(ww-70-11*6)/12;
  for(int i=0;i<NCOL;i++){int x=x0+70+i*(w+6);rect(x,y,w,48,pal[i]);if(i==c->col)frame(x,y,w,48,4,TXT);zone(x-3,y,w+6,48,A_OSET,O_COL+i);}
}
static const char*kl[4]={"1234567890","azertyuiop","qsdfghjklm","wxcvbn-./+"};
static void draw_clavier(void){
  rect(0,0,W,H,BG);char b[4]={0};rect(M,14,W-2*M,56,PAN);frame(M,14,W-2*M,56,2,ACC);
  char v[30];snprintf(v,sizeof v,"%s_",kb_t);ctext(&FM,W/2+(kb_pr>1?110:0),42,v,TXT,0);if(kb_pr>1)text(&FT,M+12,34,kb_pr==2?"Adresse de la MPC":"Mot de passe de Remote Screen",MUT);
  int g=6,w=(W-2*M-9*g)/10,h=62;
  for(int l=0;l<4;l++)for(int c=0;c<10;c++){b[0]=kl[l][c];if(kb_maj&&b[0]>='a'&&b[0]<='z')b[0]-=32;
    int x=M+c*(w+g),y=82+l*(h+g);bouton(x,y,w,h,0,0,ACC,A_KEY,b[0]);ctext(&FM,x+w/2,y+h/2,b,TXT,0);}
  int y=82+4*(h+g),hh=H-M-y;static const struct{const char*n;int k,x,w;}t[5]={{"MAJ",1,0,120},{"ESPACE",' ',126,240},{"EFFACER",8,372,130},{"ANNULER",27,508,130},{"OK",13,644,132}};
  for(int i=0;i<5;i++)bouton(M+t[i].x,y,t[i].w,hh,t[i].n,i==4||(i==0&&kb_maj),ACC,A_KEY,t[i].k);
}
static void ip_get(char*o,int n){
  struct ifreq q;memset(&q,0,sizeof q);strcpy(q.ifr_name,"wlan0");snprintf(o,n,"non connecté");
  int f=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(f<0)return;
  if(ioctl(f,SIOCGIFADDR,&q)>=0)snprintf(o,n,"%s",inet_ntoa(((struct sockaddr_in*)&q.ifr_addr)->sin_addr));
  close(f);
}
static void draw_info(void);
#define RSL 54                                                /* largeur de l'icone d'ecran */
static int rs_icone(void){return __atomic_load_n(&rs_dispo,__ATOMIC_ACQUIRE)&&wifi_on;}
#define SW 52                                                /* largeur de MPC, MIDI, LIVE */
#define OX 158                                                /* debut des onglets, apres MPC MIDI LIVE */
static int ong_n(void){return secv?4:5;}
static int ong_r(void){int n=ong_n();return rs_pos>n?n:rs_pos;}                              /* place de l'icone d'ecran */
static int ong_l(void){return (W-OX-150-(rs_icone()?RSL:0))/ong_n();}                            /* largeur d'un onglet, abscisse du k-ieme */
static int ong_x(int k){return OX+k*ong_l()+(rs_icone()&&k>=ong_r()?RSL:0);}
static int ong_k(int X){int k=0;while(k<ong_n()-1&&X>=ong_x(k+1))k++;return k;}
static void draw_barre(void){
  rect(0,0,W,BAR,PAN);
  int s=sect(page),p0=secv?P_SL:P_CL,n=ong_n(),tw=ong_l();static const char*sn[3]={"MPC","MIDI","LIVE"};
  for(int k=0;k<3;k++){int on=s==k;rect(k*SW,0,SW,BAR,on?ACC:FON);if(k&&!on&&s!=k-1)rect(k*SW,8,1,BAR-16,mel(TXT,30));
    ctext(textw(&FS,sn[k])>SW-2?&FT:&FS,k*SW+SW/2,BAR/2+1-(evr>=0&&sect(evr)==k?8:0),sn[k],on?contraste(ACC):TXT,0);zone(k*SW,0,SW,BAR,A_SEC,k);
    if(evr>=0&&sect(evr)==k)cadenas(k*SW+SW/2,42,on?contraste(ACC):ACC);
    for(int i=0;i<NT;i++)if(k&&tc[i].on&&tc[i].t==A_SEC&&tc[i].arg==k&&!tc[i].bouge&&now()-tc[i].t0>200)rect(k*SW,BAR-5,clampi((now()-tc[i].t0)*SW/1000,0,SW),5,on?contraste(ACC):ACC);}
  int td=-1;for(int i=0;i<NT;i++)if(ttient>=0&&tc[i].on&&tc[i].t==A_PAGE&&tc[i].arg==ttient&&secv<2&&ttient/5==p0/5)td=i;
  for(int k=0;k<=n;k++){int vol=k==n,pg=vol?ttient:secv==2?P_L1+k:tord[p0+k],x=vol?0:ong_x(k),on=page==pg;
    if(vol){if(td<0)break;x=clampi(tc[td].x-tw/2,OX-2,OX+(n-1)*tw+2);rect(x-3,0,tw+6,BAR+6,BG);}
    else if(td>=0&&pg==ttient){rect(x,0,tw,BAR,VID);frame(x+2,2,tw-4,BAR-4,2,mel(ACC,45));continue;}
    if(vol){rect(x,0,tw,BAR+3,FON);frame(x,0,tw,BAR+3,2,ACC);}
    else if(on){rect(x,0,tw,BAR,BG);rect(x,0,tw,4,ACC);}
    ctext(textw(&FS,pnom[pg])>tw-6?&FT:&FS,x+tw/2,BAR/2+1,pnom[pg],on||vol?TXT:MUT,tw-4);if(pg==evr&&!vol)cadenas(x+tw/2,BAR-10,ACC);if(!vol)zone(x,0,tw,BAR,A_PAGE,pg);}
  if(rs_icone()){int x=OX+ong_r()*tw,cx=x+RSL/2,ap=appuye(A_RSB,0);u32 c=rs_tient||ap?ACC:TXT;    /* petit ecran sur son pied */
    if(rs_tient){rect(x,0,RSL,BAR+3,FON);frame(x,0,RSL,BAR+3,2,ACC);}
    frame(cx-17,15,34,22,3,c);rect(cx-2,37,4,4,c);rect(cx-9,41,18,3,c);zone(x,0,RSL,BAR,A_RSB,0);}
  disc(W-136,BAR/2,6,absent?0xf0605a:abonne?OKC:ACC);ctext(&FT,W-66,BAR/2+1,verrou?(verrou_t&&now()-verrou_t<2500?"Maintenir ici":"Verrouillé"):absent?"Pas de BT":abonne?"Connecté":annonce_attente()?"Reconnexion":"En attente",TXT,112);
  if(page==P_INFO||page==P_OP||verrou)rect(W-150,0,150,4,ACC);
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_PAGE&&tc[i].arg==P_INFO&&now()-tc[i].t0>200)rect(W-150,BAR-5,clampi((now()-tc[i].t0)*150/1500,0,150),5,ACC);
  zone(W-150,0,150,BAR,A_PAGE,P_INFO);
}
static void draw_page(void){
  if(page<=P_LE&&!sc_vit()){
    ctext(&FM,W/2,H/2-40,abonne&&now()-mpc_t<5000?"Un instant...":abonne?"Script MPC non détecté":annonce_attente()?"Reconnexion à la MPC...":"MPC non connectée",TXT,0);
    ctext(&FS,W/2,H/2+4,abonne&&now()-mpc_t<5000?"":abonne?"Installer le script NanoPi":"Bluetooth de la MPC :",MUT,0);
    ctext(&FS,W/2,H/2+30,abonne&&now()-mpc_t<5000?"":abonne?"et activer les scripts non vérifiés":"choisir NanoPi MIDI",MUT,0);return;}
  switch(page){case P_CL:draw_clips();break;case P_QL:draw_qlink();break;case P_MX:draw_mixer();break;case P_VU:draw_vues();break;case P_LE:draw_lecture();break;
    case P_SL:draw_sliders();break;case P_BT:draw_boutons();break;case P_XY:draw_xy();break;case P_EN:case P_L1:case P_L1+1:case P_L1+2:case P_L1+3:draw_encodeurs();break;case P_OP:draw_options();break;case P_INFO:draw_info();}
}
/* ecran de la MPC : encodeurs 1-4 = un groupe de 4 Q-Link, 5 = pistes, 6 = haut/bas, 7 = choix du groupe, 8 = molette Data */
static int eg_b;static u32 eg_t;                          /* groupe 0-3, sens (0 et 1 : colonne, 2 : ligne), heure d'affichage */
static int eg_q(int j){return eg_l==2?eg_b*4+j:eg_l?j*4+eg_b:(3-j)*4+eg_b;}
static void eg_montre(void){eg_t=now()|1;dirty=1;}
static void draw_groupe(void){
  char b[24];int y=H-58,x=RSX+118,cw=(W-x-4)/4;static const char*sn[3]={"colonne","col. inverse","ligne"};
  rect(RSX,y,W-RSX,58,0x101114);rect(RSX,y,W-RSX,2,ACC);snprintf(b,sizeof b,"Q-Link %d/4",eg_b+1);
  ctext(&FS,RSX+59,y+20,b,ACC,112);ctext(&FT,RSX+59,y+42,sn[eg_l],0xb0b0b0,112);
  for(int j=0;j<4;j++){int q=eg_q(j);rect(x+j*cw,y+6,cw-4,48,0x24262c);ctext(&FS,x+j*cw+cw/2-2,y+20,qn[q][0]?qn[q]:"-",0xffffff,cw-10);ctext(&FT,x+j*cw+cw/2-2,y+42,qv[q],ACC,cw-10);}
}
static void draw_ecran(void){                                 /* image de la MPC, deja reduite par son fil */
  rect(0,0,W,H,0);
  if(__atomic_load_n(&rs_ok,__ATOMIC_ACQUIRE)&&W>=800&&H>=480){int iw=clampi(rs_iw,0,W-RSX),ih=clampi(rs_ih,0,480);for(int y=0;y<ih;y++)memcpy(px+y*W+RSX,rs_img[y],iw*4);zone(RSX,0,iw,ih,A_RS,0);if(eg_t)draw_groupe();}
  else{char a[80],b[80];pthread_mutex_lock(&rs_m);strcpy(a,rs_msg[0]);strcpy(b,rs_msg[1]);pthread_mutex_unlock(&rs_m);
    if(!wifi_on){strcpy(a,"Le Wi-Fi est éteint");strcpy(b,"L'allumer dans la page Connecté");}
    ctext(&FM,W/2,150,a,0xffffff,W-80);ctext(&FS,W/2,196,b,0xc0c0c0,W-80);
    bouton(W/2-250,260,240,64,"RÉESSAYER",0,ACC,A_RSO,0);bouton(W/2+10,260,240,64,"FERMER",0,ACC,A_RSX,0);
    ctext(&FT,W/2,370,"Sur la MPC : Préférences > Enhancements > Remote Screen",0xc0c0c0,W-80);}
  rect(0,0,RSX-2,H,PAN);for(int i=-7;i<=7;i++)for(int k=0;k<3;k++){int y=H/2+i;px[y*W+RSX/2-2+i+k]=ACC;px[y*W+RSX/2-2-i+k]=ACC;}
  zone(0,0,RSX-2,H,A_RSX,0);
}
static u32 acc_fin;static u32*acc_px;                          /* image d'accueil au demarrage : 3 s, ou jusqu'au premier toucher */
static void accueil(int ms){int a,b,k;uint8_t*j=stbi_load_from_memory(logo_jpg,sizeof logo_jpg,&a,&b,&k,3);if(!j)return;
  if((acc_px=calloc((size_t)W*H,4))){int x0=(W-a)/2,y0=(H-b)/2;for(int y=0;y<b;y++)for(int x=0;x<a;x++){int X=x+x0,Y=y+y0;const uint8_t*s=j+3*(y*a+x);
      if(X>=0&&Y>=0&&X<W&&Y<H)acc_px[Y*W+X]=(u32)s[0]<<16|s[1]<<8|s[2];}acc_fin=now()+ms;if(!acc_fin)acc_fin=1;}
  stbi_image_free(j);dirty=1;}
static void accueil_tick(void){if(acc_fin&&(int)(now()-acc_fin)>=0){acc_fin=0;free(acc_px);acc_px=0;dirty=1;}}
static void draw(void){
  if(acc_fin){memcpy(px,acc_px,(size_t)W*H*4);nhz=0;return;}
  if(arret>1){nhz=0;rect(0,0,W,H,0);ctext(&FM,W/2,H/2-40,"Extinction en cours...",0xffffff,0);
    ctext(&FS,W/2,H/2+4,"Attendre 15 secondes avant de débrancher",0xb0b0b0,0);return;}
  nhz=0;if(kb){draw_clavier();return;}
  if(rs_on){draw_ecran();return;}
  BAR=plmx()?0:56;rect(0,0,W,H,BG);draw_page();if(BAR)draw_barre();
}

/* ------------------------------------------------ toucher : chaque doigt garde sa cible */
static void setsl(int i,int Y){int y=BAR+M+34,h=H-y-M-28,v=clampi((y+h-6-Y)*127/(h-12),0,127);if(v!=sv[i]){sv[i]=v;ccq(chan(&sl[i]),sl[i].num,v);dirty=1;}}
static void setxy(int X,int Y){int x,y,w,h;xygeo(&x,&y,&w,&h);
  int a=clampi((X-x-22)*127/(w-44),0,127),b=clampi((y+h-22-Y)*127/(h-44),0,127);
  if(a!=xv){xv=a;ccq(chan(&xyc[0]),xyc[0].num,a);dirty=1;}if(b!=yv){yv=b;ccq(chan(&xyc[1]),xyc[1].num,b);dirty=1;}}
static void modif(void){sale=1;sale_t=now();dirty=1;}
static void lacher_boutons(void){for(int i=0;i<16;i++){if(bon[i])envoi_bouton(&bt[i],0);bon[i]=bhold[i]=0;}
  for(int i=0;i<NE;i++){if(eon[i])envoi_bouton(&eb[i],0);eon[i]=0;}memset(etient,0,sizeof etient);}
static void moins_plus(int arg){
  int d=arg&1?1:-1;Ctl*c=op_ctl();if(op_bouton())lacher_boutons();
  switch(arg>>1){
  case V_NUM:{char o[24],b[24];snprintf(o,24,"CC %d",c->num);c->num=clampi(c->num+d,0,127);
    if(!strcmp(o,c->nom)){snprintf(b,24,"CC %d",c->num);strcpy(c->nom,b);}break;}
  case V_CAN:c->can=clampi(c->can+d,0,14);break;
  case V_GCAN:lacher_boutons();canal=clampi(canal+d,1,14);break;
  case V_VEL:velocite=clampi(velocite+d,1,127);break;
  case V_ENC:lacher_boutons();enc_n=clampi(enc_n+d,0,8);__atomic_store_n(&enc_refaire,1,__ATOMIC_RELEASE);}
  modif();
}
static void option(int a){
  Ctl*c=op_ctl();
  if(a>=O_FIN)enc_fin=a-O_FIN;else if(a>=O_EV)enc_vit=a-O_EV;else if(a>=O_VE)veille=(int[]){0,2,5,15}[a-O_VE];
  else if(a>=O_MV){mvue24=a==O_MV;mvue16=a==O_MV+2;}else if(a>=O_QV)qvue8=a==O_QV;else if(a>=O_SENS)qsens=a-O_SENS;else if(a>=O_NB){lacher_boutons();nb_boutons=a-O_NB?16:8;}
  else if(a>=O_COL)c->col=a-O_COL;
  else{lacher_boutons();if((a&7)==O_TYPE)c->type=a>>3;if((a&7)==O_MODE)c->mode=a>>3;}
  modif();
}
static void touche_clavier(int k){
  int n=strlen(kb_t);
  if(k==999){kb=1;kb_maj=1;snprintf(kb_t,sizeof kb_t,"%.14s",op_ctl()->nom);kb_pr=0;}
  else if(k==998){kb=1;kb_maj=1;kb_pr=-1;snprintf(kb_t,sizeof kb_t,"%.14s",pl_nom[op_lp]);}            /* nom de la page LIVE */
  else if(k==1){kb_maj=!kb_maj;}
  else if(k==8){if(n){do n--;while(n>0&&((u8)kb_t[n]&0xc0)==0x80);kb_t[n]=0;}}
  else if(k==27)kb=0;
  else if(k==13&&kb_pr>1){char*t=trim(kb_t);pthread_mutex_lock(&rs_m);if(kb_pr==3)snprintf(rs_mdp,sizeof rs_mdp,"%s",t);else if(*t)snprintf(rs_ip,sizeof rs_ip,"%s",t);pthread_mutex_unlock(&rs_m);kb=0;modif();}
  else if(k==13){char*t=trim(kb_t);if(*t)snprintf(kb_pr<0?pl_nom[op_lp]:kb_pr?pr_nom[pr_sel]:op_ctl()->nom,24,"%s",t);kb=0;modif();}
  else if(n<(kb_pr>1?20:14)){if(k==' '&&!n)return;kb_t[n]=k;kb_t[n+1]=0;if(kb_maj&&kb_pr!=3&&k>='A'&&k<='Z')kb_maj=0;}
}
static void preset_agir(int a){
  char p[220];pr_chemin(p,sizeof p,pr_sel);int c=pr_conf;pr_conf=0;*pr_msg=0;pr_t=now();
  if(a==0){lacher_boutons();if(xon){xon=0;ccq(chan(&xyc[2]),xyc[2].num,0);}
    if(config_lire(p,1)){pr_actif=pr_sel;op_i=qpage=0;snprintf(pr_msg,sizeof pr_msg,"%s chargé",pr_nom[pr_sel]);modif();}
    else snprintf(pr_msg,sizeof pr_msg,"Preset illisible : rien n'a changé");}
  if(a==1){if((pr_la>>pr_sel&1)&&!c){pr_conf=1;return;}
    if(config_vers(p)){pr_la|=1<<pr_sel;pr_actif=pr_sel;snprintf(pr_msg,sizeof pr_msg,"%s enregistré",pr_nom[pr_sel]);modif();}
    else snprintf(pr_msg,sizeof pr_msg,"Enregistrement impossible");}
  if(a==2){kb=kb_pr=1;kb_maj=0;snprintf(kb_t,sizeof kb_t,"%.14s",pr_nom[pr_sel]);}
}
static void enc_midi(int i,int d){
  Ctl*c=&ek[i];etf[i]=now();dirty=1;
  if(c->mode){eroue[i]=(eroue[i]+(d>0?1:19))%20;for(int n=abs(d);n>0;n-=63)fq(0xb0|chan(c),c->num,d>0?(n>63?63:n):128-(n>63?63:n));return;}
  int v=clampi(evv[i]+d,0,127);if(v!=evv[i]){evv[i]=v;ccq(chan(c),c->num,v);}
}
static int eapp[8],etour[8],emx[8];                           /* bouton tenu, tourne pendant ce temps, mute en attente du relachement */
static void enc_tourne(int i,int d){                          /* selon la page affichee */
  actif_t=now();if(eapp[i])etour[i]=1;
  if(evr>=0){enc_midi(enc_vers(i),d);return;}                 /* cadenas : quelle que soit la page */
  if(rs_on){static u32 gt;static int gs;int s=d>0?1:-1;
    if(i<4)qstep[eg_q(i)]+=d;
    else if(i==4)sccc(77,s&127);
    else if(i==5)sccc(79,s&127);
    else if(i==7)sccc(110,clampi(d,-4,4)&127);
    else{if(!eg_t||now()-gt>120||gs!=s){gt=now();gs=s;if(eg_t)eg_b=clampi(eg_b+s,0,3);}eg_montre();}     /* premier cran : montre seulement */
    return;}
  if(page==P_INFO)return;
  if(page>=P_SL){enc_midi(enc_vers(i),d);return;}
  if(page==P_MX){if(!(mx[i].fl&8)||!sc_vit())return;etf[i]=now();
    int v=clampi(mx[i].v+d*(enc_fin&&eapp[i]?20:164),0,16383);if(v!=mx[i].v){mx[i].v=v;ccq(15,112+i,v&127);ccq(15,80+i,v>>7);dirty=1;}return;}
  qstep[qpage*8+i]+=d;
}
static void enc_pousse(int i,int on){
  dirty=1;
  if(etient[i]){int e=etient[i]-1;etient[i]=0;if(!eb[e].mode&&eon[e]){eon[e]=0;envoi_bouton(&eb[e],0);}}      /* relache toujours ce qui a ete envoye */
  actif_t=now();eapp[i]=on;if(on)etour[i]=0;
  if(emx[i]){emx[i]=0;if(!on&&!etour[i]&&page==P_MX)sccc(74,i);}
  if(on&&evr>=0)goto midi;
  if(on&&rs_on){if(i<4)sccc(106,eg_q(i));else if(i==7)sccc(111,127);else if(i==6){if(eg_t){eg_l=(eg_l+1)%3;modif();}eg_montre();}return;}
  if(!on||page==P_INFO)return;
  if(page>=P_SL){midi:;int e=enc_vers(i);etient[i]=e+1;if(eb[e].mode)eon[e]=!eon[e];else eon[e]=1;envoi_bouton(&eb[e],eon[e]);return;}
  if(page==P_MX){if(enc_fin)emx[i]=1;else sccc(74,i);}else sccc(106,qpage*8+i);
}

/* ------------------------------------------------ encodeurs KY-040 sur le connecteur 40 broches */
static const struct{u8 br;char b;u8 n;}brch[]={{7,'D',8},{8,'D',21},{10,'D',17},{11,'B',29},{12,'D',1},{13,'B',30},{15,'B',31},{16,'C',14},{18,'B',27},{19,'C',31},{21,'D',0},{22,'B',28},{23,'C',29},{24,'C',30},{26,'B',26},{29,'C',8},{31,'C',7},{32,'C',28},{33,'C',13},{35,'C',11},{36,'C',10},{37,'V',3},{38,'C',12},{40,'C',9}};
static int mod_n[8],mod_e,mod_vu;static char mod_t[40];         /* module 16 entrees : appuis comptes, etat, trouve */
static int enc_d[8],enc_p[8];                       /* du fil de lecture vers la boucle principale */
static struct{int e,acc,p,cand;long long td,tc;}en[8];
static void enc_echant(int i,int a,int b,int s,long long t){  /* un releve des trois niveaux, t en microsecondes */
  static const signed char T[16]={0,-1,1,0,1,0,0,-1,-1,0,0,1,0,1,-1,0};int n=a<<1|b;
  if(n!=en[i].e){en[i].acc+=T[en[i].e<<2|n];en[i].e=n;
    if(n==3){if(abs(en[i].acc)>=2){long long dt=t-en[i].td;en[i].td=t;int k=dt<25000?5:dt<45000?3:dt<80000?2:1;
        if(!enc_vit||(enc_fin&&(en[i].p||__atomic_load_n(&mod_e,__ATOMIC_RELAXED)>>i&1)))k=1;else if(enc_vit==2)k=k>1?k*2:1;
        __atomic_fetch_add(&enc_d[i],en[i].acc>0?k:-k,__ATOMIC_RELAXED);uint64_t u=1;if(enc_ev>=0&&write(enc_ev,&u,8)<0){}}
      en[i].acc=0;}}
  if(!n)return;                                               /* CLK et DT a la masse : SW n'est pas fiable si le + du module manque */
  if((!s)==en[i].p){en[i].cand=0;return;}
  if(!en[i].cand){en[i].cand=1;en[i].tc=t;}
  else if(t-en[i].tc>=12000){en[i].cand=0;en[i].p=!s;__atomic_fetch_add(&enc_p[i],1,__ATOMIC_RELEASE);uint64_t u=1;if(enc_ev>=0&&write(enc_ev,&u,8)<0){}}
}
static void enc_lire(void){                                   /* boucle principale */
  static int vu[8],vm[8];
  for(int i=0;i<8;i++){int d=__atomic_exchange_n(&enc_d[i],0,__ATOMIC_RELAXED),p=__atomic_load_n(&enc_p[i],__ATOMIC_ACQUIRE);
    if(d)enc_tourne(i,d);
    while(vu[i]!=p){vu[i]++;enc_pousse(i,vu[i]&1);}
    int m=__atomic_load_n(&mod_n[i],__ATOMIC_ACQUIRE);while(vm[i]!=m){vm[i]++;enc_pousse(i,vm[i]&1);}}
}
/* poussoirs sur un module I2C 16 entrees (PCF8575 ou MCP23017, adresses 20 a 27), broches 3 et 5 : P00 a P07 = encodeurs 1 a 8 */
static ssize_t(*i2r)(int,void*,size_t)=read;static ssize_t(*i2w)(int,const void*,size_t)=write;
static int mod_lire(int f,int mcp){u8 b[2];if(mcp&&i2w(f,"\x12",1)!=1)return -1;return i2r(f,b,2)==2?b[0]|b[1]<<8:-1;}
static int mod_type(int f){                                   /* -1 absent, 0 PCF8575, 1 MCP23017 */
  u8 b[2];if(i2r(f,b,1)!=1||i2w(f,"\xff\xff",2)!=2)return -1;
  int v=mod_lire(f,0);if(v<0)return -1;if(v==0xffff)return 0;
  if(i2w(f,"\0",1)!=1||i2r(f,b,2)!=2)return -1;
  if(b[0]!=0xff||b[1]!=0xff){i2w(f,"\xff\xff",2);return 0;}      /* PCF8575 avec un bouton deja appuye */
  return i2w(f,"\x0c\xff",2)==2&&i2w(f,"\x0d\xff",2)==2?1:-1;
}
static int mod_ici(void){return __atomic_load_n(&mod_vu,__ATOMIC_ACQUIRE);}
static void mod_releve(int bas){                              /* deux lectures egales de suite : appui ou relachement */
  static int av;int b=bas&255,ch=(b^mod_e)&~(b^av);av=b;if(!ch)return;
  __atomic_store_n(&mod_e,mod_e^ch,__ATOMIC_RELAXED);
  for(int i=0;i<8;i++)if(ch>>i&1)__atomic_fetch_add(&mod_n[i],1,__ATOMIC_RELEASE);
  uint64_t u=1;if(enc_ev>=0&&write(enc_ev,&u,8)<0){}
}
static void*mod_fil(void*x){
  (void)x;int f=-1,mcp=0,err=0,tour=0;
  for(;;){
    if(f<0){
      if(tour>10&&page!=P_EN&&page!=P_INFO){usleep(500000);continue;}      /* au debut, puis seulement sur ces deux pages */
      tour++;
      for(int b=0;b<10&&f<0;b++)for(int a=0x20;a<0x28&&f<0;a++){char p[20];snprintf(p,20,"/dev/i2c-%d",b);int g=open(p,O_RDWR|O_CLOEXEC);if(g<0)break;
        if(ioctl(g,I2C_SLAVE,a)<0||(mcp=mod_type(g))<0){close(g);continue;}
        f=g;err=0;snprintf(mod_t,sizeof mod_t,"%s, i2c-%d, %02x",mcp?"MCP23017":"PCF8575",b,a);__atomic_store_n(&mod_vu,1,__ATOMIC_RELEASE);
        fprintf(stderr,"module boutons : %s\n",mod_t);uint64_t u=1;if(enc_ev>=0&&write(enc_ev,&u,8)<0){}}
      if(f<0){usleep(2000000);continue;}
    }
    int v=mod_lire(f,mcp);
    if(v>=0){err=0;mod_releve(~v);}
    else if(++err>20){fprintf(stderr,"module boutons : perdu\n");mod_releve(0);mod_releve(0);close(f);f=-1;tour=0;__atomic_store_n(&mod_vu,0,__ATOMIC_RELEASE);}
    usleep(4000);
  }
  return 0;
}
static void ecrire_f(const char*p,const char*v){int f=open(p,O_WRONLY|O_CLOEXEC);if(f<0)return;if(write(f,v,strlen(v))<0){}close(f);}
static void*enc_fil(void*x){
  (void)x;volatile u32*R[5]={0};int m=open("/dev/mem",O_RDWR|O_SYNC|O_CLOEXEC);
  if(m<0){fprintf(stderr,"encodeurs : /dev/mem impossible\n");return 0;}
  for(int i=0;i<5;i++){void*q=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED,m,0xC001A000+i*0x1000);if(q==MAP_FAILED){fprintf(stderr,"encodeurs : registres inaccessibles\n");return 0;}R[i]=q;}
  int fd[25],nf=0,bord=1,N=0;struct{int k,f;}w[8][4];                                   /* CLK, DT, SW, reserve */
  struct pollfd pf[24];
  for(int i=0;i<25;i++)fd[i]=-1;
  __atomic_store_n(&enc_refaire,1,__ATOMIC_RELEASE);
  for(;;){
    if(__atomic_exchange_n(&enc_refaire,0,__ATOMIC_ACQUIRE)){     /* (re)prepare les broches des encodeurs branches */
      N=enc_n;nf=0;
      for(int i=0;i<N;i++)for(int j=0;j<4;j++){int k=-1,br=j<3?enc_br[i][j]:0;w[i][j].k=-1;w[i][j].f=-1;
        for(unsigned q=0;q<sizeof brch/sizeof*brch;q++)if(brch[q].br==br)k=q;
        if(k<0)continue;
        int num=(brch[k].b=='V'?5:brch[k].b-'A')*32+brch[k].n;char p[60],v[8];
        if(fd[k]<0){
          if(brch[k].b=='C'&&brch[k].n>=29)ecrire_f("/sys/bus/platform/drivers/s3c64xx-spi/unbind","c005b000.spi");
          snprintf(v,8,"%d",num);ecrire_f("/sys/class/gpio/export",v);
          snprintf(p,60,"/sys/class/gpio/gpio%d/direction",num);ecrire_f(p,"in");
          if(brch[k].b!='V'){volatile u32*r=R[brch[k].b-'A'];u32 b=1u<<brch[k].n;r[0x5C/4]|=b;r[0x64/4]|=b;r[0x58/4]|=b;r[0x60/4]|=b;}   /* tirage interne vers 3,3 V */
          snprintf(p,60,"/sys/class/gpio/gpio%d/edge",num);ecrire_f(p,"both");
          snprintf(p,60,"/sys/class/gpio/gpio%d/value",num);fd[k]=open(p,O_RDONLY|O_CLOEXEC);
          if(fd[k]<0)fprintf(stderr,"encodeur %d : broche %d indisponible\n",i+1,brch[k].br);
        }
        w[i][j].k=k;w[i][j].f=fd[k];if(fd[k]>=0&&nf<24){pf[nf].fd=fd[k];pf[nf++].events=POLLPRI|POLLERR;}
      }
      for(int i=0;i<8;i++){if(en[i].p){en[i].p=0;__atomic_fetch_add(&enc_p[i],1,__ATOMIC_RELEASE);}en[i].e=3;en[i].acc=en[i].cand=0;}
      usleep(20000);fprintf(stderr,"encodeurs : %d branches\n",N);
    }
    int n=poll(pf,nf,N?(bord?15:4):200);
    if(n>0)for(int i=0;i<nf;i++)if(pf[i].revents){char b[4];if(pread(pf[i].fd,b,4,0)<0){}}
    long long t,t1=0;                                         /* apres un front : lecture serree pendant 5 ms */
    do{struct timespec q;clock_gettime(CLOCK_MONOTONIC,&q);t=q.tv_sec*1000000LL+q.tv_nsec/1000;if(!t1)t1=t;
      u32 v[4]={0,R[1][6],R[2][6],R[3][6]};
      for(int i=0;i<N;i++){int l[4];
        for(int j=0;j<4;j++){int k=w[i][j].k;
          if(k<0)l[j]=1;
          else if(brch[k].b=='V'){char b='1';if(w[i][j].f<0||pread(w[i][j].f,&b,1,0)<1)b='1';l[j]=b!='0';}
          else l[j]=v[brch[k].b-'A']>>brch[k].n&1;}
        if((l[0]<<1|l[1])!=en[i].e)t1=t;
        enc_echant(i,l[0],l[1],l[2]&l[3],t);}
    }while(t-t1<5000&&N);
  }
}
static void aller(int p){int s=sect(p);if(s>=0){derniere[s]=p;secv=s;}if(s==2)op_lp=p-P_L1;if(p!=page)plein=0;page=p;nhz=0;}
static void rs_ouvrir(void){eg_montre();rs_dire("Connexion à la MPC...","");__atomic_store_n(&rs_on,2,__ATOMIC_RELEASE);rs_reveil(rs_ev);nhz=0;}
static void t_move(int id,int X,int Y){
  if(!tc[id].on)return;int px_=tc[id].x,py=tc[id].y;tc[id].x=X;tc[id].y=Y;int t=tc[id].t,i=tc[id].arg;if(page==P_INFO)dirty=1;
  if(t==A_SL)setsl(i,Y);
  if(t==A_LUM)setlum(X);
  if(t==A_RS&&(X!=px_||Y!=py))rs_toucher(1,id,X,Y);
  if(t==A_XY)setxy(X,Y);
  if(t==A_FD){int v=clampi(tc[id].v0+(tc[id].y0-Y)*16383/((mvue16||mvue24?FH16:FH)-10),0,16383);
    if(v!=mx[i].v){mx[i].v=v;ccq(15,i<8?112+i:90+i,v&127);ccq(15,i<8?80+i:82+i,v>>7);dirty=1;}}
  if(t==A_QL){if(abs(X-tc[id].x0)+abs(Y-tc[id].y0)>8)tc[id].bouge=1;
    if(tc[id].bouge){qacc[i]+=(X-px_)-(Y-py);int s=qacc[i]/4;qacc[i]-=s*4;qstep[i]+=s;}}
  if(t==A_EK){eacc[i]+=(X-px_)-(Y-py);int s=eacc[i]/3;eacc[i]-=s*3;if(s)enc_midi(i,s);}
  if(t==A_PAGE&&i<P_INFO){if(abs(X-tc[id].x0)+abs(Y-tc[id].y0)>30)tc[id].bouge=1;
    if(ttient==i){int b=i/5*5,a=b+ong_k(X),de=b;while(tord[de]!=i)de++;dirty=1;
      for(;de<a;de++)tord[de]=tord[de+1];for(;de>a;de--)tord[de]=tord[de-1];tord[a]=i;}}
  if(t==A_SEC&&(abs(X-tc[id].x0)>30||abs(Y-tc[id].y0)>40))tc[id].bouge=1;
  if(t==A_RSB){if(abs(X-tc[id].x0)+abs(Y-tc[id].y0)>30)tc[id].bouge=1;
    if(rs_tient){int p=clampi((X-OX-RSL/2+ong_l()/2)/ong_l(),0,ong_n());if(p!=rs_pos){rs_pos=p;dirty=1;}}}
  if(t==A_VUE){if(abs(X-tc[id].x0)+abs(Y-tc[id].y0)>30)tc[id].bouge=1;
    if(vtient==i){dirty=1;if(vpose)for(int k=0;k<nhz;k++)if(hz[k].a==A_VUE&&hz[k].arg!=i&&X>=hz[k].x&&Y>=hz[k].y&&X<hz[k].x+hz[k].w&&Y<hz[k].y+hz[k].h){
      int de=0,a=0;while(vordre[de]!=i)de++;while(vordre[a]!=hz[k].arg)a++;      /* les autres se decalent */
      for(;de<a;de++)vordre[de]=vordre[de+1];for(;de>a;de--)vordre[de]=vordre[de-1];
      vordre[a]=i;vpose=0;break;}}}
}
/* barre du haut sourde tant qu'on glisse un reglage, et 0,7 s apres : un doigt qui deborde ne change plus de page */
static void qmode(int k){fq(0xbe,119,k?1:127);}               /* MIDI Learn de la MPC, cible Q-Link Mode, pas relatif */
static int gl_t,gl_i,gl_x;static u32 gl_f;
static int glisse(int t){return t==A_SL||t==A_FD||t==A_XY||t==A_QL||t==A_EK;}
static int barre_sourde(int id){for(int i=0;i<NT;i++)if(i!=id&&tc[i].on&&glisse(tc[i].t))return 1;return gl_t&&now()-gl_f<700;}
static void t_down(int id,int X,int Y){
  tc[id].on=1;tc[id].x=tc[id].x0=X;tc[id].y=tc[id].y0=Y;tc[id].t=A_NON;tc[id].arg=0;tc[id].bouge=0;tc[id].t0=now();dirty=1;
  if(acc_fin){acc_fin=now();if(!acc_fin)acc_fin=1;return;}
  actif_t=now();if(dort){dort=0;return;}                       /* le premier toucher rallume seulement */
  if(Y<BAR&&!verrou&&!rs_on&&barre_sourde(id)){
    if((gl_t==A_SL||gl_t==A_FD)&&now()-gl_f<700&&abs(X-gl_x)<50&&!appuye(gl_t,gl_i)){   /* contact perdu un instant : le doigt garde son slider */
      tc[id].t=gl_t;tc[id].arg=gl_i;if(gl_t==A_FD)tc[id].v0=mx[gl_i].v;gl_t=0;t_move(id,X,Y);}
    return;}
  int k=nhz-1;while(k>=0&&!(X>=hz[k].x&&Y>=hz[k].y&&X<hz[k].x+hz[k].w&&Y<hz[k].y+hz[k].h))k--;
  if(k<0){if(verrou)verrou_t=now();return;}
  int a=hz[k].a,i=hz[k].arg;
  if(verrou){verrou_t=now();if(a==A_PAGE&&i==P_INFO){tc[id].t=a;tc[id].arg=i;}return;}
  if(a==A_PAGE&&i==P_INFO)page_av=page;
  tc[id].t=a;tc[id].arg=i;
  switch(a){
  case A_LUM:setlum(X);break;
  case A_PAGE:aller(i);break;
  case A_SEC:aller(derniere[i]);break;
  case A_OPT:aller(P_OP);break;
  case A_LPG:op_lp=i;break;
  case A_PLEIN:plein=i;break;
  case A_CVUE:if(i&&!clv){clmsg=1;clt=now();break;}cvue16=i;memset(cst+48,0,48);for(int k=8;k<16;k++)cnom[k][0]=0;sccc(55,i?16:8);modif();break;
  case A_CC:sccc(i&255,i>>8);break;
  case A_CLIP:tc[id].v0=0;break;
  case A_BT:if(bt[i].mode){bon[i]=!bon[i];envoi_bouton(&bt[i],bon[i]);}else if(bhold[i]++==0){bon[i]=1;envoi_bouton(&bt[i],1);}break;
  case A_XY:if(xon){tc[id].t=A_NON;break;}xon=1;ccq(chan(&xyc[2]),xyc[2].num,127);break;
  case A_FD:tc[id].v0=mx[i].v;break;
  case A_STOP:stopid=id;stopt=now();break;
  case A_QL:tc[id].v0=0;if(!qvue8&&enc_n&&i/8!=qpage){qpage=i/8;tc[id].v0=1;}break;   /* vue 16 : toucher un groupe le donne aux encodeurs */
  case A_QMODE:qmode(i);break;
  case A_MPAR:mparam=(mparam+1)%6;sccc(72,mparam);break;
  case A_MACT:maction=(maction+1)%4;break;
  case A_OCAT:op_cat=i;op_i=0;break;
  case A_OIDX:op_i=i;break;
  case A_OSET:option(i);break;
  case A_RS:rs_toucher(0,id,X,Y);break;
  case A_RSO:rs_ouvrir();break;
  case A_RSK:kb=1;kb_pr=i;kb_maj=i==3;snprintf(kb_t,sizeof kb_t,"%.20s",i==2?rs_ip:rs_mdp);break;
  case A_PSEL:pr_sel=i;pr_conf=0;*pr_msg=0;break;
  case A_PACT:preset_agir(i);break;
  case A_PM:moins_plus(i);break;
  case A_OVUE:{u32 v=i==99?0xffffff:vues^1u<<i;if(v){vues=v;modif();}break;}      /* il en reste toujours une */
  case A_QVUE:qvue8=!i;modif();break;
  case A_MVUE:mvue24=!i;mvue16=i==2;mxbas=now();sccc(78,mvue16?16:8);modif();break;
  case A_QPAGE:qpage=i;break;
  case A_THEME:theme=i;modif();break;
  case A_STYLE:if(i>1)icones=i&1;else style=i;modif();break;
  case A_ARRET:arret=arret==1?2:1;arret_t=now();dirty=1;break;
  case A_WIFI:if(wifi_on!=i){wifi_on=i;wifi_t=now();wifi_change=1;modif();}break;
  case A_KEY:touche_clavier(i);
  }
  t_move(id,X,Y);
}
static void t_up(int id){
  if(!tc[id].on)return;int t=tc[id].t,i=tc[id].arg;tc[id].on=0;dirty=1;
  if(glisse(t)&&(tc[id].bouge||t!=A_QL)){gl_t=t;gl_i=i;gl_x=tc[id].x;gl_f=now();}
  if(t==A_BT&&!bt[i].mode&&bhold[i]>0&&--bhold[i]==0){bon[i]=0;envoi_bouton(&bt[i],0);}
  if(t==A_XY){xon=0;ccq(chan(&xyc[2]),xyc[2].num,0);}
  if(t==A_RS)rs_toucher(2,id,tc[id].x,tc[id].y);
  if(t==A_CLIP&&!tc[id].bouge&&cst[i]>1&&now()-tc[id].t0<1000)clip_cmd(i);            /* au lache : un doigt garde ne lance rien */
  if(t==A_RSB){if(rs_tient){rs_tient=0;modif();}else if(!tc[id].bouge)rs_ouvrir();}
  if(t==A_RSX){__atomic_store_n(&rs_on,0,__ATOMIC_RELEASE);rs_reveil(rs_ev);nhz=0;}
  if(t==A_QL&&!tc[id].bouge&&!tc[id].v0)sccc(106,i);
  if(t==A_PAGE&&ttient==i){ttient=-1;modif();}
  if(t==A_VUE){if(vtient==i){vtient=-1;modif();}else if(!tc[id].bouge)sccc(70,i);}
}
static void preset_tick(void){if((pr_conf||*pr_msg)&&now()-pr_t>4000){pr_conf=0;*pr_msg=0;dirty=1;}}
static void verrou_tick(void){                                 /* doigt garde sur l'etat de la liaison : verrouille ou deverrouille */
  u32 t=now();
  if(verrou_t&&t-verrou_t>2500){verrou_t=0;dirty=1;}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_PAGE&&tc[i].arg==P_INFO){dirty=1;if(t-tc[i].t0<1500)continue;
    tc[i].t=A_NON;verrou=!verrou;verrou_t=0;
    if(verrou){for(int k=0;k<NT;k++)if(k!=i&&tc[k].on){tc[k].bouge=1;t_up(k);}aller(page_av);}}
}
static void veille_tick(void){
  u32 t=now();static int vu;if(!actif_t)actif_t=t;
  for(int i=0;i<NT;i++)if(tc[i].on)actif_t=t;
  if(rs_ok)actif_t=t;                                          /* on regarde la MPC : pas de veille */
  dort=veille&&!arret&&t-actif_t>=(u32)veille*60000;int v=dort?6:lum;
  if(v!=vu){vu=v;__atomic_store_n(&lum_v,v,__ATOMIC_RELAXED);dirty=1;}
}
static void script_tick(void){
  static int vue=-1;int annonce=0;static u32 rep,qt;u32 t=now();int ici=!abonne?-1:rs_on?P_QL:page<=P_LE?page:-1;
  if(!abonne)sc_ok=mxhaut=mxbas=0;
  if(ici!=vue){for(int k=0;k<npend;k++)if(pl[k].st==0xbf)pl[k--]=pl[--npend];  /* rien en retard pour la page suivante */
    if(ici>=0)sccc(64,ici+1);else sccc(65,1);vue=ici;annonce=1;sc_h=t;dirty=1;}
  else if(ici>=0&&t-sc_h>=2000){sc_h=t;sccc(sc_vit()?68:64,ici+1);annonce=1;dirty=1;}
  if(annonce){annonce=0;if(ici==P_MX)sccc(78,mvue16?16:8);if(ici==P_CL)sccc(55,cvue16?16:8);}
  if(stopid>=0&&(!tc[stopid].on||t-stopt>=500)){if(tc[stopid].on)sccc(66,127);stopid=-1;dirty=1;}
  if(t-qt>=20){qt=t;for(int i=0;i<16;i++)if(qstep[i]){int d=clampi(qstep[i],-40,40);qstep[i]-=d;sccc(90+i,d&127);}}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_SEC&&tc[i].arg&&!tc[i].bouge){dirty=1;if(t-tc[i].t0<1000)continue;   /* doigt garde 1 s sur MIDI ou LIVE : cadenas */
    tc[i].bouge=1;int p=tc[i].arg==1?P_EN:page>=P_L1?page:derniere[2];evr=evr==p?-1:p;}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_VUE&&vtient<0&&!tc[i].bouge&&page==P_VU&&t-tc[i].t0>=450){vtient=tc[i].arg;dirty=1;}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_PAGE&&tc[i].arg<P_INFO&&ttient<0&&!tc[i].bouge&&t-tc[i].t0>=450){ttient=tc[i].arg;dirty=1;}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_RSB&&!rs_tient&&!tc[i].bouge&&t-tc[i].t0>=450){rs_tient=1;dirty=1;}
  if(page==P_CL)for(int i=0;i<NT;i++){int n=tc[i].arg;                /* doigt garde : 1 s sur une case vide, nouveau clip ; 3 s sur un clip, supprime */
    if(!tc[i].on||tc[i].t!=A_CLIP||tc[i].bouge||!cst[n]||cst[n]>5)continue;
    if(abs(tc[i].x-tc[i].x0)+abs(tc[i].y-tc[i].y0)>30){tc[i].bouge=1;dirty=1;continue;}
    dirty=1;int vide=cst[n]==1;u32 d=t-tc[i].t0;if(d<1000)continue;                    /* clip : bleu jusqu'a 2 s, selectionne ; rouge jusqu'a 3 s, supprime */
    if(scv<(vide?33:35)){tc[i].bouge=1;clmsg=1;clt=t;continue;}
    if(vide){tc[i].bouge=1;sccc(56,n);continue;}
    if(d>=2000&&!tc[i].v0){tc[i].v0=1;sccc(57,n);}
    if(d>=3000){tc[i].bouge=1;sccc(58,n);}}
  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_CC&&(tc[i].arg&255)==73&&page==P_MX&&!tc[i].bouge&&t-tc[i].t0>=1000){   /* doigt garde sur le nom : son plugin */
    tc[i].bouge=1;if(abs(tc[i].x-tc[i].x0)+abs(tc[i].y-tc[i].y0)<40)sccc(70,6);}
  if(eg_t&&(int)(t-eg_t)>3500){eg_t=0;dirty=1;}
  {static u32 qr;for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_QMODE&&t-tc[i].t0>600&&t-qr>=300){qr=t;qmode(tc[i].arg);}}
  if(t-rep>=60){rep=t;for(int i=0;i<NT;i++)if(tc[i].on&&t-tc[i].t0>400){
    if(tc[i].t==A_PM)moins_plus(tc[i].arg);
    if(tc[i].t==A_CC&&(tc[i].arg&255)==109)sccc(109,tc[i].arg>>8);
    if(tc[i].t==A_KEY&&tc[i].arg==8){touche_clavier(8);dirty=1;}}}
  if(sale&&t-sale_t>1200){sale=0;config_ecrire();dirty=1;}
}
static int clignote(void){
  if(page==P_LE)return trec==1||tover==1;if(page!=P_CL)return 0;
  for(int i=0;i<96;i++)if(cst[i]==3||cst[i]==5||cst[i]==6||cst[i]==8||cst[i]==9||cst[i]==11)return 1;return 0;}

/* ------------------------------------------------ reception : messages du script */
static void txt(char*d,int m,const u8*p,int n){if(n<0)n=0;if(n>m-1)n=m-1;for(int i=0;i<n;i++)d[i]=p[i]<32?' ':p[i];d[n]=0;}
static void trame(const u8*p,int n,int mode){              /* p : apres 7D 4E */
  if(n<1)return;sc_t=now();sc_ok=1;if(page<P_SL)dirty=1;
  int t=p[0],i=n>1?p[1]:0;
  if(t==0&&mode){sccc(67,127);}
  sc_mode=mode;
  if(t==1)for(int k=1;k+3<n;k+=4)if(p[k]<96){cst[p[k]]=p[k+1];cc1[p[k]]=p[k+2];cc2[p[k]]=p[k+3];}
  if(t==2&&n>=4){gpis=p[1];gsce=p[2];gsel=p[3];if(page==P_CL){clv=n>4;clw=n>4&&p[4]==16?16:8;scv=n>5?p[5]:0;csel=n>6&&p[6]?p[6]-1:-1;}}
  if(t==10&&n>=18&&i<9){pcok=1;for(int k=0;k<8;k++){pc1[i+k]=p[2+2*k];pc2[i+k]=p[3+2*k];}}
  if(t==3&&n>=2&&i<16)txt(cnom[i],9,p+2,n-2);
  if(t==4&&n>=2&&i<16)txt(qn[i],20,p+2,n-2);
  if(t==5&&n>=3&&i<16){qpos[i]=p[2];txt(qv[i],16,p+3,n-3);}
  if(t==6&&n>=9&&i<16){if(i>7)mxhaut=1;else if(!mxbas)mxbas=now();
    mx[i].fl=p[2];mx[i].c1=p[3];mx[i].c2=p[4];mx[i].db=p[7]<<7|p[8];
    if(!appuye(A_FD,i)&&(i>7||now()-etf[i]>500))mx[i].v=p[5]<<7|p[6];}
  if(t==7&&n>=9){tplay=p[1];trec=p[2];tover=p[3];tmet=p[4];tloop=p[5];tbpm=p[6]<<7|p[7];tvue=p[8];tmix=n>9&&p[9]<5?p[9]:0;}
  if(t==8&&n>=3){tcol=coul(p[1],p[2]);txt(tnom,24,p+3,n-3);}
  if(t==9)txt(tpre,28,p+1,n-1);
}
static void sysex_in(const u8*p,int n){if(n>=3&&p[0]==0x7d&&p[1]==0x4e)trame(p+2,n-2,1);}
static void midi_in(int st,int a,int b){
  static u8 cb[128];
  if(st==0xbe){                                            /* canal 15 : trame envoyee en CC (secours) */
    if(a<126)cb[a]=b;else if(a==126)trame(cb,b,0);return;}
  int ch=st&15,ty=st&0xf0;
  if(ty==0xb0){
    for(int i=0;i<8;i++)if(sl[i].num==a&&chan(&sl[i])==ch&&!appuye(A_SL,i))sv[i]=b,dirty=1;
    for(int i=0;i<NE;i++)if(ek[i].num==a&&chan(&ek[i])==ch&&!ek[i].mode&&now()-etf[i]>500)evv[i]=b,dirty=1;
    if(!xon){if(xyc[0].num==a&&chan(&xyc[0])==ch)xv=b,dirty=1;if(xyc[1].num==a&&chan(&xyc[1])==ch)yv=b,dirty=1;}}
  for(int i=0;i<16;i++)if(!bhold[i]&&bt[i].num==a&&chan(&bt[i])==ch&&(bt[i].type?ty==0xb0:ty==0x90||ty==0x80)){bon[i]=bt[i].type?b>=64:ty==0x90&&b;dirty=1;}
}

static u8 sx[512];static int sxn=-1;                       /* SysEx, parfois reparti sur plusieurs paquets */
static void ble_in(const u8*p,int n){
  int st=0,i=1;
  while(i<n){
    if(p[i]&0x80){                                          /* horodatage, puis souvent un statut */
      if(++i>=n)break;
      if(p[i]&0x80){int s=p[i++];
        if(s>=0xf8)continue;
        if(s==0xf7){if(sxn>0)sysex_in(sx,sxn);sxn=-1;continue;}
        st=s;sxn=s==0xf0?0:-1;}
      if(i>=n||(p[i]&0x80))continue;}
    if(sxn>=0){while(i<n&&!(p[i]&0x80)){if(sxn<(int)sizeof sx)sx[sxn++]=p[i];i++;}continue;}
    if(st<0x80||st>=0xf0){while(i<n&&!(p[i]&0x80))i++;continue;}
    int two=(st&0xf0)!=0xc0&&(st&0xf0)!=0xd0;
    if(i+two>=n||(two&&(p[i+1]&0x80)))break;
    midi_in(st,p[i],two?p[i+1]:0);i+=1+two;
  }
}

/* ------------------------------------------------ serveur GATT minimal */
static const u8 U_SVC[16]={0x00,0xC7,0xC4,0x4E,0xE3,0x6C,0x51,0xA7,0x33,0x4B,0xE8,0xED,0x5A,0x0E,0xB8,0x03};
static const u8 U_CHR[16]={0xF3,0x6B,0x10,0x9D,0x66,0xF2,0xA9,0xA1,0x12,0x41,0x68,0x38,0xDB,0xE5,0x72,0x77};
typedef struct{int tl;u8 t[16];int vl;u8 v[24];int end;}Attr;
static Attr at[11];enum{NA=10};
static void seta(int h,int uu,const void*v,int n,int end){at[h].tl=2;at[h].t[0]=uu;at[h].t[1]=uu>>8;at[h].vl=n;if(n)memcpy(at[h].v,v,n);at[h].end=end;}
static void gatt_init(void){
  u8 d[19];
  seta(1,0x2800,"\x00\x18",2,5);
  seta(2,0x2803,"\x02\x03\x00\x00\x2a",5,0);seta(3,0x2a00,cfg_nom,strlen(cfg_nom),0);
  seta(4,0x2803,"\x02\x05\x00\x01\x2a",5,0);seta(5,0x2a01,"\x00\x00",2,0);
  seta(6,0x2800,U_SVC,16,9);
  d[0]=0x16;d[1]=H_MIDI;d[2]=0;memcpy(d+3,U_CHR,16);seta(7,0x2803,d,19,0);
  at[8].tl=16;memcpy(at[8].t,U_CHR,16);at[8].vl=0;
  seta(9,0x2902,"\x00\x00",2,0);
  seta(10,0x2800,"\x01\x18",2,10);
}
#define R16(p) ((p)[0]|(p)[1]<<8)
static int err_(u8*o,int op,int h,int e){o[0]=1;o[1]=op;o[2]=h;o[3]=h>>8;o[4]=e;return 5;}
static int att(const u8*p,int n,u8*o){
  int op=p[0],s=n>=3?R16(p+1):0,e=n>=5?R16(p+3):0,k=0,l=0;
  switch(op){
  case 0x02:if(n<3)break;mtu=clampi(s,23,185);o[0]=3;o[1]=185;o[2]=0;return 3;
  case 0x04:                                   /* Find Information */
    if(n<5)break;if(!s||s>e)return err_(o,op,s,1);
    for(int h=s;h<=e&&h<=NA;h++){if(!l){l=at[h].tl;o[0]=5;o[1]=l==2?1:2;k=2;}
      if(at[h].tl!=l||k+2+l>mtu)break;o[k++]=h;o[k++]=0;memcpy(o+k,at[h].t,l);k+=l;}
    return k?k:err_(o,op,s,10);
  case 0x06:                                   /* Find By Type Value */
    if(n<7)break;if(!s||s>e)return err_(o,op,s,1);o[0]=7;k=1;
    for(int h=s;h<=e&&h<=NA;h++)if(at[h].tl==2&&!memcmp(at[h].t,p+5,2)&&at[h].vl==n-7&&!memcmp(at[h].v,p+7,n-7)&&k+4<=mtu){
      int z=at[h].end?at[h].end:h;o[k++]=h;o[k++]=0;o[k++]=z;o[k++]=0;}
    return k>1?k:err_(o,op,s,10);
  case 0x08:case 0x10:{                        /* Read By (Group) Type */
    if(n!=7&&n!=21)break;if(!s||s>e)return err_(o,op,s,1);
    if(op==0x10&&(n!=7||R16(p+5)!=0x2800))return err_(o,op,s,0x10);
    int ex=op==0x10?4:2;
    for(int h=s;h<=e&&h<=NA;h++)if(at[h].tl==n-5&&!memcmp(at[h].t,p+5,n-5)){
      int v=at[h].vl;
      if(!k){if(v>mtu-2-ex)v=mtu-2-ex;l=v;o[0]=op+1;o[1]=v+ex;k=2;}else if(v!=l||k+ex+v>mtu)break;
      o[k++]=h;o[k++]=0;if(ex==4){o[k++]=at[h].end;o[k++]=0;}memcpy(o+k,at[h].v,v);k+=v;}
    return k?k:err_(o,op,s,10);}
  case 0x0a:case 0x0c:{                        /* Read / Read Blob */
    int off=op==0x0c?e:0;if(n<(op==0x0c?5:3))break;
    if(!s||s>NA)return err_(o,op,s,1);if(off>at[s].vl)return err_(o,op,s,7);
    l=at[s].vl-off;if(l>mtu-1)l=mtu-1;o[0]=op+1;memcpy(o+1,at[s].v+off,l);return l+1;}
  case 0x12:case 0x52:                         /* Write Request / Command */
    if(n<3)break;
    if(s==9&&n>=5){at[9].v[0]=p[3]&1;abonne=p[3]&1;q_clear();dirty=1;}
    else if(s==H_MIDI)ble_in(p+3,n-3);
    else return op==0x12?err_(o,op,s,s&&s<=NA?3:1):0;
    if(op==0x12){o[0]=0x13;return 1;}return 0;
  case 0x1e:return 0;
  }
  if(op&0x40||op==0x1e)return 0;
  return err_(o,op,0,(op>=2&&op<=0x18)?4:6);
}

/* ------------------------------------------------ Bluetooth */
struct sa_hci{u16 fam,dev,chan;};
struct sa_l2{u16 fam,psm;u8 bd[6];u16 cid;u8 type;};
static int hci=-1,lst=-1;
static int hcmd(int ocf,const void*d,int n){
  u8 p[40]={1,ocf,0x20,n};memcpy(p+4,d,n);
  if(write(hci,p,n+4)!=n+4)return -1;usleep(20000);return 0;
}
static void hci_filtre(void){struct{u32 type,evt[2];u16 op;}f={1u<<4,{0,1u<<30},0};setsockopt(hci,0,2,&f,sizeof f);}
/* Canal de gestion Bluetooth du noyau : appairage "sans code" et cles gardees dans un fichier */
#define CLES "/opt/controleur/bluetooth.cles"
static int ms=-1;static u8 ltk[8][36],irk[8][23];static int nltk,nirk;

static int mcmd(int op,const void*d,int n){
  u8 p[400]={op,op>>8,0,0,n,n>>8};memcpy(p+6,d,n);return write(ms,p,n+6)==n+6;
}
static void cles_lire(void){
  int f=open(CLES,O_RDONLY|O_CLOEXEC);u8 h[4]={0};nltk=nirk=0;if(f<0)return;
  if(read(f,h,4)==4&&h[0]=='K'&&h[1]=='1'&&h[2]<=8&&h[3]<=8&&read(f,ltk,h[2]*36)==h[2]*36&&read(f,irk,h[3]*23)==h[3]*23){nltk=h[2];nirk=h[3];}
  close(f);
}
static void cles_ecrire(void){
  int f=open(CLES ".neuf",O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);if(f<0)return;
  u8 h[4]={'K','1',nltk,nirk};
  int ok=write(f,h,4)==4&&write(f,ltk,nltk*36)==nltk*36&&write(f,irk,nirk*23)==nirk*23&&!fsync(f);
  close(f);if(ok)rename(CLES ".neuf",CLES);
}
/* remplace la cle de meme identite (taille sz, id sur k octets), sinon l'ajoute */
static int cle_garder(u8*t,int nb,int sz,int k,const u8*c){
  for(int i=0;i<nb;i++)if(!memcmp(t+i*sz,c,k)){memcpy(t+i*sz,c,sz);return nb;}
  if(nb==8){memmove(t,t+sz,7*sz);nb=7;}
  memcpy(t+nb*sz,c,sz);return nb+1;
}
static void mgmt_evt(const u8*p,int n){
  if(n<6)return;int e=p[0]|p[1]<<8;const u8*d=p+6;n-=6;
  if(e==0x0a&&n>=37){                                     /* nouvelle cle (LTK) */
    if(d[0]){nltk=cle_garder(ltk[0],nltk,36,9,d+1);cles_ecrire();}
    snprintf(app_msg,sizeof app_msg,"Appairage : réussi");fprintf(stderr,"appairage : cle recue (garder %d, type %d)\n",d[0],d[8]);dirty=1;
  }else if(e==0x18&&n>=30){if(d[0]){nirk=cle_garder(irk[0],nirk,23,7,d+7);cles_ecrire();}}
  else if(e==0x0f&&n>=7){fprintf(stderr,"appairage : confirmation automatique\n");mcmd(0x1c,d,7);}
  else if(e==0x10&&n>=7){fprintf(stderr,"appairage : code demande, refuse\n");mcmd(0x1f,d,7);}
  else if(e==0x11&&n>=8){snprintf(app_msg,sizeof app_msg,"Appairage : échec %d",d[7]);fprintf(stderr,"appairage : echec %d\n",d[7]);dirty=1;}
  else if(e==0x0b)fprintf(stderr,"lien etabli\n");
  else if(e==0x0c&&n>=8)fprintf(stderr,"lien coupe, raison %d\n",d[7]);
  else if(e==0x02&&n>=3&&d[2])fprintf(stderr,"mgmt %02x%02x : statut %d\n",d[1],d[0],d[2]);
  else if(e==0x01&&n>=3&&d[2])fprintf(stderr,"mgmt %02x%02x : erreur %d\n",d[1],d[0],d[2]);
}
/* commande de gestion, puis attente de sa reponse : 0 = reussie */
static int mfaire(int op,const void*d,int n,int ms_max){
  u8 b[1024];u32 t=now();
  if(!mcmd(op,d,n))return -1;
  for(;;){int k,reste=ms_max-(int)(now()-t);struct pollfd p={ms,POLLIN,0};
    if(reste<=0||poll(&p,1,reste)<=0){fprintf(stderr,"mgmt %04x : pas de reponse\n",op);return -2;}
    k=recv(ms,b,sizeof b,MSG_DONTWAIT);if(k<9)continue;
    mgmt_evt(b,k);
    int e=b[0]|b[1]<<8;if((e==1||e==2)&&(b[6]|b[7]<<8)==op)return b[8];}
}
static int mset(int op,int v){u8 b=v;return mfaire(op,&b,1,3000);}
static void cles_charger(void){
  u8 b[2+8*36];b[1]=0;
  b[0]=nirk;memcpy(b+2,irk,nirk*23);mfaire(0x30,b,2+nirk*23,1000);
  b[0]=nltk;memcpy(b+2,ltk,nltk*36);mfaire(0x13,b,2+nltk*36,1000);
}
static void mgmt_lire(void){u8 b[1024];int n;while(ms>=0&&(n=recv(ms,b,sizeof b,MSG_DONTWAIT))>0)mgmt_evt(b,n);}
static void wrf(const char*p,const char*v){int f=open(p,O_WRONLY);if(f>=0){if(write(f,v,strlen(v))<0){}close(f);}}
static int advert(void){
  u8 par[15]={0x30,0,0x60,0,0,0,0,0,0,0,0,0,0,7,0},d[32]={0},on=1;
  if(hcmd(0x06,par,15))return -1;
  d[0]=21;d[1]=2;d[2]=1;d[3]=6;d[4]=17;d[5]=7;memcpy(d+6,U_SVC,16);hcmd(0x08,d,32);
  memset(d,0,32);int n=strlen(cfg_nom);d[0]=n+2;d[1]=n+1;d[2]=9;memcpy(d+3,cfg_nom,n);hcmd(0x09,d,32);
  return hcmd(0x0a,&on,1);
}
static void ble_down(void){
  if(conn>=0)close(conn);if(lst>=0)close(lst);if(hci>=0)close(hci);if(ms>=0)close(ms);
  conn=lst=hci=ms=-1;annonce_t=0;abonne=0;absent=1;q_clear();dirty=1;
}
static void ble_up(void){
  static int said;const char*w;
  struct sa_hci a={31,0,0};struct sa_l2 l={.fam=31,.cid=4,.type=1};
  w="socket HCI";if((hci=socket(31,SOCK_RAW|SOCK_CLOEXEC,1))<0)goto ko;
  struct sa_hci m={31,0xffff,3};
  w="canal de gestion";if((ms=socket(31,SOCK_RAW|SOCK_CLOEXEC,1))<0||bind(ms,(void*)&m,sizeof m)<0)goto ko;
  /* Eteindre puis rallumer par CE canal : le noyau n'installe l'appairage (SMP) qu'a cette occasion */
  w="hci0 absent";errno=ENODEV;int e=mset(0x0005,0);if(e==0x11)goto ko;
  mset(0x000d,1);mset(0x0009,1);mset(0x0018,3);          /* LE, appairable, sans clavier ni ecran */
  cles_lire();cles_charger();
  w="allumage";errno=EIO;if((e=mset(0x0005,1))){fprintf(stderr,"allumage : statut %d\n",e);goto ko;}
  mgmt_lire();
  wrf("/sys/kernel/debug/bluetooth/hci0/conn_min_interval","6");   /* plage large : c'est lien_regler() qui demande, le noyau garderait 0,42 s */
  wrf("/sys/kernel/debug/bluetooth/hci0/conn_max_interval","3200");
  w="ouverture hci0";if(bind(hci,(void*)&a,sizeof a)<0)goto ko;
  w="socket L2CAP";if((lst=socket(31,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0))<0)goto ko;
  w="ecoute ATT (bluetoothd encore actif ?)";if(bind(lst,(void*)&l,sizeof l)<0||listen(lst,1)<0)goto ko;
  {static int deja;hci_filtre();annonce_t=now()+(!deja&&now()<90000?300:4000);if(!annonce_t)annonce_t=1;deja=1;}      /* a l'allumage, la MPC a deja vu partir le port depuis longtemps */
       /* annonce faite par lien_tick : la MPC doit d'abord voir partir l'ancien port */
  absent=0;said=0;dirty=1;snprintf(ble_msg,sizeof ble_msg,"Bluetooth : prêt");fprintf(stderr,"Bluetooth pret : %s (%u ms)\n",cfg_nom,now());return;
ko:snprintf(ble_msg,sizeof ble_msg,"Bluetooth : %s : %s",w,strerror(errno));
  if(!said++)fprintf(stderr,"Bluetooth : echec %s : %s\n",w,strerror(errno));
  ble_down();
}
/* Le lien : intervalle 15 a 25 ms, coupure seulement apres 5 s sans reponse (0,42 s par defaut, trop court avec le Wi-Fi) */
static void hci_lire(void){
  u8 b[300];int n;
  while(hci>=0&&(n=recv(hci,b,sizeof b,MSG_DONTWAIT))>0){
    if(n<6||b[0]!=4||b[1]!=0x3e)continue;const u8*d=b+3;int iv,to;
    if(d[0]==1&&n>=3+18&&!d[1]){iv=d[12]|d[13]<<8;to=d[16]|d[17]<<8;}
    else if(d[0]==3&&n>=3+10&&!d[1]){iv=d[4]|d[5]<<8;to=d[8]|d[9]<<8;}
    else{if(d[0]==3)fprintf(stderr,"lien : reglage refuse %d\n",d[1]);continue;}
    lien_ok=to>=200;fprintf(stderr,"lien : %d.%02d ms, coupure apres %d ms\n",iv*125/100,iv*125%100,to*10);}
}
static void lien_regler(void){                                 /* demande L2CAP faite a la MPC, qui decide */
  struct{u16 h;u8 cl[3];}ci;socklen_t l=sizeof ci;memset(&ci,0,sizeof ci);
  if(conn<0||hci<0||getsockopt(conn,6,2,&ci,&l))return;
  u8 p[]={2,ci.h&255,ci.h>>8&15,16,0, 12,0,5,0, 0x12,0x70+lien_essais%8,8,0, 12,0, 20,0, 0,0, 0xf4,1};
  if(write(hci,p,sizeof p)!=(int)sizeof p)perror("lien : demande");
}
static void ble_lost(int pause);
static void taire(void){u8 z=0;hcmd(0x0a,&z,1);}
static void lien_tick(void){
  u32 t=now();hci_lire();
  if(conn<0){static u32 tu;mpc_t=t;
    if(annonce_t&&(int)(t-annonce_t)>=0){annonce_t=0;dirty=1;if(advert())ble_down();}
    else if(annonce_t&&t-tu>=700){tu=t;taire();}               /* pendant la pause, rester vraiment invisible */
    return;}
  if(!lien_ok&&lien_essais<4&&t-lien_t>=(lien_essais?5000u:1200u)){lien_t=t;lien_regler();lien_essais++;}
  /* branche mais plus de nouvelles du script : la MPC a garde un port mort. Se montrer absent, puis revenir */
  if(page>P_LE||!abonne||sc_vit())mpc_t=t;if(sc_vit())relances=0;   /* mpc_t : debut du silence, seulement sur un onglet MPC */
  if(abonne&&relances<3&&t-mpc_t>=(sc_ok?25000u:40000u)&&t-lien_n>=25000&&t-relance_t>=60000){
    relance_t=t;relances++;relances_tot++;coupures--;fprintf(stderr,"script muet depuis %d s : reconnexion %d\n",(t-mpc_t)/1000,relances);ble_lost(8000);}
}
static void raccrocher(void){                                  /* couper tout de suite : sinon le noyau attend 4 s */
  struct{u16 h;u8 cl[3];}ci;socklen_t l=sizeof ci;memset(&ci,0,sizeof ci);
  if(conn>=0&&hci>=0&&!getsockopt(conn,6,2,&ci,&l)){u8 p[]={1,6,4,3,ci.h&255,ci.h>>8&15,0x13};if(write(hci,p,sizeof p)<0)perror("raccrocher");}
}
static void ble_lost(int pause){
  raccrocher();close(conn);conn=-1;abonne=0;mtu=23;at[9].v[0]=0;q_clear();dirty=1;coupures++;fprintf(stderr,"deconnecte, retour dans %d s\n",pause/1000);
  annonce_t=now()+pause;if(!annonce_t)annonce_t=1;taire();}      /* laisser a la MPC le temps de voir partir le port */

/* ------------------------------------------------ ecran et dalle tactile */
static int tty=-1,fb_tout;
static void console_muette(void){                             /* le demarrage de la session texte remet la console en mode texte : son curseur clignotait en bas a gauche */
  static int fait;int m=1;if(tty<0)return;
  if(ioctl(tty,0x4B3B,&m)<0||(m==1&&fait))return;
  if(write(tty,"\033[?25l\033[9;0]",12)<0){}
  int f=open("/sys/class/graphics/fbcon/cursor_blink",O_WRONLY|O_CLOEXEC);if(f>=0){if(write(f,"0",1)<0){}close(f);}
  ioctl(tty,0x4B3A,1);if(fait)fprintf(stderr,"console : remise en mode graphique\n");fait=1;fb_tout=dirty=1;
}
static int fbfd=-1,mtb;static u8*fbm;static struct fb_var_screeninfo vi;static struct fb_fix_screeninfo fi;
static struct input_absinfo axx,axy;
static int fb_open(void){
  if((fbfd=open("/dev/fb0",O_RDWR|O_CLOEXEC))<0||ioctl(fbfd,FBIOGET_VSCREENINFO,&vi)||ioctl(fbfd,FBIOGET_FSCREENINFO,&fi))return perror("/dev/fb0"),-1;
  if(vi.bits_per_pixel!=16&&vi.bits_per_pixel!=32)return fprintf(stderr,"format %d bits non gere\n",vi.bits_per_pixel),-1;
  fbm=mmap(0,fi.smem_len,PROT_READ|PROT_WRITE,MAP_SHARED,fbfd,0);if(fbm==MAP_FAILED)return perror("mmap"),-1;
  /* sans console de texte, personne n'a encore branche cette memoire sur la dalle : le demander */
  {struct fb_var_screeninfo n=vi;n.activate=FB_ACTIVATE_NOW|FB_ACTIVATE_FORCE;if(ioctl(fbfd,FBIOPUT_VSCREENINFO,&n))perror("mode ecran");ioctl(fbfd,FBIOGET_VSCREENINFO,&vi);}
  W=vi.xres;H=vi.yres;ioctl(fbfd,FBIOBLANK,0);
  if((tty=open("/dev/tty0",O_RDWR|O_CLOEXEC))>=0)console_muette();
  fprintf(stderr,"ecran %dx%d %d bits\n",W,H,vi.bits_per_pixel);return 0;
}
static u32 pk(u32 c){
#define CH(f,s) ((c>>s&255)>>(8-vi.f.length)<<vi.f.offset)
  return CH(red,16)|CH(green,8)|CH(blue,0)|(vi.transp.length?((1u<<vi.transp.length)-1)<<vi.transp.offset:0);
}
static void blit(void){
  int same=vi.red.offset==16&&vi.green.offset==8&&vi.blue.offset==0;
  if(lum_mat==0&&lum_v<100){int q=lum_v*256/100;for(int i=0;i<W*H;i++){u32 c=px[i];px[i]=((c&0xff00ff)*q>>8&0xff00ff)|((c&0xff00)*q>>8&0xff00);}}   /* secours : assombrir l'image */
  static u32*av,yo=~0u,tot;                                   /* copie de l'image affichee : la memoire video est lente */
  if(!av)av=calloc((size_t)W*H,4);
  int tout=!av||yo!=vi.yoffset||now()-tot>3000||fb_tout;fb_tout=0;if(tout){tot=now();yo=vi.yoffset;}
  for(int y=0;y<H;y++){
    if(av){if(!tout&&!memcmp(av+y*W,px+y*W,W*4))continue;memcpy(av+y*W,px+y*W,W*4);}
    u8*d=fbm+(size_t)(y+vi.yoffset)*fi.line_length+vi.xoffset*(vi.bits_per_pixel/8);u32*s=px+y*W;
    if(vi.bits_per_pixel==32)for(int x=0;x<W;x++)((u32*)d)[x]=same?s[x]|0xff000000u:pk(s[x]);
    else for(int x=0;x<W;x++)((u16*)d)[x]=pk(s[x]);
  }
}
static void map(int rx,int ry,int*x,int*y);
#define BIT(a,b) ((a)[(b)/8]>>((b)%8)&1)
#define ND 6
static struct{int fd,b,n,lx,ly;char nom[24];struct input_absinfo x,y;}dv[ND];static int ndv,act=-1;static u32 act_t;
static int tsc=-1,tn;static unsigned tlec,terr;static u8 tid;static char tbus[16];static int trx,try_;
static int rdreg(int fd,int ad,u8 reg,u8*b,int n){
  struct i2c_msg m[2]={{ad,0,1,&reg},{ad,I2C_M_RD,n,b}};struct i2c_rdwr_ioctl_data d={m,2};
  return ioctl(fd,I2C_RDWR,&d)==2;
}
/* Dalle Goodix : le noyau lui envoie au demarrage le reglage d'un autre ecran.
 * On relit la puce toutes les 2 s et on remet le bon reglage tant qu'il manque. */
static int gfd=-1,gn,gad=0x14;static u8 gcfg[186];static char gmsg[60]="Réglage dalle : aucun";
static int gd_lire(int fd,int reg,u8*b,int n){
  u8 a[2]={reg>>8,reg};struct i2c_msg m[2]={{gad,0,2,a},{gad,I2C_M_RD,n,b}};struct i2c_rdwr_ioctl_data d={m,2};
  return ioctl(fd,I2C_RDWR,&d)==2;
}
static void goodix_tick(void){
  static int etat;u8 b[186];
  if(etat<0)return;
  if(!etat){int f=open("/opt/controleur/goodix.cfg",O_RDONLY|O_CLOEXEC);
    if(f<0||read(f,gcfg,186)!=186){if(f>=0)close(f);etat=-1;return;}
    close(f);etat=1;}
  for(int i=0;i<10&&gfd<0;i++){char p[30];snprintf(p,sizeof p,"/dev/i2c-%d",i);int f=open(p,O_RDWR|O_CLOEXEC);
    if(f<0)continue;
    for(int k=0;k<2&&gfd<0;k++){gad=k?0x5d:0x14;if(gd_lire(f,0x8140,b,3)&&b[0]=='9'){gfd=f;fprintf(stderr,"dalle GT%c%c%c : i2c-%d adresse %02x\n",b[0],b[1],b[2],i,gad);}}
    if(gfd<0)close(f);}
  if(gfd<0){snprintf(gmsg,sizeof gmsg,"Réglage dalle : puce absente");dirty=1;return;}
  if(!gd_lire(gfd,0x8047,b,186))return;
  if(!memcmp(b+1,gcfg+1,183)){snprintf(gmsg,sizeof gmsg,"Réglage dalle : bon (remis %d fois)",gn);return;}
  u8 w[188]={0x80,0x47};memcpy(w+2,gcfg,186);       /* jamais par /proc : le noyau plante si l'adresse a change */
  struct i2c_msg m={gad,0,188,w};struct i2c_rdwr_ioctl_data d={&m,1};int k=ioctl(gfd,I2C_RDWR,&d);
  gn++;dirty=1;snprintf(gmsg,sizeof gmsg,"Réglage dalle : renvoyé (%d)",gn);
  fprintf(stderr,"dalle : mauvais reglage (%02x%02x x %02x%02x), renvoi %d, ecrit %d\n",b[2],b[1],b[4],b[3],gn,k);
}
static void touch_open(void){
  for(int i=0;i<20&&ndv<ND;i++){char p[30];u8 b[ABS_MAX/8+1]={0};snprintf(p,sizeof p,"/dev/input/event%d",i);
    int f=open(p,O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(f<0)continue;
    if(ioctl(f,EVIOCGBIT(EV_ABS,sizeof b),b)>=0&&BIT(b,ABS_MT_POSITION_X)){
      int k=ndv++;dv[k].fd=f;dv[k].b=BIT(b,ABS_MT_SLOT);ioctl(f,EVIOCGABS(ABS_MT_POSITION_X),&dv[k].x);ioctl(f,EVIOCGABS(ABS_MT_POSITION_Y),&dv[k].y);
      if(tac_x>0)dv[k].x.maximum=tac_x;if(tac_y>0)dv[k].y.maximum=tac_y;
      if(ioctl(f,EVIOCGNAME(sizeof dv[k].nom),dv[k].nom)<0)strcpy(dv[k].nom,"?");dv[k].nom[23]=0;
      ioctl(f,EVIOCGRAB,1);fprintf(stderr,"tactile %s : %s %dx%d type %s\n",p,dv[k].nom,dv[k].x.maximum,dv[k].y.maximum,dv[k].b?"B":"A");
    }else close(f);}
  for(int i=0;i<10&&tsc<0;i++){char p[30];u8 b[3]={0},v[2]={0};snprintf(p,sizeof p,"/dev/i2c-%d",i);
    int f=open(p,O_RDWR|O_CLOEXEC);if(f<0)continue;
    if(rdreg(f,0x38,0,b,3)&&(b[2]&15)<=10&&rdreg(f,0x38,0xa3,v,1)&&v[0]!=0&&v[0]!=0xff){tsc=f;tid=v[0];snprintf(tbus,sizeof tbus,"i2c-%d",i);
      fprintf(stderr,"puce FocalTech %02x sur %s\n",tid,p);}
    else close(f);}
}
static struct{int id,x,y;}raw[NT];static int slot;
static char klig[4][92];
static void klog_lire(void){
  static char b[1<<18];int n=klogctl(3,b,sizeof b-1);if(n<=0)return;b[n]=0;
  int k=0;memset(klig,0,sizeof klig);
  for(char*l=strtok(b,"\n");l;l=strtok(0,"\n"))
    if(strcasestr(l,"ft5x")||strcasestr(l,"touch")||strcasestr(l,"goodix")||strcasestr(l,"himax")||strcasestr(l,"it7260")||strcasestr(l,"st1572")||strcasestr(l,"ts-if"))
      snprintf(klig[k++&3],92,"%s",l[0]=='<'&&strchr(l,'>')?strchr(l,'>')+1:l);
}
static void wifi_regler(int on){                                /* en arriere-plan : l'ecran ne doit pas se figer */
  fprintf(stderr,"wifi : %s\n",on?"allume":"eteint");
  if(system(on?
    "(rfkill unblock wifi; ip link set wlan0 up; if command -v nmcli; then nmcli radio wifi on; sleep 12; "
    "ip -4 addr show wlan0 | grep -q inet || nmcli device connect wlan0; "
    "else wpa_cli -i wlan0 reconnect; dhclient -nw wlan0; fi) >/dev/null 2>&1 &":
    "(command -v nmcli && nmcli radio wifi off; ip link set wlan0 down; rfkill block wifi) >/dev/null 2>&1 &")<0)perror("wifi");
}
static void wifi_tick(void){                                    /* demarrage : le reseau peut se lancer apres nous, on repete */
  static const u32 q[3]={1000,20000,60000};static int n;static u32 t0;u32 t=now();if(!t0)t0=t;
  if(wifi_change){wifi_change=0;n=3;wifi_regler(wifi_on);}
  if(n<3&&t-t0>=q[n]){n++;if(!wifi_on)wifi_regler(0);}
}
static void arret_tick(void){
  if(arret==1&&now()-arret_t>4000){arret=0;dirty=1;}
  if(arret==2&&!dirty&&now()-arret_t>300){                     /* le message est affiche : enregistrer, puis eteindre */
    arret=3;arret_t=now();lacher_boutons();if(sale){sale=0;config_ecrire();}
    fprintf(stderr,"extinction demandee depuis l'ecran\n");sync();
    if(system("systemctl poweroff || poweroff")){fprintf(stderr,"extinction refusee\n");arret=0;dirty=1;}}
}
static void*lum_fil(void*z){                                    /* a part : le pilote peut bloquer 0,1 s */
  (void)z;int fait=-1,rate=0;
  for(;;){int v=__atomic_load_n(&lum_v,__ATOMIC_RELAXED);
    if(v!=fait){char b[8];int ok=0,f=open("/dev/backlight-1wire",O_WRONLY|O_CLOEXEC);
      snprintf(b,sizeof b,"%d",v*127/100);if(f>=0){ok=write(f,b,strlen(b))>0;close(f);}
      if(ok){fait=v;rate=0;if(__atomic_exchange_n(&lum_mat,1,__ATOMIC_RELAXED)!=1)fprintf(stderr,"luminosite : retroeclairage\n");}
      else if(++rate>=3&&(f>=0||now()>30000)){fait=v;rate=0;if(__atomic_exchange_n(&lum_mat,0,__ATOMIC_RELAXED)!=0)fprintf(stderr,"luminosite : par logiciel (%s)\n",f<0?"pas de commande":"pas de reponse");lum_redess=1;}}
    usleep(50000);}
  return 0;
}
static void setlum(int X){int v=clampi(10+(X-112-7)*90/546,10,100);if(v!=lum){__atomic_store_n(&lum,v,__ATOMIC_RELAXED);modif();}}
static void draw_info(void){static char sv_[8];
  char l[160],ip[40];int y=BAR+6;ip_get(ip,sizeof ip);
  if(!wifi_on)strcpy(ip,"éteint");else if(wifi_t&&now()-wifi_t<40000&&(ip[0]<'0'||ip[0]>'9'))strcpy(ip,"connexion...");
  snprintf(l,sizeof l,"Version 57   Wi-Fi : %s   Coupures : %d (%d)   Script MPC : %s",ip,coupures,relances_tot,!sc_vit()?"non vu":scv?(snprintf(sv_,8,"%d.%d",scv/10,scv%10),sv_):"OK");text(&FS,16,y+4,l,TXT);y+=24;
  snprintf(l,sizeof l,"%s     %s",ble_msg,app_msg);text(&FS,16,y+4,l,absent?0xf0605a:TXT);y+=24;
  if(enc_n&&!mod_ici())text(&FS,16,y+4,"Module des boutons poussoirs : ne répond pas",0xf0605a);   /* seulement en cas de panne */
  {int x=112,yl=H-271,wl=560,p=(lum-10)*(wl-14)/90;char b[8];text(&FS,16,yl+10,"Lumière",TXT);
   rect(x,yl,wl,42,PAN);rect(x,yl,p+7,42,mel(ACC,45));rect(x+p,yl,14,42,appuye(A_LUM,0)?TXT:ACC);frame(x,yl,wl,42,2,LIN);
   snprintf(b,sizeof b,"%d %%",lum);ctext(&FM,W-60,yl+21,b,TXT,0);zone(x-10,yl-4,wl+20,50,A_LUM,0);}
  {int y0=H-330;char b[60];text(&FM,16,y0+10,"MPC",TXT);bouton(112,y0,268,48,"ÉCRAN DE LA MPC",0,ACC,A_RSO,0);
   bouton(396,y0,190,48,rs_ip,0,ACC,A_RSK,2);snprintf(b,sizeof b,"%s",*rs_mdp?"MOT DE PASSE : OK":"MOT DE PASSE");bouton(594,y0,190,48,b,0,ACC,A_RSK,3);}
  int cf=arret==1;text(&FM,16,H-206,"Écran",TXT);bouton(112,H-216,268,48,cf?"CONFIRMER ?":"ÉTEINDRE",cf,0xd8322c,A_ARRET,0);
  text(&FT,396,H-210,cf?"Toucher encore une fois pour éteindre":"À faire avant de débrancher l'alimentation",MUT);
  text(&FT,396,H-190,cf?"(annulé tout seul après 4 secondes)":"(toucher deux fois)",MUT);
  text(&FM,16,H-146,"Wi-Fi",TXT);bouton(112,H-156,130,48,"ALLUMÉ",wifi_on,ACC,A_WIFI,1);bouton(250,H-156,130,48,"ÉTEINT",!wifi_on,ACC,A_WIFI,0);
  text(&FT,396,H-150,wifi_on?"L'éteindre pour jouer : le Bluetooth":"Le rallumer pour installer une mise à jour",MUT);
  text(&FT,396,H-130,wifi_on?"et le Wi-Fi partagent la même puce":"(connexion en 20 à 30 secondes)",MUT);
  text(&FM,16,H-88,"Réglages",TXT);bouton(152,H-98,228,48,"OPTIONS",0,ACC,A_OPT,0);
  text(&FT,396,H-92,"Boutons, sliders, encodeurs, LIVE, vues,",MUT);text(&FT,396,H-72,"thèmes, confort, presets",MUT);
  text(&FS,16,H-28,"Verrouiller l'écran : garder le doigt 2 s sur « Connecté »",TXT);
}
static void map(int rx,int ry,int*x,int*y){
  float a=(float)(rx-axx.minimum)/(axx.maximum>axx.minimum?axx.maximum-axx.minimum:W);
  float b=(float)(ry-axy.minimum)/(axy.maximum>axy.minimum?axy.maximum-axy.minimum:H);
  if(ech_xy){float t=a;a=b;b=t;}if(inv_x)a=1-a;if(inv_y)b=1-b;
  *x=clampi(a*W,0,W-1);*y=clampi(b*H,0,H-1);
}
static void sync_b(void){
  static int cur[NT];static int init;if(!init){init=1;for(int i=0;i<NT;i++)cur[i]=-1;}
  for(int i=0;i<NT;i++){int x,y;map(raw[i].x,raw[i].y,&x,&y);
    if(raw[i].id!=cur[i]){if(cur[i]>=0)t_up(i);cur[i]=raw[i].id;if(cur[i]>=0)t_down(i,x,y);}
    else if(cur[i]>=0&&(x!=tc[i].x||y!=tc[i].y))t_move(i,x,y);}
}
static struct{int x,y;}ca[NT];static int nca,ax_=-1,ay_=-1;
static void sync_a(void){
  int seen[NT]={0},use[NT]={0};
  for(;;){int bi=-1,bc=-1,bd=1<<30;   /* associe chaque contact au doigt le plus proche */
    for(int i=0;i<NT;i++)if(tc[i].on&&!seen[i])for(int c=0;c<nca;c++)if(!use[c]){
      int x,y;map(ca[c].x,ca[c].y,&x,&y);int d=(x-tc[i].x)*(x-tc[i].x)+(y-tc[i].y)*(y-tc[i].y);if(d<bd)bd=d,bi=i,bc=c;}
    if(bi<0)break;seen[bi]=use[bc]=1;int x,y;map(ca[bc].x,ca[bc].y,&x,&y);t_move(bi,x,y);}
  for(int i=0;i<NT;i++)if(tc[i].on&&!seen[i])t_up(i);
  for(int c=0;c<nca;c++)if(!use[c])for(int i=0;i<NT;i++)if(!tc[i].on){int x,y;map(ca[c].x,ca[c].y,&x,&y);t_down(i,x,y);break;}
  nca=0;
}
static void chip_poll(void){
  u8 b[33];static int bad;
  if(!rdreg(tsc,0x38,0,b,33)){terr++;if(++bad>200){close(tsc);tsc=-1;bad=0;nca=0;sync_a();}return;}
  bad=0;tlec++;int n=b[2]&15;if(n>5)return;
  axx.minimum=axy.minimum=0;if(axx.maximum<W-1)axx.maximum=W-1;if(axy.maximum<H-1)axy.maximum=H-1;
  nca=0;
  for(int i=0;i<n;i++){u8*q=b+3+i*6;int e=q[0]>>6;if(e==1||e==3)continue;
    int x=(q[0]&15)<<8|q[1],y=(q[2]&15)<<8|q[3];trx=x;try_=y;ca[nca].x=x;ca[nca++].y=y;}
  tn=nca;sync_a();
}
static void ev(int type,int code,int v){
  if(type==EV_ABS){
    if(mtb){if(code==ABS_MT_SLOT)slot=v;else if(slot>=0&&slot<NT){
      if(code==ABS_MT_TRACKING_ID)raw[slot].id=v;if(code==ABS_MT_POSITION_X)raw[slot].x=v;if(code==ABS_MT_POSITION_Y)raw[slot].y=v;}}
    else{if(code==ABS_MT_POSITION_X)ax_=v;if(code==ABS_MT_POSITION_Y)ay_=v;}
  }else if(type==EV_SYN){
    if(mtb&&code==SYN_MT_REPORT)mtb=0;   /* pilote annonce B mais parle A */
    if(!mtb&&(code==SYN_MT_REPORT||code==SYN_REPORT)){if(ax_>=0&&ay_>=0&&nca<NT){ca[nca].x=ax_;ca[nca++].y=ay_;}ax_=ay_=-1;}
    if(code==SYN_REPORT){if(mtb)sync_b();else sync_a();}
  }
}

/* ------------------------------------------------ essai sans materiel : --demo */
static void demo_run(void){
  char l[600],f[100];int a,b,c;
  while(fgets(l,sizeof l,stdin)){
    if(sscanf(l,"e %d %d %d",&a,&b,&c)==3)ev(a,b,c);
    else if(sscanf(l,"d %d %d %d",&a,&b,&c)==3)t_down(a,b,c);
    else if(sscanf(l,"m %d %d %d",&a,&b,&c)==3)t_move(a,b,c);
    else if(sscanf(l,"u %d",&a)==1)t_up(a);
    else if(sscanf(l,"i %d",&a)==1)rs_dispo=a;
    else if(sscanf(l,"z %d",&a)==1)actif_t-=a*1000;
    else if(l[0]=='s'&&l[1]=='?')printf("ETAT rs=%d,%d,%d page=%d verrou=%d dort=%d lum=%d vit=%d fin=%d veille=%d\n",rs_on,rs_dispo,rs_pos,page,verrou,dort,lum_v,enc_vit,enc_fin,veille);
    else if(sscanf(l,"t %d %d",&a,&b)==2)enc_tourne(a,b);
    else if(sscanf(l,"p %d %d",&a,&b)==2)enc_pousse(a,b);
    else if(sscanf(l,"b %x",&a)==1){mod_vu=1;mod_releve(a);mod_releve(a);enc_lire();}
    else if(l[0]=='w'){long long us;if(sscanf(l,"w %lld %d %d %d",&us,&a,&b,&c)==4){enc_echant(0,a,b,c,us);if(enc_d[0])printf("ENC %d\n",enc_d[0]);static int q;if(enc_p[0]!=q)printf("PUSH %d\n",enc_p[0]&1);q=enc_p[0];enc_lire();}}
    else if(sscanf(l,"typeb %d",&a)==1){mtb=a;axx.maximum=W;axy.maximum=H;}
    else if(l[0]=='q'){u8 q[256];int n=0,k=0,v;char*p=l+1;while(sscanf(p,"%2x%n",&v,&k)==1){q[n++]=v;p+=k;}mgmt_evt(q,n);printf("CLES %d %d %s\n",nltk,nirk,app_msg);}
    else if(l[0]=='a'){u8 q[256],o[256];int n=0,k=0,v;char*p=l+1;while(sscanf(p,"%2x%n",&v,&k)==1){q[n++]=v;p+=k;}
      n=att(q,n,o);printf("ATT");for(int i=0;i<n;i++)printf(" %02x",o[i]);puts("");}
    else if(sscanf(l,"shot %99s",f)==1){draw();FILE*o=fopen(f,"wb");fprintf(o,"P6 %d %d 255\n",W,H);
      for(int i=0;i<W*H;i++){u8 z[3]={px[i]>>16,px[i]>>8,px[i]};fwrite(z,3,1,o);}fclose(o);}
    if(l[0]=='w')continue;
    accueil_tick();verrou_tick();preset_tick();veille_tick();script_tick();draw();flush_();fflush(stdout);
  }
}
static void touch_rescan(void){static u32 essais;if(essais++>10&&(ndv||tsc>=0))return;
  if(ndv){int s=ndv;ndv=ND;touch_open();ndv=s;}else touch_open();}
#define ACC_PID "/run/controleur-accueil.pid"
static int accueil_seul(void){                                /* --accueil : lance tout au debut du demarrage, garde l'image a l'ecran jusqu'a l'arrivee du controleur */
  int ok=0;for(int i=0;i<1000&&!(ok=!access("/dev/fb0",R_OK|W_OK));i++)usleep(20000);
  if(!ok||fb_open())return 1;
  px=malloc((size_t)W*H*4);accueil(90000);if(!px||!acc_px)return 1;
  FILE*f=fopen(ACC_PID,"w");if(f){fprintf(f,"%d\n",(int)getpid());fclose(f);}
  fprintf(stderr,"accueil affiche a %u ms\n",now());
  for(int k=0;acc_fin;k++,usleep(60000)){
    struct fb_var_screeninfo n;int autre=!k||!ioctl(fbfd,FBIOGET_VSCREENINFO,&n)&&n.yoffset!=vi.yoffset;if(autre&&k)vi=n;
    if(!autre)for(int i=0;i<64&&!autre;i++){int x=(i*211+37)%W,y=(i*97+11)%H;u32 c=acc_px[y*W+x];          /* quelqu'un a-t-il efface l'image ? */
      u8*d=fbm+(size_t)(y+vi.yoffset)*fi.line_length+(x+vi.xoffset)*(vi.bits_per_pixel/8);
      autre=vi.bits_per_pixel==32?((*(u32*)d^pk(c))&0xffffff)!=0:*(u16*)d!=(u16)pk(c);}
    if(autre){console_muette();ioctl(fbfd,FBIOBLANK,0);fb_tout=1;memcpy(px,acc_px,(size_t)W*H*4);blit();}
    if((int)(now()-acc_fin)>=0)break;}
  unlink(ACC_PID);return 0;
}
static int accueil_releve(void){                              /* le controleur prend la suite : arrete l'image, sans ecran noir */
  FILE*f=fopen(ACC_PID,"r");int p=0;if(!f)return 0;if(fscanf(f,"%d",&p)!=1)p=0;fclose(f);unlink(ACC_PID);if(p<2)return 0;
  char n[40],c[20]="";snprintf(n,sizeof n,"/proc/%d/comm",p);if(!(f=fopen(n,"r")))return 0;if(!fgets(c,sizeof c,f))c[0]=0;fclose(f);
  if(strncmp(c,"controleur",10)||kill(p,SIGTERM))return 0;
  for(int i=0;i<50&&!kill(p,0);i++)usleep(2000);
  return 1;
}
static void onsig(int s){(void)s;quit_=1;}
int main(int c,char**v){
  const char*conf="/opt/controleur/controleur.conf";
  for(int i=1;i<c;i++)if(!strcmp(v[i],"--demo"))demo=1;else conf=v[i];
  if(c>1&&!strcmp(v[1],"--accueil"))return accueil_seul();
  config(conf);for(int i=0;i<8;i++)en[i].e=3;page=derniere[0]=tord[0];secv=0;derniere[1]=tord[5];gatt_init();q_clear();for(int i=0;i<NT;i++)raw[i].id=-1;
  if(!demo&&!tac_x)page=P_INFO;
  if(!demo&&fb_open())return 1;
  px=malloc((size_t)W*H*4);BAR=56;M=12;
  rs_ev=eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);{pthread_t h;pthread_attr_t at;pthread_attr_init(&at);pthread_attr_setstacksize(&at,1<<20);   /* 128 Ko par defaut : trop juste pour decoder */
    if(pthread_create(&h,&at,rs_fil,0))fprintf(stderr,"ecran mpc : fil impossible\n");pthread_attr_destroy(&at);}
  if(demo?getenv("ACCUEIL")!=0:!accueil_releve()&&now()<60000)accueil(1500);          /* deja affichee par --accueil : le controleur apparait tout de suite */
  if(!demo)fprintf(stderr,"controleur pret a %u ms\n",now());
  if(demo){absent=0;abonne=1;draw();demo_run();return 0;}
  setpriority(PRIO_PROCESS,0,-15);                            /* passe avant le Wi-Fi et les taches de fond */
  signal(SIGTERM,onsig);signal(SIGINT,onsig);signal(SIGPIPE,SIG_IGN);
  enc_ev=eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);{pthread_t h;if(pthread_create(&h,0,enc_fil,0))fprintf(stderr,"encodeurs : fil impossible\n");if(pthread_create(&h,0,mod_fil,0))fprintf(stderr,"module : fil impossible\n");}
  {pthread_t h;if(pthread_create(&h,0,lum_fil,0))fprintf(stderr,"luminosite : fil impossible\n");}
  u32 tg=now()-9999,tb=now()-9999,td=0,tt=0,ti=0;
  int nadv=0;
  while(!quit_){
    u32 t=now();
    if(t-tb>=(lst<0&&t<45000?1000:3000)&&conn<0){tb=t;if(page==P_INFO){klog_lire();dirty=1;}if(!ndv||tsc<0)touch_rescan();if(lst<0)ble_up();else if(++nadv%5==0&&advert())ble_down();}
    if(t-tg>=2000){tg=t;goodix_tick();}
    if(tsc>=0&&t-tt>=10){tt=t;chip_poll();}
    {static u32 tm;if(now()-tm>2000){tm=now();console_muette();}}
    {static int mv;if(mod_ici()!=mv){mv=mod_ici();dirty=1;}}
    enc_lire();flush_();
    accueil_tick();verrou_tick();preset_tick();veille_tick();script_tick();flush_();      /* tout part avant de dessiner */
    if(clignote()&&t-ti>=125){ti=t;dirty=1;}
    if(page==P_INFO&&t-ti>=300){ti=t;dirty=1;}
    if(__atomic_exchange_n(&rs_neuf,0,__ATOMIC_ACQUIRE))dirty=1;
    if(dirty&&t-td>=16){dirty=0;td=t;draw();blit();}
    mgmt_lire();lien_tick();wifi_tick();arret_tick();if(lum_redess){lum_redess=0;dirty=1;}
    struct pollfd p[4+ND]={{ms,POLLIN,0},{conn<0?lst:-1,POLLIN,0},{conn,POLLIN,0}};
    for(int i=0;i<ndv;i++){p[3+i].fd=dv[i].fd;p[3+i].events=POLLIN;}
    p[3+ndv].fd=enc_ev;p[3+ndv].events=POLLIN;p[3+ndv].revents=0;int nd_=ndv;
    poll(p,4+ndv,dirty||npend||fh!=ft?5:tsc>=0?8:200);
    if(p[3+nd_].revents){uint64_t u;if(read(enc_ev,&u,8)<0){}}
    for(int i=0;i<ndv;i++)if(p[3+i].revents){struct input_event e;
      if(p[3+i].revents&(POLLERR|POLLHUP)){close(dv[i].fd);dv[i].fd=-1;continue;}
      while(read(dv[i].fd,&e,sizeof e)==sizeof e){
        dv[i].n++;if(e.type==EV_ABS&&e.code==ABS_MT_POSITION_X)dv[i].lx=e.value;if(e.type==EV_ABS&&e.code==ABS_MT_POSITION_Y)dv[i].ly=e.value;
        if(tsc>=0)continue;                 /* la lecture directe a priorite */
        if(act!=i){if(act>=0&&t-act_t<1000)continue;act=i;mtb=dv[i].b;axx=dv[i].x;axy=dv[i].y;}
        act_t=t;ev(e.type,e.code,e.value);}}
    if(p[1].revents){conn=accept4(lst,0,0,SOCK_NONBLOCK|SOCK_CLOEXEC);if(conn>=0&&annonce_t){fprintf(stderr,"connexion trop tot, refusee\n");raccrocher();close(conn);conn=-1;annonce_t=now()+6000;if(!annonce_t)annonce_t=1;taire();}
      else if(conn>=0){mtu=23;lien_t=lien_n=mpc_t=now();lien_essais=lien_ok=0;annonce_t=0;fprintf(stderr,"connexion\n");}else if(p[1].revents&(POLLERR|POLLHUP))ble_down();}
    if(p[2].revents){u8 q[512],o[256];int n=recv(conn,q,sizeof q,0);
      static int nl;if(n>0&&nl<80&&q[0]!=0x52){nl++;fprintf(stderr,"ATT %02x %02x%02x (%d)\n",q[0],n>2?q[2]:0,n>1?q[1]:0,n);}
      if(n>0){n=att(q,n,o);if(n>0&&send(conn,o,n,MSG_NOSIGNAL)!=n)perror("ATT");}
      else if(n==0||(errno!=EAGAIN&&errno!=EINTR))ble_lost(5000);}
  }
  lacher_boutons();if(sale)config_ecrire();
  flush_();ble_down();
  if(tty>=0&&arret<3)ioctl(tty,0x4B3A,0);                       /* extinction : laisser le message affiche */
  return 0;
}
