/* Ecran de la MPC a distance : client du partage d'ecran officiel ("Remote Screen", protocole 2, port 7447).
 * Tout se passe dans un fil a part ; la boucle principale ne fait que recopier l'image deja reduite. */
#include <netinet/tcp.h>
#define ZSTD_DISABLE_ASM 1
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#include "zstddeclib.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STB_IMAGE_STATIC
#if defined(__ARM_NEON)
#define STBI_NEON
#endif
#include "stb_image.h"
#pragma GCC diagnostic pop

/* ---- SHA-256, HMAC, PBKDF2 */
typedef struct{uint32_t h[8];uint8_t b[64];uint64_t n;}Sha;
static void sha_bloc(uint32_t*h,const uint8_t*p){
  static const uint32_t K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  uint32_t w[64],s[8];
#define RR(x,n) ((x)>>(n)|(x)<<(32-(n)))
  for(int i=0;i<16;i++)w[i]=(uint32_t)p[4*i]<<24|p[4*i+1]<<16|p[4*i+2]<<8|p[4*i+3];
  for(int i=16;i<64;i++)w[i]=w[i-16]+(RR(w[i-15],7)^RR(w[i-15],18)^w[i-15]>>3)+w[i-7]+(RR(w[i-2],17)^RR(w[i-2],19)^w[i-2]>>10);
  memcpy(s,h,32);
  for(int i=0;i<64;i++){uint32_t a=s[7]+(RR(s[4],6)^RR(s[4],11)^RR(s[4],25))+((s[4]&s[5])^(~s[4]&s[6]))+K[i]+w[i],b=(RR(s[0],2)^RR(s[0],13)^RR(s[0],22))+((s[0]&s[1])^(s[0]&s[2])^(s[1]&s[2]));
    memmove(s+1,s,28);s[4]+=a;s[0]=a+b;}
  for(int i=0;i<8;i++)h[i]+=s[i];
}
static void sha_deb(Sha*c){static const uint32_t H[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};memcpy(c->h,H,32);c->n=0;}
static void sha_aj(Sha*c,const void*d,size_t n){const uint8_t*p=d;while(n--){c->b[c->n++&63]=*p++;if(!(c->n&63))sha_bloc(c->h,c->b);}}
static void sha_fin(Sha*c,uint8_t*o){uint64_t l=c->n*8;uint8_t x=0x80;sha_aj(c,&x,1);x=0;while((c->n&63)!=56)sha_aj(c,&x,1);
  uint8_t t[8];for(int i=0;i<8;i++)t[i]=l>>(56-8*i);sha_aj(c,t,8);for(int i=0;i<32;i++)o[i]=c->h[i/4]>>(24-8*(i&3));}
typedef struct{Sha i,o;}Hmac;                                 /* etats deja amorces par la cle */
static void hmac_cle(Hmac*m,const void*k,size_t n){uint8_t b[64]={0},x[64];if(n>64){Sha s;sha_deb(&s);sha_aj(&s,k,n);sha_fin(&s,b);}else memcpy(b,k,n);
  for(int j=0;j<64;j++)x[j]=b[j]^0x36;sha_deb(&m->i);sha_aj(&m->i,x,64);for(int j=0;j<64;j++)x[j]=b[j]^0x5c;sha_deb(&m->o);sha_aj(&m->o,x,64);}
static void hmac_fait(const Hmac*m,const void*a,size_t na,const void*b,size_t nb,uint8_t*o){Sha s=m->i;uint8_t t[32];sha_aj(&s,a,na);sha_aj(&s,b,nb);sha_fin(&s,t);s=m->o;sha_aj(&s,t,32);sha_fin(&s,o);}
static void pbkdf2(const char*mdp,uint8_t*o){Hmac m;uint8_t u[32];hmac_cle(&m,mdp,strlen(mdp));hmac_fait(&m,"remote-screen/v1",16,"\0\0\0\1",4,u);memcpy(o,u,32);
  for(int i=1;i<10000;i++){hmac_fait(&m,u,32,"",0,u);for(int j=0;j<32;j++)o[j]^=u[j];}}

