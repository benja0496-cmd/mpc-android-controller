/* 16 pistes sur une seule ligne : nom, fader, valeur, MUTE, puis MUTE, SOLO et REC superposes (aussi en vue 8) */
static void msr(int x,int y,int w,int c){
  static const char*const n[3]={"MUTE","SOLO","REC"};
  for(int i=0;i<3;i++){int on=mx[c].fl>>i&1,Y=y+i*46;bouton(x,Y,w,42,0,on,mac_(i),CMD(74+i,c));
    ctext(textw(&FS,n[i])>w-8?textw(&FT,n[i])>w-4?&FP:&FT:&FS,x+w/2,Y+21,n[i],on?contraste(mac_(i)):TXT,w-2);}}
static void draw_mixer16(void){
  int g=4,sw=(W-2*M+g)/16,w=sw-g,x0=(W-16*sw+g)/2,y0=MY16,fy=y0+34,fh=FH16;char b[24];
  for(int c=0;c<16;c++){int x=x0+c*sw;if(!(mx[c].fl&8)){pave(x,y0,w,H-BAS-8-y0,VID);continue;}
    u32 k=coul(mx[c].c1,mx[c].c2),kb=k;int se=c==gsel;k=eteint(k,c);
    pave(x,y0,w,30,se?kb:mel(kb,40));nom2(x+w/2,y0+1,cnom[c],se?contraste(kb):TXT,w-4);zone(x-1,y0-6,sw,38,CMD(73,c));
    int v=mx[c].v,y=fy+(fh-10)-v*(fh-10)/16383;pave(x,fy,w,fh,PAN);
    if(mparam==1){int m=fy+fh/2,a=y+5<m?y+5:m,z=y+5<m?m:y+5;rect(x+w/2-9,a,18,z-a,mel(k,70));rect(x,m,w,1,LIN);}
    else if(style)rrect(x,y,w,fy+fh-y,7,mel(k,45));else rect(x,y+5,w,fy+fh-y-5,mel(k,45));
    capuchon(x,y,w,appuye(A_FD,c)?TXT:k);
    valeur_mixer(b,sizeof b,c);ctext(&FT,x+w/2,fy+fh+11,b,mx[c].fl&1?mel(TXT,55):TXT,w+2);zone(x-1,fy-2,sw,fh+22,A_FD,c);
    msr(x,fy+fh+22,w,c);
    if(se)choisie(x,y0,w,H-BAS-8-y0);}
  if(plmx())return;
  int vide=1,y=fy+fh/2;for(int c=8;c<16;c++)if(mx[c].fl&8)vide=0;
  if(vide&&mxhaut)ctext(&FS,W*3/4,y,"Pas d'autres pistes",MUT,W/2-20);
  else if(vide&&mxbas&&now()-mxbas>6000){ctext(&FS,W*3/4,y-14,"Ancien script encore actif sur la MPC",ACC,W/2-20);ctext(&FT,W*3/4,y+14,"Relance INSTALLER-SCRIPT-MPC, puis redémarre la MPC",TXT,W/2-20);}
}
