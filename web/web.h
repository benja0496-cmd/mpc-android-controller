/* Navigateur : la page appelle ces fonctions, le moteur appelle envoi() */
#define JS(n) __attribute__((import_module("page"),import_name(#n)))
#define VERS(n) __attribute__((export_name(#n)))
JS(envoi) void js_envoi(int type,const void*d,int n);
static u32*part;static int libre_f=1;static u32 image_t;
static void sortie(int t,const void*d,int n){js_envoi(t,d,n);}
static int notify_(const u8*d,int n){sortie('M',d,n);return 1;}
static void agir(int a){u8 b=a;sortie('A',&b,1);}
static void blit(void){
  size_t n=(size_t)DW*DH;for(size_t i=0;i<n;i++){u32 c=px[i];part[i]=0xff000000u|(c&0xff00)|(c>>16&255)|(c&255)<<16;}
  __atomic_thread_fence(__ATOMIC_SEQ_CST);libre_f=0;image_t=now();sortie('F',"",0);
}
static void taille(int w,int h){DW=w;DH=h;H=480;ECH=h/480.f;W=(int)(w/ECH);gl_vider();px=realloc(px,(size_t)w*h*4);}
static void brut_in(const u8*p,int n){                         /* MIDI ordinaire (cable USB) */
  static int st,k;static u8 d[2];
  for(int i=0;i<n;i++){int c=p[i];
    if(c>=0xf8)continue;
    if(c&0x80){if(c==0xf7){if(sxn>0)sysex_in(sx,sxn);sxn=-1;st=0;}else{sxn=c==0xf0?0:-1;st=c<0xf0?c:0;}k=0;continue;}
    if(sxn>=0){if(sxn<(int)sizeof sx)sx[sxn++]=c;continue;}
    if(!st)continue;d[k++]=c;int two=(st&0xf0)!=0xc0&&(st&0xf0)!=0xd0;if(k>two){midi_in(st,d[0],two?d[1]:0);k=0;}}
}
static void tout_lever(void){for(int i=0;i<NT;i++)if(tc[i].on){tc[i].bouge=1;if(tc[i].t==A_QL)tc[i].v0=1;t_up(i);}lacher_boutons();}
static void retour_(void){                                     /* touche « retour » : ferme ce qui est ouvert, ne quitte jamais */
  if(verrou)return;dirty=1;if(kb){kb=0;return;}
  if(rs_on){__atomic_store_n(&rs_on,0,__ATOMIC_RELEASE);rs_reveil(rs_ev);nhz=0;return;}
  if(plein){plein=0;return;}if(page==P_OP)aller(P_INFO);else if(page==P_INFO)aller(page_av>=0&&page_av!=P_INFO&&page_av!=P_OP?page_av:derniere[secv]);
}
static int hexa(const char*p,u8*q,int m){int n=0,v,k;while(n<m&&sscanf(p,"%2x%n",&v,&k)==1){q[n++]=v;p+=k;}return n;}
static void commande(char*l){
  int a,b,c;u8 q[600];l[strcspn(l,"\r\n")]=0;char*z=l[0]&&l[1]?l+2:l+1;
#define LX(v) clampi((int)((v)/ECH),0,W-1)
#define LY(v) clampi((int)((v)/ECH),0,H-1)
  switch(l[0]){
  case 'd':if(sscanf(z,"%d %d %d",&a,&b,&c)==3&&a>=0&&a<NT){if(tc[a].on)t_up(a);t_down(a,LX(b),LY(c));}break;
  case 'm':if(sscanf(z,"%d %d %d",&a,&b,&c)==3&&a>=0&&a<NT)t_move(a,LX(b),LY(c));break;
  case 'u':a=atoi(z);if(a>=0&&a<NT)t_up(a);break;
  case 'l':tout_lever();break;
  case 'k':libre=1;break;
  case 'f':libre_f=1;break;
  case 'C':a=atoi(z);if(a!=abonne){if(!a&&abonne)coupures++;abonne=a;mpc_t=now();libre=1;sxn=-1;q_clear();dirty=1;}break;
  case 'B':absent=atoi(z)==2;{char*t=strchr(z,' ');snprintf(ble_msg,sizeof ble_msg,"%s",t?t+1:"");}dirty=1;break;
  case 'N':snprintf(tel_nom,sizeof tel_nom,"%s",z);dirty=1;break;
  case 'J':memmove(jrn,jrn+1,sizeof jrn-sizeof jrn[0]);snprintf(jrn[NJ-1],sizeof jrn[0],"%s",z);if(page==P_INFO)dirty=1;break;
  case 'Q':rapide=atoi(z);dirty=1;break;
  case 'E':tenvoi=atoi(z);if(page==P_INFO)dirty=1;break;
  case 'T':mtu=clampi(atoi(z),23,185);break;
  case 'U':usb=atoi(z);q_clear();dirty=1;break;
  case 'P':dehors=atoi(z);libre_f=1;if(dehors){ca_on=ca_tient=0;ca_seul=-1;}tout_lever();if(dehors&&sale){sale=0;config_ecrire();}actif_t=now();dirty=1;break;
  case 'G':{int d,e;if(sscanf(z,"%d %d %d %d %d",&a,&b,&c,&d,&e)==5)ca_gyro(a/1e4f,b/1e4f,c/1e4f,d/1e4f,e);}break;
  case 'H':ca_lux(atoi(z)/10.f);break;
  case 'D':if(sscanf(z,"%d %d",&a,&b)==2)ca_prox(a/100.f,b/100.f);break;
  case 'A':ca_secoue(atoi(z)/100.f);break;
  case 'I':snprintf(lien_d,sizeof lien_d,"%s",z);if(page==P_INFO)dirty=1;break;
  case 'Y':ca_abs=atoi(z);dirty=1;break;
  case 't':ca_tick();break;
  case 'X':retour_();break;
  case 'R':ble_in(q,hexa(z,q,600));break;
  case 'r':brut_in(q,hexa(z,q,600));break;
  }
}

