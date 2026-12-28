/* Partie telephone : remplace l'ecran, la dalle et le Bluetooth de la carte.
 * Entree : une commande par ligne. Sortie : type, longueur (16 bits), contenu. Image : fichier partage. */
static u32*part;static int libre_f=1;static u32 envoi_t,image_t;
static void sortie(int t,const void*d,int n){
  u8 b[600];if(n>590)return;b[0]=t;b[1]=n;b[2]=n>>8;if(n)memcpy(b+3,d,n);
  for(int o=0;o<n+3;){int k=write(1,b+o,n+3-o);if(k>0)o+=k;else if(k<0&&errno!=EINTR){quit_=1;return;}}
}
static int notify_(const u8*d,int n){                          /* un paquet a la fois : Android rend la main quand il est parti */
  if(demo){printf("MIDI");for(int i=0;i<n;i++)printf(" %02x",d[i]);puts("");return 1;}
  if(!libre)return 0;libre=0;envoi_t=now();sortie('M',d,n);return 1;
}
static void agir(int a){u8 b=a;if(demo)printf("ACTION %d\n",a);else sortie('A',&b,1);}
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
static int android_main(int c,char**v){{u8 lg=10+langue;sortie('A',&lg,1);}                       /* moteur --android image largeur hauteur reglages */
  if(c<6)return 2;int w=atoi(v[3]),h=atoi(v[4]);if(w<h||h<200||w>8000)return 2;
  int f=open(v[2],O_RDWR|O_CLOEXEC);if(f<0||ftruncate(f,(off_t)w*h*4))return perror("image"),3;
  part=mmap(0,(size_t)w*h*4,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);close(f);if(part==MAP_FAILED)return perror("mmap"),3;
  signal(SIGPIPE,SIG_IGN);signal(SIGTERM,onsig);taille(w,h);accueil(1500);
  static char buf[65536];int nb=0;u32 td=0,ti=0;fcntl(0,F_SETFL,fcntl(0,F_GETFL)|O_NONBLOCK);int dim=-1;
  while(!quit_){
    u32 t=now();
    if(!libre&&t-envoi_t>1500)libre=1;                         /* accuse perdu */
    if(!libre_f&&t-image_t>500)libre_f=1;
    accueil_tick();verrou_tick();preset_tick();veille_tick();script_tick();flush_();
    ca_tick();{static int cv=-1;int m=ca_veut();if(m!=cv){cv=m;u8 b=m;sortie('S',&b,1);}}
    if(dort!=dim){dim=dort;u8 b=dort;sortie('L',&b,1);}
    if(clignote()&&t-ti>=125){ti=t;dirty=1;}
    if(page==P_INFO&&t-ti>=500){ti=t;dirty=1;}
    if(__atomic_exchange_n(&rs_neuf,0,__ATOMIC_ACQUIRE))dirty=1;
    if(dirty&&libre_f&&!dehors&&t-td>=8){dirty=0;td=t;draw();blit();}
    struct pollfd p[2]={{0,POLLIN,0},{enc_ev,POLLIN,0}};
    poll(p,2,dirty&&libre_f&&!dehors?4:(npend||fh!=ft)&&libre?5:dehors?500:ca_veut()>>3||ca_bas?10:25);
    if(p[1].revents){uint64_t u;if(read(enc_ev,&u,8)<0){}}
    if(p[0].revents){int n=read(0,buf+nb,sizeof buf-1-nb);if(n==0||(n<0&&errno!=EAGAIN&&errno!=EINTR))break;
      if(n>0){nb+=n;buf[nb]=0;char*d=buf,*e;while((e=strchr(d,'\n'))){*e=0;commande(d);d=e+1;}nb=buf+nb-d;memmove(buf,d,nb);if(nb>60000)nb=0;}}
  }
  lacher_boutons();if(sale)config_ecrire();return 0;
}
