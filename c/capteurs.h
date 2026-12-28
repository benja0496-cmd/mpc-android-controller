/* Capteurs du telephone : 0 avant/arriere, 1 gauche/droite, 2 volant, 3 main devant le capteur de lumiere,
 * 4 capteur de proximite (souvent tout ou rien, la valeur glisse alors en une demi-seconde), 5 secousse (declencheur).
 * N'envoie que si le capteur est ACTIF, ou tant qu'on TIENT son bouton. SEUL : lui seul pendant 2 s, pour MIDI Learn. */
#define NCA 6
static int ca_on,ca_tient,ca_v[NCA]={64,64,64},ca_abs,ca_vu,ca_env[NCA]={-1,-1,-1,-1,-1,-1};      /* ca_abs : capteurs absents (bits) */
static float ca_q[4]={1,0,0,0},ca_z[4]={1,0,0,0},ca_a[3],ca_f[NCA]={64,64,64},ca_lx,ca_lref,ca_dist=-1,ca_dmax=5;static int ca_cont;
static int ca_fige,ca_seul=-1,ca_bas,ca_bon;static u32 ca_st,ca_ht;     /* fige ; seul, depuis ; secousse : appuye, bascule, heure */
static int ca_actif(void){return dehors||(ca_fige&&ca_seul<0)?0:ca_seul>=0?1<<ca_seul:ca_on|ca_tient;}
static int ca_veut(void){if(dehors)return 0;if(page==P_CA)return 63;return ca_actif();}
static void ca_centrer(void){memcpy(ca_z,ca_q,sizeof ca_z);ca_a[0]=ca_a[1]=ca_a[2]=0;ca_lref=ca_lx;dirty=1;}
static int ca_sort(int i){                                     /* courbe, puis mini et maxi */
  float x=ca_v[i]/127.f;if(ca_cb[i]==1)x=x*x;else if(ca_cb[i]==2)x=1-(1-x)*(1-x);
  return clampi((int)(ca_min[i]+x*(ca_max[i]-ca_min[i])+.5f),0,127);}
static void ca_pose(int i,float c){                            /* lissage, puis seuil : pas de tremblement entre deux valeurs */
  if(ca_fige&&ca_seul!=i)return;
  if(ca_inv>>i&1)c=127-c;if(i==4){float p=c-ca_f[4],m=ca_cont?10:2.6f;ca_f[4]+=p>m?m:p<-m?-m:p;}else ca_f[i]+=(c-ca_f[i])*(i==3?.12f:.45f);float d=ca_f[i]-ca_v[i];
  if(fabsf(d)>.75f||(c<=.5f&&ca_f[i]<.6f)||(c>=126.5f&&ca_f[i]>126.4f)){int v=clampi((int)(ca_f[i]+.5f),0,127);if(v!=ca_v[i]){ca_v[i]=v;if(page==P_CA)dirty=1;}}
}
static void ca_envoi(void){int a=ca_actif();
  for(int i=0;i<5;i++){if(!(a>>i&1)){ca_env[i]=-1;continue;}
    int v=ca_sort(i);if(v!=ca_env[i]&&abonne){ca_env[i]=v;ccq(chan(&xyc[3+i]),xyc[3+i].num,v);}}
}
static void ca_gyro(float w,float x,float y,float z,int rot){  /* orientation (quaternion), rot : sens de l'ecran, 1 ou 3 en paysage */
  float*c=ca_z;ca_q[0]=w;ca_q[1]=x;ca_q[2]=y;ca_q[3]=z;if(!(ca_vu&1)){ca_vu|=1;memcpy(ca_z,ca_q,sizeof ca_z);}
  float W_=c[0]*w+c[1]*x+c[2]*y+c[3]*z,X=c[0]*x-c[1]*w-c[2]*z+c[3]*y,Y=c[0]*y+c[1]*z-c[2]*w-c[3]*x,Z=c[0]*z-c[1]*y+c[2]*x-c[3]*w;   /* par rapport a la position calibree */
  float vx=2*(X*Z-W_*Y),vy=2*(Y*Z+W_*X),vz=1-2*(X*X+Y*Y),tx=atan2f(vy,vz)*57.29578f,ty=atan2f(-vx,vz)*57.29578f,s=rot==3?-1:1;
  float tz=-2*atan2f(Z,W_)*57.29578f;if(tz>180)tz-=360;if(tz<-180)tz+=360;
  float n[3]={ty*s,tx*s,tz};if(rot==0||rot==2){n[0]=rot?tx:-tx;n[1]=rot?-ty:ty;}
  for(int i=0;i<3;i++){ca_a[i]=n[i];float k=63.5f+n[i]*63.5f/ca_amp;ca_pose(i,k<0?0:k>127?127:k);}
  ca_envoi();
}
static void ca_lux(float l){ca_lx=l;if(!(ca_vu&2)){ca_vu|=2;ca_lref=l;}}
static void ca_prox(float d,float m){ca_dmax=m>0?m:5;if(d>ca_dmax)d=ca_dmax;if(d>.05f&&d<ca_dmax*.95f)ca_cont=1;ca_dist=d;ca_vu|=4;if(page==P_CA)dirty=1;}
static void ca_frappe(void){Ctl*c=&xyc[8];if(!abonne)return;ca_ht=now();dirty=1;
  if(c->mode){ca_bon=!ca_bon;envoi_bouton(c,ca_bon);}else if(!ca_bas){ca_bas=1;envoi_bouton(c,1);}}
