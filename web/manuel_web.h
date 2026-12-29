/* aide-memoire affiche dans l'application, repris de la NanoPi v59 : seulement ce qu'on ne devine pas.
   {geste, effet} ; geste vide = simple texte ; geste "#" = sous-titre */
typedef struct{const char*g,*e;}Ligne;
static const Ligne m_bt[]={
 {"#","Ouvrir"},
 {"Adresse","L'adresse de la MPC suivie de :6741. L'appareil et la MPC sont sur le même Wi-Fi."},
 {"iPhone, iPad","Partager, puis « Sur l'écran d'accueil » : la page s'ouvre alors en plein écran."},
 {"Android, PC","Page Connecté, PLEIN ÉCRAN."},
 {"#","Bon à savoir"},
 {"Un à la fois","Le dernier appareil ouvert prend la main. L'autre peut la reprendre."},
 {"Réglages","Ils sont gardés dans ce navigateur, séparément pour chaque appareil."},
 {"Coupure","La page se reconnecte seule dès que le Wi-Fi revient."},
 {0,0}};
static const Ligne m_ve[]={
 {"#","Écran entier"},
 {"Garder 2 s","Sur « Connecté » : plus rien ne réagit au doigt."},
 {"Enlever","Garder encore 2 s au même endroit."},
 {"#","Ranger les pages"},
 {"Onglets","En garder un, puis le glisser : il change de place."},
 {"Icônes","Dans VUES aussi : en garder une, puis la glisser."},
 {0,0}};
static const Ligne m_cl[]={
 {"#","Case vide"},
 {"Garder 1 s","Crée un clip."},
 {"#","Case avec un clip"},
 {"Garder 2 s","Barre bleue : sélectionne le clip sur la MPC, sans le lancer."},
 {"Garder 3 s","Barre rouge : supprime le clip. Lâcher avant la fin annule."},
 {"#","Ailleurs"},
 {"Flèches","Toucher : une piste ou une scène. Garder : une page entière."},
 {"STOP TOUT","Garder une demi-seconde pour arrêter tous les clips."},
 {0,0}};
static const Ligne m_mx[]={
 {"#","Nom d'une piste"},
 {"Toucher","Sélectionne la piste sur la MPC."},
 {"Garder 1 s","Ouvre le plugin de la piste sur la MPC."},
 {"#","En bas"},
 {"FADER","Change ce que règlent les faders : volume, pan ou un des 4 sends."},
 {"4 coins","Plein écran, avec des faders plus longs. La petite touche en haut à droite en sort."},
 {"Flèches","Toucher : une piste. Garder : une page entière."},
 {0,0}};
static const Ligne m_as[]={
 {"MIDI Learn","Pour les encodeurs, choisir sur la MPC : Rel CC 2's Complement."},
 {"MODE Q-LINK ne change rien ?","Sur la MPC, Préférences > MIDI : activer Control pour ce port. Il faut aussi avoir lancé REGLER-MODE-QLINK une fois."},
 {"Encodeurs","Glisser pour tourner. Toucher la case du bas pour appuyer."},
 {"PRESETS","Dans OPTIONS : enregistre tous les réglages, pour les retrouver plus tard."},
 {0,0}};
#define NMAN 5
static const struct{const char*n,*t;const Ligne*l;}manuel[NMAN]={
 {"NAVIGATEUR","Ouvrir la page",m_bt},{"GESTES","Verrouiller et ranger",m_ve},{"CLIPS","Gestes sur les clips",m_cl},{"MIXEUR","Gestes du mixeur",m_mx},
 {"ASTUCES","Bon à savoir",m_as}};
static int para(const Font*f,int x,int y,int w,int lh,const char*s,u32 c,int ecrit){      /* texte sur plusieurs lignes ; rend le nombre de lignes */
  int n=0;char l[200];s=tr(s);lg_brut++;
  while(*s){int k=0,ok=0;
    for(;;){while(s[k]&&s[k]!=' ')k++;if(k>190)k=190;snprintf(l,sizeof l,"%.*s",k,s);if(textw(f,l)>w&&ok)break;ok=k;if(!s[k]||k>=190)break;k++;}
    snprintf(l,sizeof l,"%.*s",ok,s);if(ecrit)text(f,x,y+n*lh,l,c);n++;s+=ok;while(*s==' ')s++;}
  lg_brut--;return n;
}
static void draw_manuel(void){
  int x0=160,gw=172,xe=x0+gw+8,we=W-M-xe,lh=23,haut=BAR+50,bas=H-8,pas=(H-BAR-8)/NMAN;char b[24];
  for(int i=0;i<NMAN;i++)bouton(M,BAR+8+i*pas,132,pas-6,manuel[i].n,man_c==i,ACC,A_MANC,i);
  text(&FM,x0,BAR+12,manuel[man_c].t,TXT);
  int y=haut,p=0;
  for(const Ligne*l=manuel[man_c].l;l->g;l++){
    int tit=*l->g=='#',sg=!tit&&*l->g,n=tit?1:para(&FS,0,0,sg?we:W-M-x0,lh,l->e,0,0),ng=sg?para(&FS,0,0,gw,lh,l->g,0,0):0,h=tit?34:(n>ng?n:ng)*lh+9;
    if(y+h+(tit?40:0)>bas&&y>haut){p++;y=haut;}                 /* un sous-titre ne reste pas seul en bas */
    if(p==man_p){
      if(tit){int o=y>haut?8:0;text(&FS,x0,y+o,l->e,MUT);rect(x0+textw(&FS,l->e)+10,y+o+10,W-M-x0-textw(&FS,l->e)-10,1,LIN);}
      else{if(sg)para(&FS,x0,y,gw,lh,l->g,ACC,1);para(&FS,sg?xe:x0,y,sg?we:W-M-x0,lh,l->e,TXT,1);}}
    y+=h;}
  if(p){snprintf(b,sizeof b,"%d / %d",man_p+1,p+1);ctext(&FS,W-M-90,BAR+25,b,TXT,0);
    if(man_p>0)fleche(W-M-180,BAR+6,52,38,0,A_MANP,-1);else pave(W-M-180,BAR+6,52,38,VID);
    if(man_p<p)fleche(W-M-52,BAR+6,52,38,1,A_MANP,1);else pave(W-M-52,BAR+6,52,38,VID);}
}