/* ---- etat partage avec la boucle principale */
#define RSX 32                                                /* bande de gauche : fermer */
static int wifi_on;                                           /* defini avec la configuration */
static int rs_dispo,rs_pos=5,rs_tient;                        /* partage joignable : icone dans la barre, sa place 0 a 5, icone tenue */
static int rs_on,rs_ok,rs_neuf,rs_ev=-1;                      /* ouvert, image recue, a redessiner, reveil du fil */
static char rs_ip[24]="192.168.1.50",rs_mdp[24],rs_msg[2][80];static pthread_mutex_t rs_m=PTHREAD_MUTEX_INITIALIZER;
static uint32_t rs_img[480][800];static int rs_w,rs_h,rs_iw,rs_ih;   /* taille chez la MPC, taille affichee */
static struct{uint8_t k,id;short x,y;}rs_q[256];static int rs_qh,rs_qt;
static void rs_reveil(int f){uint64_t u=1;if(f>=0&&write(f,&u,8)<0){}}
static void rs_dire(const char*a,const char*b){pthread_mutex_lock(&rs_m);snprintf(rs_msg[0],80,"%s",a);snprintf(rs_msg[1],80,"%s",b);pthread_mutex_unlock(&rs_m);__atomic_store_n(&rs_neuf,1,__ATOMIC_RELEASE);}
static void rs_voir(int d){if(__atomic_exchange_n(&rs_dispo,d,__ATOMIC_ACQ_REL)!=d){__atomic_store_n(&rs_neuf,1,__ATOMIC_RELEASE);rs_reveil(enc_ev);}}
static void rs_toucher(int k,int id,int X,int Y){             /* 0 pose, 1 glisse, 2 leve */
  int w=__atomic_load_n(&rs_w,__ATOMIC_RELAXED),h=__atomic_load_n(&rs_h,__ATOMIC_RELAXED);if(!__atomic_load_n(&rs_ok,__ATOMIC_ACQUIRE)||!w||!rs_iw||!rs_ih)return;
  int x=(X-RSX)*w/rs_iw,y=Y*h/rs_ih;x=x<0?0:x>=w?w-1:x;y=y<0?0:y>=h?h-1:y;
  pthread_mutex_lock(&rs_m);
  int d=(rs_qt-1)&255,fait=0;
  if(k==1&&rs_qh!=rs_qt&&rs_q[d].k==1&&rs_q[d].id==id){rs_q[d].x=x;rs_q[d].y=y;fait=1;}
  if(!fait&&((rs_qt+1)&255)!=rs_qh&&(k!=1||((rs_qt-rs_qh)&255)<200)){rs_q[rs_qt].k=k;rs_q[rs_qt].id=id;rs_q[rs_qt].x=x;rs_q[rs_qt].y=y;rs_qt=(rs_qt+1)&255;}
  pthread_mutex_unlock(&rs_m);rs_reveil(rs_ev);
}