static void ca_secoue(float a){                                /* acceleration sans la gravite, m/s2 */
  int v=clampi((int)(a*127/25),0,127);if(v>ca_v[5]){ca_v[5]=v;if(page==P_CA)dirty=1;}
  if(a>16&&ca_actif()>>5&1&&now()-ca_ht>300)ca_frappe();
}
static void ca_tick(void){                                     /* la lumiere n'arrive que quelques fois par seconde : on lisse entre deux */
  static u32 t,ts;u32 n=now();
  if(ca_bas&&n-ca_ht>120){ca_bas=0;envoi_bouton(&xyc[8],0);dirty=1;}
  if(ca_seul>=0){if(n-ca_st>2000){ca_seul=-1;dirty=1;}
    else if(n-ts>=120){ts=n;if(ca_seul<5)ca_env[ca_seul]=-1;else if(n-ca_ht>400)ca_frappe();ca_envoi();}}      /* repete, meme sans bouger */
  if(!(ca_veut()>>3)||n-t<10)return;t=n;
  if(ca_v[5]){ca_v[5]-=ca_v[5]>3?3:ca_v[5];if(page==P_CA)dirty=1;}
  if(ca_vu&4)ca_pose(4,127*(1-ca_dist/ca_dmax));
  float k=ca_lref>.5f?(1-ca_lx/ca_lref)*140-6:0;if(ca_vu&2)ca_pose(3,k<0?0:k>127?127:k);ca_envoi();
}
static void draw_capteurs(void){
  int g=8,w=(W-2*M-(NCA-1)*g)/NCA,y0=BAR+8,ch=H-58-y0;char b[40];
  for(int i=0;i<NCA;i++){int x=M+i*(w+g),abs_=ca_abs>>i&1,on=ca_actif()>>i&1;u32 k=abs_?MUT:pal[xyc[3+i].col];
    boite(x,y0,w,ch,2,PAN,on?k:LIN);ctext(textw(&FS,xyc[3+i].nom)>w-12?&FT:&FS,x+w/2,y0+18,xyc[3+i].nom,TXT,w-10);
    int gx=x+10,gw=w-20,gy=y0+36,gh=104;rect(gx,gy,gw,gh,VID);frame(gx,gy,gw,gh,1,LIN);
    if(abs_)ctext(&FT,x+w/2,gy+gh/2,"Capteur absent",MUT,gw);
    else{int c=gx+(gw-8)*ca_v[i]/127,m=i<3?gx+gw/2:(ca_inv>>i&1?gx+gw:gx),a=c+4<m?c+4:m,z=c+4<m?m:c+4;rect(a,gy+gh-26,z-a,24,mel(k,on?70:35));rect(c,gy+gh-30,8,30,on?k:mel(k,60));
      if(i==5){int f=now()-ca_ht<250||(xyc[8].mode&&ca_bon);ctext(&FM,x+w/2,gy+48,f?xyc[8].mode?"MARCHE":"HOP !":"-",f?k:MUT,gw);}
      else{snprintf(b,sizeof b,"%d",ca_sort(i));ctext(&FL,x+w/2,gy+48,b,on?TXT:MUT,0);}
      snprintf(b,sizeof b,xyc[3+i].type?"CC %d":"Note %d",xyc[3+i].num);text(&FP,gx+6,gy+5,b,MUT);*b=0;
      if(i<3)snprintf(b,sizeof b,"%d°",(int)lroundf(ca_a[i]));else if(i==3)snprintf(b,sizeof b,"%d lux",(int)ca_lx);else if(i==4)snprintf(b,sizeof b,ca_dist<0?"-":ca_cont?"%.1f cm":ca_dist<ca_dmax*.5f?"proche":"loin",ca_dist);text(&FP,gx+gw-6-textw(&FP,b),gy+5,b,MUT);}
    int y=gy+gh+8,h=y0+ch-8-y,h1=h*42/100,h2=h*30/100,h3=h-h1-h2-12,y3=y+h1+h2+12,s=ca_seul==i;
    bouton(gx,y,gw,h1,"TENIR",ca_tient>>i&1,k,A_CTI,i);bouton(gx,y+h1+6,gw,h2,"ACTIF",ca_on>>i&1,k,A_CON,i);
    if(i<5){bouton(gx,y3,gw/2-3,h3,"INV.",ca_inv>>i&1,mel(TXT,60),A_CIN,i);bouton(gx+gw/2+3,y3,gw-gw/2-3,h3,"SEUL",s,OKC,A_CSE,i);}
    else bouton(gx,y3,gw,h3,"SEUL",s,OKC,A_CSE,i);}
  int y=H-50,h=42,u=(W-2*M-3*g)/4;bouton(M,y,u,h,"CALIBRER",0,ACC,A_CAL,0);bouton(M+u+g,y,u,h,ca_fige?"FIGÉ : REPRENDRE":"FIGER",ca_fige,0x2fb8ff,A_CFI,0);
  ctext(&FT,M+2*(u+g)+60,y+h/2,"AMPLITUDE",MUT,116);int x=M+2*(u+g)+124,q=(W-M-x-2*g)/3;static const int am[3]={20,45,80};static const char*an[3]={"20°","45°","80°"};
  for(int i=0;i<3;i++)bouton(x+i*(q+g),y,q,h,an[i],ca_amp==am[i],ACC,A_CAM,am[i]);
}