static char ligne[4096];static int pret;
VERS(ligne_) char*w_ligne(void){return ligne;}
VERS(image_) u32*w_image(void){return part;}
VERS(taille_) void w_taille(int w,int h){tout_lever();part=realloc(part,(size_t)w*h*4);taille(w,h);dirty=1;libre_f=1;}
VERS(ouvrir_) void w_ouvrir(int anglais,int w,int h){
  static const char conf[]="/reglages.conf";int neuf=access(conf,R_OK);langue=anglais;
  lg_noms(cnom,sizeof cnom);lg_noms(qn,sizeof qn);lg_noms(qv,sizeof qv);lg_noms(tnom,sizeof tnom);lg_noms(tpre,sizeof tpre);lg_noms(pr_nom,sizeof pr_nom);lg_noms(pl_nom,sizeof pl_nom);
  config(conf);if(neuf){canal=2;theme=7;style=icones=1;}
  enc_n=8;wifi_on=0;usb=1;enc_vit=1;enc_fin=0;lum=100;for(int i=0;i<8;i++)en[i].e=3;{int k=5;for(int i=5;i<10;i++)if(tord[i]!=9)tord[k++]=tord[i];tord[9]=9;}
  page=derniere[0]=tord[0];secv=0;derniere[1]=tord[5];page_av=page;q_clear();BAR=56;M=12;ca_abs=63;pret=1;w_taille(w,h);agir(10+langue);}
VERS(commande_) void w_commande(void){if(pret)commande(ligne);}
VERS(recu_) void w_recu(int n){if(pret&&n<=(int)sizeof ligne)brut_in((u8*)ligne,n);}
VERS(tour_) void w_tour(void){                                    /* a chaque image du navigateur, et apres chaque toucher */
  static u32 ti;static int dim=-1;if(!pret)return;u32 t=now();
  verrou_tick();preset_tick();veille_tick();script_tick();flush_();
  if(dort!=dim){dim=dort;u8 b=dort;sortie('L',&b,1);}
  if((clignote()&&t-ti>=125)||(page==P_INFO&&t-ti>=500)){ti=t;dirty=1;}}
VERS(dessine_) void w_dessine(void){if(pret&&dirty&&!dehors){dirty=0;draw();blit();}}
VERS(sauver_) void w_sauver(void){if(sale){sale=0;config_ecrire();}}
int main(void){return 0;}
