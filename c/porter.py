# Transforme controleur.c (v57, inchange) et ecran.h en moteur.c / ecran_tel.h pour le telephone. Chaque remplacement doit trouver sa cible.
import re
s=open('controleur.c').read()
def r(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
def bloc(deb,fin,neuf):
    global s
    assert s.count(deb)==1,deb;i=s.index(deb);j=s.index(fin,i);s=s[:i]+neuf+s[j:]
r('#include "font.h"\n','');r('#include "ecran.h"','#include "ecran_tel.h"')
r('static char cfg_nom[20]="NanoPi MIDI"','static int usb,libre=1,rapide,tenvoi,dehors;static char tel_nom[60]="le téléphone";\n#define NJ 9\nstatic char jrn[NJ][120];\nstatic char cfg_nom[20]="Telephone"')
bloc('static void rect(int x,int y,int w,int h,u32 c){','static void pave(','#include "dessin.h"\n')
bloc('static int nextc(const char**s){','/* ------------------------------------------------ MIDI et file','')
# envoi : par Android ; MIDI ordinaire par le cable
bloc('static int notify_(const u8*d,int n){','static void flush_','static int notify_(const u8*d,int n);\n')
r('u8 p[200];int n=1,h=fh,k=0;u32 t=now()&0x1fff;p[0]=0x80|t>>7;','u8 p[200];int n=!usb,h=fh,k=0;u32 t=now()&0x1fff;p[0]=0x80|t>>7;')
r('p[n++]=0x80|(t&127);p[n++]=fifo[h].st','if(!usb)p[n++]=0x80|(t&127);p[n++]=fifo[h].st');r('p[n++]=0x80|(t&127);p[n++]=pl[k].st','if(!usb)p[n++]=0x80|(t&127);p[n++]=pl[k].st')
# formes lissees
bloc('static void tri(int cx,int cy,int r,int d,u32 c){','static void bouton(','''static void tri(int cx,int cy,int r,int d,u32 c){          /* pointe : 0 gauche 1 droite 2 haut 3 bas */
  float a=r*.5f,b=r*.95f,s=d&1?1:-1,x=cx+.5f,y=cy+.5f;
  if(d<2)poly((float[]){x+s*a,y,x-s*a,y-b,x-s*a,y+b},3,c);else poly((float[]){x,y+s*a,x-b,y-s*a,x+b,y-s*a},3,c);
}
''')
r('for(int k=0;k<6;k++)rect(cx-10+k,cy+1+k,20-2*k,1,c);','poly((float[]){cx-10,cy+.5f,cx+10,cy+.5f,cx+4,cy+7,cx-4,cy+7},4,c);')
r('if(ro)for(int q=-9;q<10;q++){rect(x+w/2+q-1,y+h/2+q-1,3,3,0xffffff);rect(x+w/2+q-1,y+h/2-q-1,3,3,0xffffff);}','float X=x+w/2,Y=y+h/2;if(ro){trait(X-9,Y-9,X+9,Y+9,3.5f,0xffffff);trait(X-9,Y+9,X+9,Y-9,3.5f,0xffffff);}')
r('else for(int q=0;q<14;q++)rect(x+w/2-8+(q<5?q:4+(q-4)),y+h/2+(q<5?q-1:3-(q-4)),3,3,0xffffff);','else{trait(X-8,Y,X-3,Y+5,3.5f,0xffffff);trait(X-3,Y+5,X+7,Y-6,3.5f,0xffffff);}')
r('for(int k=0;k<11;k++)rect(x+w-14+k,y+3+k,11-k,1,ACC);','poly((float[]){x+w-15,y+2,x+w-2,y+2,x+w-2,y+15},3,ACC);')
r('for(int k=0;k<5;k++)rect(x+cw-19+k,y+10+k,2,3,BG);for(int k=0;k<8;k++)rect(x+cw-15+k,y+14-k,2,3,BG);','trait(x+cw-18,y+11,x+cw-14,y+15,2.5f,BG);trait(x+cw-14,y+15,x+cw-7,y+7,2.5f,BG);')
r('for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)px[j*W+i]=mel(px[j*W+i],p);','for(int j=DV(y);j<DV(y+h)&&j<DH;j++)for(int i=DV(x);i<DV(x+w)&&i<DW;i++)px[j*DW+i]=mel(px[j*DW+i],p);')
# rangees du bas prevues pour 800 points : etirees a la largeur du telephone
i=s.index('  fleche(M,y,60,h,0,CMD(60,127));snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+nc)');j=s.index('static void gros_potard(')
s=s[:i]+'''  fleche(M,y,X8(60),h,0,CMD(60,127));snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+nc);ctext(textw(&FS,b)>X8(120)?&FT:&FS,M+X8(124),y+h/2,b,TXT,X8(124));fleche(M+X8(188),y,X8(60),h,1,CMD(61,127));
  fleche(X8(276),y,X8(60),h,2,CMD(62,127));fleche(X8(468),y,X8(60),h,3,CMD(63,127));
  snprintf(b,sizeof b,"Scènes %d-%d",gsce+1,gsce+GR);ctext(textw(&FS,b)>X8(126)?&FT:&FS,X8(402),y+h/2,b,TXT,X8(130));
  for(int k=0;k<2;k++)bouton(X8(540)+k*X8(56),y,X8(52),h,k?"16":"8",(nc>8)==k,ACC,A_CVUE,k);
  bouton(X8(660),y,W-M-X8(660),h,"STOP TOUT",stopid>=0,0xd8322c,A_STOP,0);
  if(clmsg&&now()-clt<6000){rrect(W/2-280,190,560,90,10,ACC);u32 k=contraste(ACC);ctext(&FM,W/2,218,"Script de la MPC trop ancien",k,540);
    snprintf(b,sizeof b,scv?"version %d.%d, il faut la 3.5":"il faut la 3.5",scv/10,scv%10);ctext(&FS,W/2,254,b,k,540);}
  else clmsg=0;
}
'''+s[j:]
bloc('static void barre_pistes(int y,int h){char b[40];','static void nom2(','''static void barre_pistes(int y,int h){char b[40];
  snprintf(b,sizeof b,"Pistes %d-%d",gpis*GC+1,gpis*GC+(mvue16?16:GC));fleche(M,y,X8(60),h,0,CMD(60,127));
  ctext(textw(&FS,b)>X8(126)?&FT:&FS,M+X8(126),y+h/2,b,TXT,X8(128));fleche(M+X8(192),y,X8(60),h,1,CMD(61,127));
  bouton(M+X8(260),y,X8(52),h,0,0,ACC,CMD(70,6));prise(M+X8(260)+X8(52)/2,y+h/2,TXT);
}
''')
r('bouton(x+k*62,y,58,h,','bouton(x+k*X8(62),y,X8(58),h,')
bloc('  fleche(M,y,60,h,0,CMD(107,1));pave(M+64,','}\nstatic const char*mpn','''  fleche(M,y,X8(60),h,0,CMD(107,1));pave(M+X8(64),y,X8(140),h,mel(tcol,40));ctext(&FS,M+X8(134),y+h/2,tnom[0]?tnom:"-",TXT,X8(134));fleche(M+X8(208),y,X8(60),h,1,CMD(107,2));
  for(int k=0;k<2;k++){fleche(M+X8(276)+k*X8(102),y,X8(42),h,k,A_QMODE,k);}
  ctext(&FT,M+X8(348),y+h/2,"MODE",appuye(A_QMODE,0)||appuye(A_QMODE,1)?TXT:ACC,X8(58));
  for(int k=0;k<2;k++)zone(M+X8(274)+k*X8(74),y-4,X8(74),h+8,A_QMODE,k);
  bouton(M+X8(428),y,X8(86),h,"PLUGIN",0,ACC,CMD(70,6));
  if(qvue8)for(int k=0;k<2;k++)bouton(M+X8(520)+k*X8(66),y,X8(62),h,k?"9-16":"1-8",qpage==k,ACC,A_QPAGE,k);
  choix816(X8(668),y,h,!qvue8,A_QVUE);
''')
r('gris=enc_n&&evr<0&&i/8!=qpage;','gris=0;');r('ap||!gris&&i%8<enc_n?ACC:MUT','ap?ACC:MUT')
r('if(!qvue8&&enc_n&&i/8!=qpage){qpage=i/8;tc[id].v0=1;}break;','break;')
r('fw=gd?230:114,x2=332+fw+4;barre_pistes(y,h);bouton(566,y,46,h,0,0,ACC,A_PLEIN,1);coins(589,y+h/2,TXT,0);','fw=X8(gd?230:114),x2=X8(332)+fw+X8(4);barre_pistes(y,h);bouton(X8(566),y,X8(46),h,0,0,ACC,A_PLEIN,1);coins(X8(566)+X8(46)/2,y+h/2,TXT,0);')
r('bouton(332,y,fw,h,0,0,ACC,A_MPAR,0)','bouton(X8(332),y,fw,h,0,0,ACC,A_MPAR,0)');r('332+fw/2,y+h/2,t,ACC,fw-6','X8(332)+fw/2,y+h/2,t,ACC,fw-6')
r('bouton(618+k*58,y,54,h,vm[k]','bouton(X8(618)+k*X8(58),y,X8(54),h,vm[k]')
r('bouton(M+t[i].x,y,t[i].w,hh,','bouton(M+X8(t[i].x),y,i==4?W-2*M-X8(t[i].x):X8(t[i].w),hh,')
r('"Copie le nouveau nanopi.lua, puis redémarre la MPC"','"Relance INSTALLER-SCRIPT-MPC, puis redémarre la MPC"')
# page sans liaison
r('"Installer le script NanoPi":"Bluetooth de la MPC :"','"Lancer INSTALLER-SCRIPT-MPC sur le PC, puis redémarrer la MPC":absent?ble_msg:"Bluetooth de la MPC : choisir"')
r('"et activer les scripts non vérifiés":"choisir NanoPi MIDI"','"et activer les scripts non vérifiés":absent?"Détails : toucher la case en haut à droite":tel_nom')
r('choisir NanoPi','choisir NanoPi',0)
# encodeurs a l'ecran : le poussoir se touche
r('A_CVUE,A_CLIP};','A_CVUE,A_CLIP,A_EP};')
r('    zone(x,y,cw,ch,A_EK,i);}\n}\nstatic void draw_choix_vues','    zone(x,y,cw,ch-46,A_EK,i);zone(x,y+ch-46,cw,46,A_EP,i);}\n}\nstatic void draw_choix_vues')
r('boite(x+8,y+ch-34,cw-16,26,1,eon[i]?c:mel(c,16),mel(c,55));','boite(x+8,y+ch-42,cw-16,34,1,eon[i]?c:mel(c,16),mel(c,55));')
r('ctext(&FT,x+cw/2,y+ch-20,eb[i].nom','ctext(&FT,x+cw/2,y+ch-24,eb[i].nom')
r('int g=8,cw=(W-2*M-3*g)/4,y0=BAR+8,ch=(H-12-y0-g)/2;char b[24];','int g=8,cw=(W-2*M-3*g)/4,y0=BAR+8,ch=(H-12-y0-g)/2;char b[24];enc_n=8;')
r('style?44:38,eroue[i],k)','style?40:36,eroue[i],k)');r('y+ch/2-(style?14:9),style?43:36,evv[i],k)','y+ch/2-(style?14:9),style?39:34,evv[i],k)')
r('ctext(&FS,x+cw-26,y+ch-52,b,k,0)','ctext(&FS,x+cw-28,y+ch-60,b,k,0)')
r('  case A_XY:if(xon)','  case A_EP:if(eb[i].mode)eon[i]=!eon[i];else if(eon[i])break;else eon[i]=1;envoi_bouton(&eb[i],eon[i]);break;\n  case A_XY:if(xon)')
r('  if(t==A_XY){xon=0;','  if(t==A_EP&&!eb[i].mode&&eon[i]&&!appuye(A_EP,i)){eon[i]=0;envoi_bouton(&eb[i],0);}\n  if(t==A_XY){xon=0;')
# confort : ce qui a un sens sur un telephone
r('for(int i=0;i<3;i++){int y=BAR+14+i*122,','for(int i=0;i<1;i++){int y=BAR+14+i*122,')
r('"La lumière baisse quand on ne touche plus à rien."','"L\'écran s\'assombrit quand on ne touche plus à rien."')
# ecran de la MPC
bloc('  if(__atomic_load_n(&rs_ok,__ATOMIC_ACQUIRE)&&W>=800&&H>=480){','  else{char a[80],b[80];','''  if(__atomic_load_n(&rs_ok,__ATOMIC_ACQUIRE)){rs_cadre();image(&rs_img[0][0],rs_iw,rs_ih,RSMX,DV(rs_x0),DV(rs_y0),DV(rs_aw),DV(rs_ah));zone(rs_x0,rs_y0,rs_aw,rs_ah,A_RS,0);}
''')
r('for(int i=-7;i<=7;i++)for(int k=0;k<3;k++){int y=H/2+i;px[y*W+RSX/2-2+i+k]=ACC;px[y*W+RSX/2-2-i+k]=ACC;}','trait(RSX/2-7,H/2-7,RSX/2+7,H/2+7,3,ACC);trait(RSX/2-7,H/2+7,RSX/2+7,H/2-7,3,ACC);')
r('static void rs_ouvrir(void){eg_montre();','static void rs_ouvrir(void){')
# accueil
bloc('static void accueil(int ms){','static void accueil_tick','''static void accueil(int ms){int a,b,k;uint8_t*j=stbi_load_from_memory(logo_jpg,sizeof logo_jpg,&a,&b,&k,4);if(!j)return;
  u32*q=(u32*)j;for(int i=0;i<a*b;i++){u32 c=q[i];q[i]=(c&255)<<16|(c&0xff00)|(c>>16&255);}
  rect(0,0,W+2,H,0);int w=a*DH/b;image(q,a,b,a,(DW-w)/2,0,w,DH);
  if((acc_px=malloc((size_t)DW*DH*4))){memcpy(acc_px,px,(size_t)DW*DH*4);acc_fin=now()+ms;if(!acc_fin)acc_fin=1;}
  stbi_image_free(j);dirty=1;}
''')
r('memcpy(px,acc_px,(size_t)W*H*4);nhz=0;return;','memcpy(px,acc_px,(size_t)DW*DH*4);nhz=0;return;')
r('BAR=plmx()?0:56;rect(0,0,W,H,BG)','BAR=plmx()?0:56;rect(0,0,W+2,H,BG)');r('static void draw_barre(void){\n  rect(0,0,W,BAR,PAN);','static void draw_barre(void){\n  rect(0,0,W+2,BAR,PAN);')
r('  rect(0,0,W,H,BG);char b[4]={0};','  rect(0,0,W+2,H,BG);char b[4]={0};');r('  rect(0,0,W,H,0);\n  if(__atomic','  rect(0,0,W+2,H,0);\n  if(__atomic')
# script : silence quand l'application n'est pas a l'ecran
r('int ici=!abonne?-1:rs_on?P_QL','int ici=!abonne||dehors?-1:rs_on?P_QL')
r('sv_[8];\n  char l[160]','sv_[8];\n  char l[200]')
bloc('  char l[200],ip[40];int y=BAR+6;ip_get','static void map(int rx,int ry,int*x,int*y){\n','''  char l[200],ip[40];int y=BAR+12,x0=112,g=8,w=(W-M-x0-2*g)/3;ip_get(ip,sizeof ip);
  text(&FM,M,y+8,"Liaison",TXT);ctext(&FS,0,0,"",TXT,0);text(&FS,x0+12,y,ble_msg,absent?0xf0605a:abonne?OKC:TXT);
  snprintf(l,sizeof l,"Script MPC : %s     Coupures : %d",!sc_vit()?"non vu":scv?(snprintf(sv_,8,"%d.%d",scv/10,scv%10),sv_):"OK",coupures);
  if(tenvoi)snprintf(l+strlen(l),40,"     Envoi : %d ms",tenvoi);text(&FS,x0+12,y+24,l,MUT);y+=58;
  text(&FM,M,y+10,"BT",TXT);bouton(x0,y,w,46,"RELANCER",0,ACC,A_TEL,1);bouton(x0+w+g,y,w,46,"LIEN RAPIDE",rapide,ACC,A_TEL,2);
  {char u[90];snprintf(u,sizeof u,"%s",*lien_d?lien_d:"Rester sur cette page pendant|que la MPC cherche");char*q=strchr(u,'|');if(q)*q++=0;text(&FT,x0+2*(w+g)+4,y+5,u,*lien_d?TXT:MUT);if(q)text(&FT,x0+2*(w+g)+4,y+24,q,*lien_d?TXT:MUT);}y+=54;
  text(&FM,M,y+10,"MPC",TXT);bouton(x0,y,w,46,"ÉCRAN DE LA MPC",0,ACC,A_RSO,0);bouton(x0+w+g,y,w,46,rs_ip,0,ACC,A_RSK,2);
  bouton(x0+2*(w+g),y,w,46,*rs_mdp?"MOT DE PASSE : OK":"MOT DE PASSE",0,ACC,A_RSK,3);y+=54;
  text(&FM,M,y+10,"Réglages",TXT);bouton(x0+w+g,y,w,46,"OPTIONS",0,ACC,A_OPT,0);bouton(x0+2*(w+g),y,w,46,"MISE À JOUR",0,ACC,A_TEL,3);y+=56;
  snprintf(l,sizeof l,"Application 1.9 (NanoPi v57)     Wi-Fi : %s     Verrouiller : doigt 2 s sur « Connecté »",ip);text(&FT,M,y,l,MUT);y+=24;
  int n=(H-6-y)/18;if(n>NJ)n=NJ;for(int i=0;i<n;i++)text(&FT,M,y+i*18,jrn[NJ-n+i],MUT);
}
''')
r('A_CLIP,A_EP};','A_CLIP,A_EP,A_TEL};');r('  case A_WIFI:','  case A_TEL:agir(i);break;\n  case A_WIFI:')
r('static void modif(void){','static void agir(int a);\nstatic void modif(void){')
# affichage et demarrage
bloc('static u32 pk(u32 c){','static void map(int rx,int ry,int*x,int*y);','')
bloc('#define ACC_PID','static void onsig','')
r("fprintf(o,\"P6 %d %d 255\\n\",W,H);\n      for(int i=0;i<W*H;i++)","fprintf(o,\"P6 %d %d 255\\n\",DW,DH);\n      for(int i=0;i<DW*DH;i++)")
r('else if(sscanf(l,"i %d",&a)==1)rs_dispo=a;','else if(l[0]==\'!\')commande(l+1);\n    else if(sscanf(l,"i %d",&a)==1)rs_dispo=a;')
i=s.index('int main(int c,char**v){');s=s[:i]
r('/* ------------------------------------------------ essai sans materiel : --demo */','static void onsig(int s);\n#include "android.h"\n/* ---- essai sans materiel : --demo */')
s+='''int main(int c,char**v){
  int tel=c>1&&!strcmp(v[1],"--android");demo=!tel;const char*conf=c>1?v[c-1]:"demo.conf";
  int neuf=access(conf,R_OK);config(conf);if(neuf){canal=2;theme=7;style=icones=1;}   /* premier lancement */
  enc_n=8;wifi_on=1;enc_vit=1;enc_fin=0;lum=100;for(int i=0;i<8;i++)en[i].e=3;page=derniere[0]=tord[0];secv=0;derniere[1]=tord[5];page_av=page;q_clear();BAR=56;M=12;
  rs_ev=eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);enc_ev=eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);
  {pthread_t h;pthread_attr_t at;pthread_attr_init(&at);pthread_attr_setstacksize(&at,1<<20);if(pthread_create(&h,&at,rs_fil,0))fprintf(stderr,"ecran mpc : fil impossible\\n");pthread_attr_destroy(&at);}
  if(tel)return android_main(c,v);
  int w=2340,h=1080;if(getenv("TAILLE"))sscanf(getenv("TAILLE"),"%dx%d",&w,&h);taille(w,h);if(getenv("ACCUEIL"))accueil(1500);
  absent=0;abonne=1;draw();demo_run();return 0;
}
'''
# ---------------- page CAPTEURS (rubrique MIDI) : xyc[3..6]
r('P_EN,P_OP,P_INFO,P_L1};','P_EN,P_CA,P_OP,P_INFO,P_L1};');r('"XY","ENCODEURS","OPTIONS"','"XY","ENCODEURS","CAPTEURS","OPTIONS"')
r('static int ong_n(void){return secv?4:5;}','static int ong_n(void){return secv==2?4:5;}')
r('xyc[3],ek[NE],eb[NE];','xyc[9],ek[NE],eb[NE];static int ca_inv,ca_amp=45,ca_min[6],ca_max[6]={127,127,127,127,127,127},ca_cb[6];')
r('static const char*xn[3]={"X","Y","Contact"};','static const char*xn[9]={"X","Y","Contact","Avant / arrière","Gauche / droite","Volant","Main lumière","Main proche","Secousse"};')
r('for(int i=0;i<3;i++){xyc[i]=(Ctl){28+i,1,0,0,0,""};','ca_inv=0;ca_amp=45;for(int i=0;i<6;i++){ca_min[i]=ca_cb[i]=0;ca_max[i]=127;}for(int i=0;i<9;i++){xyc[i]=(Ctl){i<3?28+i:82+i,1,0,i<3?0:(int[]){9,5,6,3,7,1}[i-3],0,""};')
r('else if(!strcmp(k,"xy_contact"))setctl(&xyc[2],v);','else if(!strcmp(k,"xy_contact"))setctl(&xyc[2],v);\n    else if(sscanf(k,"capteur%d",&n)==1&&n>=1&&n<=6)setctl(&xyc[n+2],v);\n    else if(sscanf(k,"reglage_capteur%d",&n)==1&&n>=1&&n<=6){int a,b,c;if(sscanf(v,"%d ,%d ,%d",&a,&b,&c)==3){ca_min[n-1]=clampi(a,0,127);ca_max[n-1]=clampi(b,0,127);ca_cb[n-1]=clampi(c,0,2);}}else if(!strcmp(k,"capteurs_inverses"))ca_inv=atoi(v)&31;else if(!strcmp(k,"capteurs_amplitude"))ca_amp=clampi(atoi(v),15,90);')
r('for(int i=0;i<3;i++)xyc[i].type=1;','for(int i=0;i<8;i++)xyc[i].type=1;')
r("  for(int i=5;i<9;i++)if(tord[i]==9){for(;i<9;i++)tord[i]=tord[i+1];tord[9]=9;}       /* OPTIONS n'est plus un onglet */\n",'')
r('wctl(f,"xy_contact",&xyc[2]);','wctl(f,"xy_contact",&xyc[2]);for(int i=0;i<6;i++){snprintf(k,20,"capteur%d",i+1);wctl(f,k,&xyc[3+i]);fprintf(f,"reglage_capteur%d = %d, %d, %d\\n",i+1,ca_min[i],ca_max[i],ca_cb[i]);}fprintf(f,"capteurs_inverses = %d\\ncapteurs_amplitude = %d\\n",ca_inv,ca_amp);')
r('&xyc[op_i%3]','&xyc[op_i%9]');r('op_cat==1?8:3;if(op_i>=n)','op_cat==1?8:9;if(op_i>=n)');r('k=n==3?3:8,w=(ww','k=8,w=(ww')
r('"BOUTONS","SLIDERS","XY","GÉNÉRAL"','"BOUTONS","SLIDERS","XY / CAPT.","GÉNÉRAL"')
r('ctext(&FT,x+w/2,y+19,c->nom,i==op_i','ctext(textw(&FT,c->nom)>w-8?&FP:&FT,x+w/2,y+19,c->nom,i==op_i')
r('A_EP,A_TEL};','A_EP,A_TEL,A_CON,A_CTI,A_CIN,A_CAL,A_CAM,A_CSE,A_CFI};')
r('/* ------------------------------------------------ options */\nenum','#include "capteurs.h"\n/* ------------------------------------------------ options */\nenum')
r('case P_XY:draw_xy();break;','case P_XY:draw_xy();break;case P_CA:draw_capteurs();break;')
r('  case A_TEL:','  case A_CON:ca_on^=1<<i;break;\n  case A_CTI:ca_tient|=1<<i;break;\n  case A_CIN:ca_inv^=1<<i;modif();break;\n  case A_CAL:ca_centrer();break;\n  case A_CSE:ca_seul=i;ca_st=now();if(i<5)ca_env[i]=-1;break;\n  case A_CFI:ca_fige=!ca_fige;break;\n  case A_CAM:ca_amp=i;modif();break;\n  case A_TEL:')
r('  if(t==A_XY){xon=0;','  if(t==A_CTI&&!appuye(A_CTI,i))ca_tient&=~(1<<i);\n  if(t==A_XY){xon=0;')
r('if(evr>=0&&sect(evr)==k)cadenas(','if(k==1&&ca_on)rect(k*SW+6,BAR-7,SW-12,4,ca_fige?0x2fb8ff:OKC);    /* un capteur envoie */\n    if(evr>=0&&sect(evr)==k)cadenas(')
# reglages d'un capteur : courbe, mini, maxi ; la secousse se regle comme un bouton
r('static int op_bouton(void){return op_cat==0||','static int op_bouton(void){return op_cat==0||(op_cat==2&&op_i==8)||')
r('enum{V_NUM,V_CAN,V_GCAN,V_VEL,V_ENC};','enum{V_NUM,V_CAN,V_GCAN,V_VEL,V_ENC,V_MIN,V_MAX};')
r('  case V_VEL:velocite=','  case V_MIN:ca_min[op_i-3]=clampi(ca_min[op_i-3]+d,0,127);break;\n  case V_MAX:ca_max[op_i-3]=clampi(ca_max[op_i-3]+d,0,127);break;\n  case V_VEL:velocite=')
r('O_FIN=64};','O_FIN=64,O_CB=70};');r('  if(a>=O_FIN)enc_fin=','  if(a>=O_CB)ca_cb[op_i-3]=a-O_CB;else if(a>=O_FIN)enc_fin=')
r('  int pb=op_bouton();\n','  int pb=op_bouton(),ca=op_cat==2&&op_i>2&&op_i<8;\n  if(ca){static const char*cn[3]={"DROITE","DOUCE","VIVE"};text(&FT,x0,y+16,"Courbe",MUT);int w=(m-70-12)/3;for(int k=0;k<3;k++)bouton(x0+70+k*(w+6),y,w,48,cn[k],ca_cb[op_i-3]==k,ACC,A_OSET,O_CB+k);}\n')
r('  text(&FT,x0,y+16,"Couleur",MUT);int w=(ww-70-11*6)/12;','  if(ca){text(&FT,x0,y+16,"Mini",MUT);snprintf(b,sizeof b,"%d",ca_min[op_i-3]);moinsplus(x0+70,y,m-70,b,V_MIN);text(&FT,x2,y+16,"Maxi",MUT);snprintf(b,sizeof b,"%d",ca_max[op_i-3]);moinsplus(x2+60,y,m-60,b,V_MAX);y+=d;}\n  text(&FT,x0,y+16,"Couleur",MUT);int w=(ww-70-11*6)/12;')
r('if(tenvoi)snprintf(l+strlen(l),40,"     Envoi : %d ms",tenvoi);','if(tenvoi)snprintf(l+strlen(l),40,"     Envoi : %d ms",tenvoi);')
r('static char jrn[NJ][120];','static char jrn[NJ][120],lien_d[90];')
# ---------------- 1.3 : plus de vue 2 x 4, mixeur 16 sur une ligne, fleches appui court = 1, appui garde = une page
bloc('static void draw_mixer16(int nc){','static void draw_mixer(void){','#include "mixer16.h"\n')
i=s.index('#define FH16');j=s.index('\n',i);s=s[:i]+'#define MY16 (plmx()?42:BAR+8)\n#define FH16 (H-BAS-MY16-34-164)'+s[j:]
r('if(mvue24||mvue16)draw_mixer16(mvue24?4:8);else{','if(mvue16)draw_mixer16();else{')
r('gd=mvue16||mvue24,','gd=mvue16,');r('(mvue16||mvue24?FH16:FH)','(mvue16?FH16:FH)')
r('  static const char*vm[3]={"2 x 4","8","16"};\n','')
i=s.index('  for(int k=0;k<3;k++)bouton(X8(618)');j=s.index('\n',i);s=s[:i]+'  choix816(X8(668),y,h,mvue16,A_MVUE);'+s[j:]
r('case A_MVUE:mvue24=!i;mvue16=i==2;','case A_MVUE:mvue16=i;')
r('{mvue16=atoi(v)==16;mvue24=atoi(v)==24;}','mvue16=atoi(v)==16;')
r('{mvue24=a==O_MV;mvue16=a==O_MV+2;}','mvue16=a==O_MV+1;')
r('for(int i=0;i<4;i++)if(i!=2)for(int k=0;k<2;k++)bouton(x0+300','for(int i=0;i<4;i++)for(int k=0;k<2;k++)bouton(x0+300')
i=s.index('    for(int k=0,w3=(ww-320)/3;');j=s.index('\n',i);s=s[:i]+s[j+1:]
r('static int gpis,gsce,gsel=127;','static int gcol,gsce,gsel=127;');r('{gpis=p[1];gsce=p[2];','{gcol=n>7?p[7]:p[1]*GC;gsce=p[2];')
s=s.replace('gpis*GC','gcol')
r('A_CSE,A_CFI};','A_CSE,A_CFI,A_NAV};')
r('static void fleche(int x,int y,int w,int h,int d,int a,int arg){','static void remplit(int x,int y,int w,int h,int arg);\nstatic void fleche(int x,int y,int w,int h,int d,int a,int arg){')
r('bouton(x,y,w,h,0,0,ACC,a,arg);tri(','bouton(x,y,w,h,0,0,ACC,a,arg);if(a==A_NAV)remplit(x,y,w,h,arg);tri(')
r('#define CMD(cc,v) A_CC,','#define NAVT 450                                               /* ms : au-dela, une page entiere */\nstatic void remplit(int x,int y,int w,int h,int arg){for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_NAV&&tc[i].arg==arg){int d=now()-tc[i].t0;if(d>100)rect(x+4,y+h-8,clampi(d*(w-8)/NAVT,0,w-8),4,ACC);}}\n#define CMD(cc,v) A_CC,')
for q in(60,61):r('CMD(%d,127)'%q,'A_NAV,%d'%q,2)
for q in(62,63):r('CMD(%d,127)'%q,'A_NAV,%d'%q)
r('  if(t==A_CTI&&!appuye','  if(t==A_NAV&&!tc[id].bouge){sccc(i,1);if(scv&&scv<36&&page==P_CL){clmsg=1;clt=now();}}\n  if(t==A_CTI&&!appuye')
r('  if(eg_t&&(int)(t-eg_t)>3500)','  for(int i=0;i<NT;i++)if(tc[i].on&&tc[i].t==A_NAV&&!tc[i].bouge){dirty=1;if(t-tc[i].t0>=NAVT){tc[i].bouge=1;sccc(tc[i].arg,127);}}\n  if(eg_t&&(int)(t-eg_t)>3500)')
s=s.replace('il faut la 3.5','il faut la 3.6')
# ---------------- 1.5 : commandes autour de l'ecran de la MPC
r('static void draw_ecran(void){','#include "commandes.h"\nstatic void draw_ecran(void){')
r('zone(rs_x0,rs_y0,rs_aw,rs_ah,A_RS,0);}\n','zone(rs_x0,rs_y0,rs_aw,rs_ah,A_RS,0);draw_commandes();return;}\n')
r('static void rs_ouvrir(void){','static void rs_ouvrir(void){rs_etat=0;')
r('  if(t==7&&n>=9){','  if(t==7&&n>=9){if(rs_on)rs_etat=1;')
r('  if(n<1)return;sc_t=now();sc_ok=1;if(page<P_SL)dirty=1;','  if(n<1)return;sc_t=now();sc_ok=1;if(page<P_SL||rs_on)dirty=1;')
r('  if(page==P_LE)return trec==1||tover==1;','  if(rs_on)return trec==1;if(page==P_LE)return trec==1||tover==1;')
# ---------------- 1.6 : MUTE, SOLO, REC superposes dans les deux vues du mixeur
r('#define FH (H-BAS-88-FY0)','#define FH (H-BAS-164-FY0)')
i=s.index('    int tx=x+4;static const char*let[3]');j=s.index('    valeur_mixer(b,sizeof b,c);',i);s=s[:i]+s[j:]
i=s.index('    int on=maction<3?');j=s.index('    if(se)choisie(x,BAR+8',i);s=s[:i]+'    msr(x,H-BAS-138,w,c);\n'+s[j:]
r('gd=mvue16,','gd=1,')
i=s.index('  if(!gd){bouton(x2,y,fw-2');j=s.index('\n',i)+1;s=s[:i]+s[j:]
# ---------------- 1.7 : manuel (repris de la NanoPi v59), a cote d'OPTIONS
r('A_EP,A_TEL,','A_EP,A_TEL,A_MAN,A_MANC,A_MANP,')
r('static void draw_options(void){','static int man_on,man_c,man_p;                                /* manuel : ouvert, chapitre, page */\n#include "manuel.h"\nstatic void draw_options(void){\n  if(man_on){draw_manuel();return;}')
r('case A_OPT:aller(P_OP);break;','case A_OPT:man_on=0;aller(P_OP);break;\n  case A_MAN:man_on=1;man_p=0;aller(P_OP);break;\n  case A_MANC:man_c=i;man_p=0;break;\n  case A_MANP:man_p+=i;break;')
r('text(&FM,M,y+10,"Réglages",TXT);','text(&FM,M,y+10,"Aide",TXT);bouton(x0,y,w,46,"MANUEL",0,ACC,A_MAN,0);')
# ---------------- 1.8 : francais ou anglais
r('static int usb,libre=1,','static int langue;static int usb,libre=1,')
r('static void nom2(int cx,int y,const char*n,u32 c,int w){','static void nom2_(int cx,int y,const char*n,u32 c,int w){')
r('static int csel=-1;','static void nom2(int cx,int y,const char*n,u32 c,int w){lg_brut++;nom2_(cx,y,n,c,w);lg_brut--;}      /* un nom de piste ne se traduit pas */\nstatic int csel=-1;')
r('  int neuf=access(conf,R_OK);config(conf);','  int neuf=access(conf,R_OK);{const char*e=getenv("LANGUE_TEL");langue=e&&!strcmp(e,"en");}\n  lg_noms(cnom,sizeof cnom);lg_noms(qn,sizeof qn);lg_noms(qv,sizeof qv);lg_noms(tnom,sizeof tnom);lg_noms(tpre,sizeof tpre);lg_noms(pr_nom,sizeof pr_nom);lg_noms(pl_nom,sizeof pl_nom);\n  config(conf);')
r('A_MAN,A_MANC,A_MANP,','A_MAN,A_MANC,A_MANP,A_LG,')
r('  case A_MANP:man_p+=i;break;','  case A_MANP:man_p+=i;break;\n  case A_LG:if(langue!=i){langue=i;modif();agir(10+i);}break;')
r('"mpc_adresse = %s\\nmpc_mot_de_passe = %s\\n",rs_ip,rs_mdp);','"mpc_adresse = %s\\nmpc_mot_de_passe = %s\\nlangue = %d\\n",rs_ip,rs_mdp,langue);')
r('    else if(!strcmp(k,"mpc_adresse"))','    else if(!strcmp(k,"langue"))langue=atoi(v)==1;\n    else if(!strcmp(k,"mpc_adresse"))')
r('text(&FS,x0+12,y,ble_msg,','text(textw(&FS,ble_msg)>2*w+g-20?textw(&FT,ble_msg)>2*w+g-20?&FP:&FT:&FS,x0+12,y,ble_msg,')
r('text(&FS,x0+12,y+24,l,MUT);y+=58;','text(&FS,x0+12,y+24,l,MUT);{int lw=(w-g)/2;for(int i=0;i<2;i++)bouton(x0+2*(w+g)+i*(lw+g),y-4,lw,46,i?"ENGLISH":"FRANÇAIS",langue==i,ACC,A_LG,i);}y+=58;')
# ---------------- 1.9 : icones COULEUR et choix direct du mode Q-Link
r('else if(!strcmp(k,"icones"))icones=atoi(v)==1;','else if(!strcmp(k,"icones"))icones=clampi(atoi(v),0,2);')
r('static const u8 fam[24]={0,1,1,1,1,1,2,3,3,2,4,3,5,5,2,2,4,0,2,2,5,5,1,4};','static const u8 fam[30]={0,1,1,1,1,1,2,3,3,2,4,3,5,5,2,2,4,0,2,2,5,5,1,4, 2,0,1,3,4,5};   /* 24 a 29 : modes Q-Link */')
r('float e=S*1.7f>2?S*1.7f:2;','float e=S*1.7f>2?S*1.7f:2;\n  if(icones==2){static const u32 vif[6]={0xffc02e,0xff8a4a,0x55b4ff,0x3fdcab,0xc09cff,0xff7585};B=vif[fam[n]];T=0x16181c;A=0xffffff;e*=1.15f;}      /* COULEUR : carre vif, dessin sombre */')
r('  case 23:{static const float h[5]={20,15,9,5,11};',"""  case 24:P(T,8,4,24,14);P(B,10,6,20,10);P(A,12,8,9,6);L(T,20,18,20,22);L(T,14,22.5f,26,22.5f);break;
  case 25:case 26:P(T,8,4.5f,10,6);P(T,8,7,24,15);{char b[2]={n==25?'1':'2',0};ctext(S*13>26?&FM:&FS,(int)PX(20),(int)PY(14.6f),b,icones==2?A:B,0);}break;
  case 27:P(A,6,5,6,16);P(T,14,5,11,4.4f);P(T,20,10.8f,14,4.4f);P(T,14,16.6f,8,4.4f);break;
  case 28:for(i=0;i<3;i++)P(i==1?A:T,7+i*9,4.5f,7.5f,7.5f);for(i=0;i<3;i++)P(T,7+i*9,14,7.5f,7.5f);L(B,18,6.2f,18,10.2f);L(B,18,6.2f,21.4f,8.2f);L(B,18,10.2f,21.4f,8.2f);break;
  case 29:P(T,6,6,13,13);C(T,27,12.5f,6);L(A,27,12.5f,30.5f,8.5f);break;
  case 23:{static const float h[5]={20,15,9,5,11};""")
r('wb=(ww-2*62-3*g)/4;','wb=(ww-2*62-4*g)/5;');r('static const char*sn[4]={"CLASSIQUE","RELIEF","DESSINS","SYMBOLES"};','static const char*sn[5]={"CLASSIQUE","RELIEF","DESSINS","SYMBOLES","COULEUR"};')
r('for(int k=0;k<4;k++){int x=x0+(k>1)*(62+2*wb+2*g)+62+(k&1)*(wb+g)-(k>1)*0;if(!(k&1))','for(int k=0;k<5;k++){int x=x0+62+k*(wb+g)+(k>1)*62;if(k==0||k==2)')
r('    bouton(x,BAR+8,wb,38,sn[k],','    bouton(x,BAR+8,wb,38,sn[k],',1)
r('k>1?icones==(k&1):style==(k&1)','k>1?icones==k-2:style==k')
r('case A_STYLE:if(i>1)icones=i&1;else style=i;','case A_STYLE:if(i>1)icones=i-2;else style=i;')
# mode Q-Link : la MPC bute aux deux bouts de cette liste (0 Screen a 5 Pad Param) : retour au debut, puis le bon nombre de pas
r('static void draw_qlink(void){\n','static void icone2(int n,int X,int Y,float S);\nstatic int qm_on,qm_v=-1,qm_bas,qm_haut;static u32 qm_t;               /* panneau ouvert, mode demande, pas restants */\nstatic const char*const qm_n[6]={"ÉCRAN","PROJET 1","PROJET 2","PISTE","SCÈNE PADS","PARAM. PAD"};\nstatic void draw_modes(void){int g=10,cw=(W-2*M-2*g)/3,y0=BAR+8,ch=(H-50-34-y0-g)/2,S=clampi((ch-50)*10/26,10,60);if(S*40/10>cw-24)S=(cw-24)*10/40;\n  for(int i=0;i<6;i++){int x=M+i%3*(cw+g),y=y0+i/3*(ch+g),on=qm_v==i&&(qm_bas||qm_haut),ap=on||appuye(A_QMV,i);boite(x,y,cw,ch,ap?3:2,ap?mel(ACC,28):PAN,ap?ACC:LIN);\n    icone2(24+i,x+cw/2-S*2,y+(ch-34-S*26/10)/2+2,S/10.f);ctext(&FM,x+cw/2,y+ch-22,qm_n[i],TXT,cw-10);zone(x,y,cw,ch,A_QMV,i);}\n  ctext(&FT,W/2,H-66,"Volume, pan et sends : page MIXER, touche FADER",MUT,W-20);}\nstatic void draw_qlink(void){\n')
r('  if(qvue8)draw_qlink8();else{','  if(qm_on)draw_modes();else if(qvue8)draw_qlink8();else{')
i=s.index('  for(int k=0;k<2;k++){fleche(M+X8(276)+k*X8(102)');j=s.index('  bouton(M+X8(428),y,X8(86),h,"PLUGIN"',i);s=s[:i]+'  bouton(M+X8(276),y,X8(144),h,qm_on?"RETOUR":"MODE Q-LINK",qm_on,ACC,A_QMP,0);\n'+s[j:]
r('A_MAN,A_MANC,A_MANP,A_LG,','A_MAN,A_MANC,A_MANP,A_LG,A_QMP,A_QMV,')
r('  case A_LG:','  case A_QMP:qm_on=!qm_on;break;\n  case A_QMV:qm_v=i;qm_bas=7;qm_haut=i;qm_t=now();break;\n  case A_LG:')
r('  if(eg_t&&(int)(t-eg_t)>3500)','  if(page!=P_QL||!abonne)qm_on=qm_bas=qm_haut=0;\n  if((qm_bas||qm_haut)&&(int)(t-qm_t)>=0){if(qm_bas){qmode(0);qm_t=t+(--qm_bas?25:90);}else{qmode(1);qm_t=t+50;qm_haut--;}if(!qm_bas&&!qm_haut){qm_on=0;dirty=1;}}\n  if(eg_t&&(int)(t-eg_t)>3500)')
open('moteur.c','w').write(s)
e=open('ecran.h').read()
def q(a,b,n=1):
    global e
    assert e.count(a)==n,(e.count(a),a[:80]);e=e.replace(a,b)
q('static uint32_t rs_img[480][800];','#define RSMX 1920\n#define RSMY 1200\nstatic uint32_t rs_img[RSMY][RSMX];static int rs_x0,rs_y0,rs_aw,rs_ah;static void rs_cadre(void);   /* image, puis sa place en points de l\'interface */\n')
q('int x=(X-RSX)*w/rs_iw,y=Y*h/rs_ih;','rs_cadre();int x=(X-rs_x0)*w/rs_aw,y=(Y-rs_y0)*h/rs_ah;')
q('cx[800],cy[480]','cx[RSMX],cy[RSMY]')
q('int iw=800-RSX,ih=iw*h/w;if(ih>480){ih=480;iw=ih*w/h;}','int iw=w,ih=h;if(iw>RSMX){iw=RSMX;ih=iw*h/w;}if(ih>RSMY){ih=RSMY;iw=ih*w/h;}')
q('  struct ifreq q;memset(&q,0,sizeof q);strcpy(q.ifr_name,"wlan0");int f=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(f<0)return 0;int k=ioctl(f,SIOCGIFADDR,&q);close(f);return k>=0;','  return !dehors;')
q('static int wifi_on;','static int wifi_on,dehors;')
open('ecran_tel.h','w').write(e)
m=open('moteur.c').read()
m=m.replace('static int usb,libre=1,rapide,tenvoi,dehors;','static int usb,libre=1,rapide,tenvoi;')
m=m.replace('#include "dessin.h"\n','#include "dessin.h"\nstatic void rs_cadre(void){int w=W-200,h=H,a=rs_iw>0?rs_iw:16,b=rs_ih>0?rs_ih:10;rs_aw=w;rs_ah=w*b/a;if(rs_ah>h){rs_ah=h;rs_aw=h*a/b;}rs_x0=(W-rs_aw)/2;rs_y0=(h-rs_ah)/2;}\n',1)
open('moteur.c','w').write(m)