/* ---- decodage */
static int lz4_dec(const uint8_t*s,size_t n,uint8_t*d,size_t m){
  const uint8_t*e=s+n;uint8_t*o=d,*f=d+m;
  while(s<e){int t=*s++;size_t l=t>>4;
    if(l==15){int b;do{if(s>=e)return 0;b=*s++;l+=b;}while(b==255);}
    if(l>(size_t)(e-s)||l>(size_t)(f-o))return 0;memcpy(o,s,l);o+=l;s+=l;if(s>=e)break;
    if(e-s<2)return 0;size_t g=s[0]|s[1]<<8;s+=2;l=t&15;
    if(l==15){int b;do{if(s>=e)return 0;b=*s++;l+=b;}while(b==255);}
    l+=4;if(!g||g>(size_t)(o-d)||l>(size_t)(f-o))return 0;
    if(g>=l){memcpy(o,o-g,l);o+=l;}else while(l--){*o=*(o-g);o++;}}
  return o==f;
}
static uint32_t*rs_plein;static uint8_t*rs_tmp;static uint8_t rs_fmt[7];
static void rs_ranger(const uint8_t*s,int x,int y,int w,int h,int q,int uni){
  int p=rs_fmt[0]/8,simple=p==4&&rs_fmt[1]==16&&rs_fmt[3]==8&&rs_fmt[5]==0&&rs_fmt[2]==8&&rs_fmt[4]==8&&rs_fmt[6]==8;
  uint32_t mk=0x010101u*(255u&~((1u<<q)-1)),lo=0x010101u*((1u<<q)-1);
  for(int j=0;j<h;j++){uint32_t*d=rs_plein+(size_t)(y+j)*rs_w+x;
    for(int i=0;i<w;i++){uint32_t v=0;memcpy(&v,s,p);if(!uni)s+=p;
      if(!simple){uint32_t o=0;for(int c=0;c<3;c++){int b=rs_fmt[2+2*c],m=(1<<b)-1,z=v>>rs_fmt[1+2*c]&m;if(q&&q<b)z=(z&~((1<<q)-1))|z>>(b-q);o=o<<8|(uint32_t)(z*255/m);}v=o;}
      else if(q)v=(v&mk)|((v>>(8-q))&lo);
      d[i]=v&0xffffff;}}
}
static void rs_reduire(int x0,int y0,int x1,int y1){           /* moyenne des points couverts : lisible en petit */
  static int fw,fh;static struct{short a;uint16_t p[4];}cx[800],cy[480];int W_=rs_w,H_=rs_h,iw=rs_iw,ih=rs_ih;
  if(fw!=W_||fh!=H_){fw=W_;fh=H_;
    for(int e=0;e<2;e++){int n=e?ih:iw,m=e?H_:W_;
      for(int i=0;i<n;i++){double a=(double)i*m/n,b=(double)(i+1)*m/n;int d=(int)a,r=256;uint16_t p[4]={0};
        if(b-a<1||b-a>3){d=(int)((a+b)/2);if(d>=m)d=m-1;p[0]=256;}
        else{for(int k=0;k<4&&d+k<m;k++){double u=a>d+k?a:d+k,v=b<d+k+1?b:d+k+1;p[k]=v>u?(uint16_t)((v-u)/(b-a)*256+.5):0;r-=p[k];}int g=0;for(int k=1;k<4;k++)if(p[k]>p[g])g=k;p[g]+=r;}
        if(e){cy[i].a=d;memcpy(cy[i].p,p,8);}else{cx[i].a=d;memcpy(cx[i].p,p,8);}}}}
  static uint16_t l[4096+4][3];
  int dx0=x0*iw/W_-1,dx1=x1*iw/W_+2,dy0=y0*ih/H_-1,dy1=y1*ih/H_+2;if(dx0<0)dx0=0;if(dy0<0)dy0=0;if(dx1>iw)dx1=iw;if(dy1>ih)dy1=ih;if(dx0>=dx1)return;
  int sa=cx[dx0].a,sb=cx[dx1-1].a+4;if(sb>W_)sb=W_;
  for(int j=dy0;j<dy1;j++){
    for(int i=sa;i<sb;i++)l[i][0]=l[i][1]=l[i][2]=0;
    for(int k=0;k<4;k++){int p=cy[j].p[k];if(!p)continue;const uint32_t*s=rs_plein+(size_t)(cy[j].a+k)*W_;
      for(int i=sa;i<sb;i++){uint32_t c=s[i];l[i][0]+=(c>>16&255)*p;l[i][1]+=(c>>8&255)*p;l[i][2]+=(c&255)*p;}}   /* 255*256 tient dans 16 bits */
    for(int i=dx0;i<dx1;i++){uint32_t r=0,g=0,b=0;const uint16_t(*s)[3]=l+cx[i].a;
      for(int k=0;k<4;k++){int p=cx[i].p[k];if(!p)continue;r+=s[k][0]*p;g+=s[k][1]*p;b+=s[k][2]*p;}
      rs_img[j][i]=(r>>16)<<16|(g>>16)<<8|b>>16;}}
}
static uint32_t rs32(const uint8_t*p){return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24;}
static int rs16(const uint8_t*p){return p[0]|p[1]<<8;}
static int rs_trame(const uint8_t*p,size_t n){                /* 0 : donnees incorrectes */
  if(n<7||!rs_plein)return 0;int nb=rs16(p+5);size_t o=7;int X0=rs_w,Y0=rs_h,X1=0,Y1=0;static ZSTD_DCtx*z;
  while(nb--){if(n-o<14)return 0;const uint8_t*r=p+o;int x=rs16(r),y=rs16(r+2),w=rs16(r+4),h=rs16(r+6),c=r[8],q=r[9];size_t l=rs32(r+10);o+=14;if(l>n-o)return 0;const uint8_t*d=p+o;o+=l;
    if(!w||!h)continue;if(x+w>rs_w||y+h>rs_h||q>7)return 0;size_t t=(size_t)w*h*(rs_fmt[0]/8);
    if(c==0){if(l!=t)return 0;rs_ranger(d,x,y,w,h,q,0);}
    else if(c==1){if(!lz4_dec(d,l,rs_tmp,t))return 0;rs_ranger(rs_tmp,x,y,w,h,q,0);}
    else if(c==2){if(!z&&!(z=ZSTD_createDCtx()))return 0;if(ZSTD_decompressDCtx(z,rs_tmp,t,d,l)!=t)return 0;rs_ranger(rs_tmp,x,y,w,h,q,0);}
    else if(c==3){if(l!=(size_t)rs_fmt[0]/8)return 0;rs_ranger(d,x,y,w,h,q,1);}
    else if(c==4){int a,b,k;uint8_t*j=stbi_load_from_memory(d,(int)l,&a,&b,&k,3);if(!j)return 0;if(a!=w||b!=h){stbi_image_free(j);return 0;}
      const uint8_t*s=j;for(int v=0;v<h;v++){uint32_t*e=rs_plein+(size_t)(y+v)*rs_w+x;for(int u=0;u<w;u++,s+=3)e[u]=(uint32_t)s[0]<<16|s[1]<<8|s[2];}stbi_image_free(j);}
    else return 0;
    if(x<X0)X0=x;if(y<Y0)Y0=y;if(x+w>X1)X1=x+w;if(y+h>Y1)Y1=y+h;}
  if(X1>X0)rs_reduire(X0,Y0,X1,Y1);
  return 1;
}
/* ---- liaison */
static int rs_env(int f,int t,const void*d,int n){uint8_t b[600];b[0]=t;b[1]=n;b[2]=n>>8;b[3]=b[4]=0;memcpy(b+5,d,n);
  for(int o=0;o<n+5;){int k=send(f,b+o,n+5-o,MSG_NOSIGNAL|MSG_DONTWAIT);if(k>0){o+=k;continue;}if(k<0&&errno!=EAGAIN&&errno!=EINTR)return 0;struct pollfd p={f,POLLOUT,0};if(poll(&p,1,3000)<1)return 0;}return 1;}
