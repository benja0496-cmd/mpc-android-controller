/* Ecran de la MPC : vues essentielles a gauche, transport a droite, dans les bandes libres */
static int rs_etat;                                           /* l'etat de lecture arrive bien pendant cette vue (script 3.7) */
static void rs_touche(int x,int y,int w,int h,const char*s,int on,u32 k,int a,int arg){
  bouton(x,y,w,h,0,on,k,a,arg);ctext(textw(&FT,s)>w-6?&FP:&FT,x+w/2,y+h-12,s,on?contraste(k):TXT,w-4);}
static void draw_commandes(void){
  int w=rs_x0-10,x=5,g=5,t=44,h=(H-10-t-6*g)/6,y=5,X=rs_x0+rs_aw+5,cx=x+w/2;if(w<60)return;
  static const struct{const char*n;int v;}vu[6]={{"PRINCIPAL",0},{"CLIPS",2},{"MIXEUR",7},{"PLUGIN",6},{"GRILLE",4},{"NAVIGATEUR",17}};
  bouton(x,y,w,t,0,0,ACC,A_RSX,0);trait(cx-8,y+t/2-8,cx+8,y+t/2+8,3.5f,ACC);trait(cx-8,y+t/2+8,cx+8,y+t/2-8,3.5f,ACC);
  int s=clampi((h-24)*10/27,8,16);if(s>(w-10)*10/42)s=(w-10)*10/42;
  for(int i=0;i<6;i++){int Y=y+t+g+i*(h+g),on=rs_etat&&tvue==vu[i].v;boite(x,Y,w,h,on?3:2,on?mel(ACC,28):appuye(A_CC,70|vu[i].v<<8)?FON:PAN,on||appuye(A_CC,70|vu[i].v<<8)?ACC:LIN);
    icone(vu[i].v,cx-40*s/20,Y+(h-20-26*s/10)/2+2,s);ctext(textw(&FT,vu[i].n)>w-6?&FP:&FT,cx,Y+h-11,vu[i].n,TXT,w-4);zone(x,Y,w,h,CMD(70,vu[i].v));}
  x=X;w=W-X-5;cx=x+w/2;pave(x,y,w,t,mel(tcol,40));ctext(textw(&FS,tnom)>w-6?&FT:&FS,cx,y+t/2,tnom[0]?tnom:"-",TXT,w-6);
  int Y=y+t+g,ph=now()/250&1,joue=rs_etat&&tplay,rec=rs_etat&&(trec==2||(trec==1&&ph)),m=h/2-9;u32 k=0x45d15a,c;
  rs_touche(x,Y,w,h,rs_etat?joue?"PAUSE":"LECTURE":"LECT. / PAUSE",joue,k,CMD(71,1));c=joue?contraste(k):k;
  if(joue){rect(cx-9,Y+m-10,6,20,c);rect(cx+3,Y+m-10,6,20,c);}else tri(cx,Y+m,13,1,c);
  Y+=h+g;rs_touche(x,Y,w,h,"STOP",0,ACC,CMD(71,3));rect(cx-9,Y+m-9,18,18,TXT);
  Y+=h+g;k=0xd8322c;rs_touche(x,Y,w,h,"REC",rec,k,CMD(71,4));disc(cx,Y+m,10,rec?contraste(k):k);
  Y+=h+g;int d=(w-4)/2;for(int i=0;i<2;i++){int q=x+i*(w-d);bouton(q,Y,d,h,0,0,ACC,CMD(107,i+1));tri(q+d/2,Y+m,12,i,TXT);ctext(&FP,q+d/2,Y+h-12,i?"PISTE +":"PISTE -",TXT,d-6);}
  Y+=h+g;rs_touche(x,Y,w,h,"BOUCLE",rs_etat&&tloop,0x4a9dff,CMD(71,7));c=rs_etat&&tloop?contraste(0x4a9dff):0x4a9dff;rrect(cx-14,Y+m-8,28,17,8,c);rrect(cx-10,Y+m-4,20,9,4,rs_etat&&tloop?0x4a9dff:PAN);tri(cx+3,Y+m-7,11,1,c);
  Y+=h+g;rs_touche(x,Y,w,h,"ANNULER",0,ACC,CMD(71,9));trait(cx-11,Y+m,cx+11,Y+m,3.5f,TXT);trait(cx-11,Y+m,cx-3,Y+m-8,3.5f,TXT);trait(cx-11,Y+m,cx-3,Y+m+8,3.5f,TXT);
}