static int rs_vivant(void){return __atomic_load_n(&rs_on,__ATOMIC_ACQUIRE);}
static int rs_session(void){                                  /* 0 : reessayer, 1 : ne pas insister */
  char ip[24],mdp[24],t[80];pthread_mutex_lock(&rs_m);strcpy(ip,rs_ip);strcpy(mdp,rs_mdp);rs_qh=rs_qt=0;pthread_mutex_unlock(&rs_m);
  static uint8_t*buf;const size_t MAXB=9u<<20;if(!buf&&!(buf=malloc(MAXB))){rs_dire("Mémoire insuffisante","");return 1;}
  struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(7447)};int port=0;char*dp=strchr(ip,':');if(dp){*dp=0;port=atoi(dp+1);if(port>0)a.sin_port=htons(port);}
  if(inet_pton(AF_INET,ip,&a.sin_addr)!=1){rs_dire("Adresse de la MPC incorrecte","Exemple : 192.168.1.50");return 1;}
  snprintf(t,sizeof t,"MPC : %s",ip);rs_dire("Connexion à la MPC...",t);
  int f=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0),fin=0,un=1;if(f<0)return 0;
  setsockopt(f,IPPROTO_TCP,TCP_NODELAY,&un,sizeof un);
  if(connect(f,(void*)&a,sizeof a)<0){int e=errno;if(e==EINPROGRESS){for(int i=0;i<20&&rs_vivant();i++){struct pollfd p={f,POLLOUT,0};if(poll(&p,1,200)>0){socklen_t l=sizeof e;getsockopt(f,SOL_SOCKET,SO_ERROR,&e,&l);break;}e=ETIMEDOUT;}}
    if(e){if(rs_vivant())rs_voir(0);if(e==ECONNREFUSED)rs_dire("Remote Screen est éteint sur la MPC","Préférences > Enhancements > Remote Screen");else rs_dire("MPC introuvable sur le Wi-Fi","Vérifier le Wi-Fi des deux côtés et l'adresse");close(f);return 0;}}
  uint8_t cle[32],sn[16],cn[16],pv[32];Hmac hm;int etape=0,caps=0,drap=0;size_t eu=0;uint32_t vu=now();
  while(rs_vivant()){
    struct pollfd p[2]={{f,POLLIN,0},{rs_ev,POLLIN,0}};poll(p,2,1000);
    if(p[1].revents){uint64_t u;if(read(rs_ev,&u,8)<0){}}
    if(etape==2&&caps){uint8_t m[1+8*32];int n=0;pthread_mutex_lock(&rs_m);while(rs_qh!=rs_qt&&n<32){uint8_t*e=m+1+8*n++;e[0]=rs_q[rs_qh].k;e[1]=rs_q[rs_qh].id;e[2]=rs_q[rs_qh].x;e[3]=rs_q[rs_qh].x>>8;e[4]=rs_q[rs_qh].y;e[5]=rs_q[rs_qh].y>>8;e[6]=e[7]=0;rs_qh=(rs_qh+1)&255;}
      int reste=rs_qh!=rs_qt;pthread_mutex_unlock(&rs_m);if(n){m[0]=n;if(!rs_env(f,12,m,1+8*n))break;}if(reste)rs_reveil(rs_ev);}
    if(now()-vu>12000){rs_dire("La MPC ne répond plus","Nouvel essai...");break;}
    if(!p[0].revents)continue;
    size_t veut=5;if(eu>=5){veut=5+(size_t)rs32(buf+1);if(veut>MAXB){rs_dire("Réponse inattendue de la MPC","");fin=1;break;}}
    if(eu<veut){ssize_t k=recv(f,buf+eu,veut-eu,MSG_DONTWAIT);if(k==0||(k<0&&errno!=EAGAIN&&errno!=EINTR)){if(etape<2)rs_dire("La MPC a refusé la connexion","Elle bloque quelques secondes après un mauvais mot de passe");else rs_dire("Liaison coupée par la MPC","Nouvel essai...");break;}if(k<0)continue;eu+=k;vu=now();}
    if(eu<5)continue;size_t n=rs32(buf+1);if(n>MAXB-5){fin=1;rs_dire("Réponse inattendue de la MPC","");break;}if(eu<n+5)continue;
    int ty=buf[0];uint8_t*d=buf+5;eu=0;
    if(ty==1&&etape==0){
      if(n<24||rs32(d)!=0x52435352||rs16(d+4)<2){rs_dire("Ce n'est pas le partage d'écran de la MPC","");fin=1;break;}
      drap=d[6];memcpy(sn,d+8,16);int r=open("/dev/urandom",O_RDONLY|O_CLOEXEC);if(r<0||read(r,cn,16)!=16){if(r>=0)close(r);break;}close(r);
      uint8_t x[43],m[49];pbkdf2(mdp,cle);hmac_cle(&hm,cle,32);memcpy(x,"RSCR-client",11);memcpy(x+11,sn,16);memcpy(x+27,cn,16);
      memcpy(m,cn,16);hmac_fait(&hm,x,43,"",0,m+16);m[48]=31;memcpy(x,"RSCR-server",11);hmac_fait(&hm,x,43,"",0,pv);
      if(!rs_env(f,2,m,49))break;etape=1;}
    else if(ty==3&&etape==1){if(!n||!d[0]){rs_dire("Mot de passe refusé","Le retaper : page Connecté, MOT DE PASSE");fin=1;break;}
      if((drap&1)&&(n<33||memcmp(d+1,pv,32))){rs_dire("Cet appareil n'est pas la bonne MPC","");fin=1;break;}etape=2;vu=now();}
    else if(ty==4&&etape==2){if(n<12||n<14u+d[11]){fin=1;break;}int w=rs16(d),h=rs16(d+2),b=d[4];caps=d[12+d[11]+1];int rot=d[12+d[11]],bon=w>=16&&h>=16&&w<=4096&&h<=4096&&(size_t)w*h<=2100000&&!rot&&(b==16||b==24||b==32);
      for(int i=0;i<3;i++)if(d[6+2*i]<1||d[6+2*i]>8||d[5+2*i]+d[6+2*i]>b)bon=0;
      if(!bon){rs_dire("Format d'écran inconnu","");fin=1;break;}
      __atomic_store_n(&rs_ok,0,__ATOMIC_RELEASE);free(rs_plein);free(rs_tmp);rs_plein=calloc((size_t)w*h,4);rs_tmp=malloc((size_t)w*h*4);if(!rs_plein||!rs_tmp){fin=1;break;}
      memcpy(rs_fmt,d+4,7);int iw=800-RSX,ih=iw*h/w;if(ih>480){ih=480;iw=ih*w/h;}rs_iw=iw;rs_ih=ih;rs_h=h;__atomic_store_n(&rs_w,w,__ATOMIC_RELEASE);memset(rs_img,0,sizeof rs_img);
      fprintf(stderr,"ecran mpc : %dx%d, affiche %dx%d\n",w,h,iw,ih);}
    else if(ty==5&&etape==2){if(!rs_trame(d,n)){fprintf(stderr,"ecran mpc : image incorrecte\n");rs_dire("Image illisible","Nouvel essai...");break;}
      if(!rs_env(f,6,d,4))break;rs_voir(1);__atomic_store_n(&rs_ok,1,__ATOMIC_RELEASE);__atomic_store_n(&rs_neuf,1,__ATOMIC_RELEASE);rs_reveil(enc_ev);}
    else if(ty==9){if(n<8||!rs_env(f,10,d,8))break;}
    else if(ty==11){int l=n?d[0]:0;if(l>(int)n-1)l=n?n-1:0;if(l>10&&!memcmp(d+1,"server full",11))rs_dire("Écran déjà utilisé ailleurs","Fermer le programme Remote Screen du PC");else rs_dire("La MPC a fermé le partage","Nouvel essai...");break;}
    else if(ty<1||ty>15)break;
  }
  if(etape==2)rs_env(f,11,"\4bye!",5);
  close(f);__atomic_store_n(&rs_ok,0,__ATOMIC_RELEASE);__atomic_store_n(&rs_neuf,1,__ATOMIC_RELEASE);rs_reveil(enc_ev);return fin;
}
static int rs_sonder(void){                                   /* le partage de la MPC repond-il ? une connexion breve, sans mot de passe */
  char ip[24];pthread_mutex_lock(&rs_m);strcpy(ip,rs_ip);pthread_mutex_unlock(&rs_m);int port=7447;char*c=strchr(ip,':');if(c){*c=0;port=atoi(c+1);}
  struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(port)};if(inet_pton(AF_INET,ip,&a.sin_addr)!=1)return 0;
  int f=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0),ok=0;if(f<0)return 0;uint8_t b[29];int n=0;
  if(!connect(f,(void*)&a,sizeof a)||errno==EINPROGRESS)for(int i=0;i<10&&!rs_vivant()&&n<9;i++){struct pollfd p={f,POLLIN,0};if(poll(&p,1,200)<1)continue;int k=recv(f,b+n,sizeof b-n,MSG_DONTWAIT);if(k<=0)break;n+=k;}
  if(n>=9&&b[0]==1&&rs32(b+5)==0x52435352)ok=1;close(f);return ok;
}
static int rs_reseau(void){                                   /* Wi-Fi allume et adresse recue */
  if(!__atomic_load_n(&wifi_on,__ATOMIC_RELAXED))return 0;if(demo)return 1;
  struct ifreq q;memset(&q,0,sizeof q);strcpy(q.ifr_name,"wlan0");int f=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(f<0)return 0;int k=ioctl(f,SIOCGIFADDR,&q);close(f);return k>=0;
}
static void*rs_fil(void*z){
  (void)z;setpriority(PRIO_PROCESS,0,5);                      /* sous Linux : ce fil seulement, il passe apres les commandes */
  int stop=0;
  for(;;){
    if(!rs_vivant()||stop){struct pollfd p={rs_ev,POLLIN,0};int att=poll(&p,1,demo?300:rs_dispo?15000:8000);
      if(!att&&!rs_vivant()){if(!rs_reseau())rs_voir(0);else if(!rs_dispo&&rs_sonder())rs_voir(1);continue;}      /* trouvee : on ne sonde plus */
      uint64_t u;if(read(rs_ev,&u,8)<0){}{int d=2;if(__atomic_compare_exchange_n(&rs_on,&d,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){stop=0;rs_reveil(rs_ev);}}if(!rs_vivant())stop=0;continue;}
    {int d=2;__atomic_compare_exchange_n(&rs_on,&d,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);}
    stop=rs_session();for(int i=0;i<15&&!stop&&rs_vivant();i++)usleep(200000);}
  return 0;
}
