/* aide-memoire affiche dans l'application, repris de la NanoPi v59 : seulement ce qu'on ne devine pas.
   {geste, effet} ; geste vide = simple texte ; geste "#" = sous-titre */
typedef struct{const char*g,*e;}Ligne;
static const Ligne m_bt[]={
 {"#","Connexion"},
 {"Ordre","Ouvrir l'application, puis allumer la MPC. Elle se connecte seule, en moins d'une minute."},
 {"Pas seule ?","Lancer une fois BLUETOOTH-AUTO sur le PC."},
 {"Écran éteint","La liaison reste active. Pour tout arrêter : « Quitter » dans la notification du téléphone."},
 {"#","La MPC ne trouve pas le téléphone"},
 {"D'abord","Ouvrir la page Connecté et y rester une minute."},
 {"Ensuite","Sur le PC, lancer REPARER-BLUETOOTH, puis accepter sur le téléphone."},
 {"RELANCER","Seulement si on est déjà connecté et que plus rien ne répond."},
 {0,0}};
static const Ligne m_ve[]={
 {"#","Écran entier"},
 {"Garder 2 s","Sur « Connecté » : plus rien ne réagit au doigt."},
 {"Enlever","Garder encore 2 s au même endroit."},
 {"#","Ranger les pages"},
 {"Onglets","En garder un, puis le glisser : il change de place."},
 {"Icônes","Dans VUES aussi : en garder une, puis la glisser."},
 {"#","Téléphone"},
 {"Geste Retour","Ferme la page ouverte. Il ne quitte jamais l'application."},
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
static const Ligne m_rs[]={
 {"#","Une seule fois"},
 {"Sur la MPC","Préférences, Enhancements, Remote Screen : l'allumer et choisir un mot de passe."},
 {"Page Connecté","Entrer l'adresse de la MPC et ce mot de passe. Le téléphone et la MPC sont sur le même Wi-Fi."},
 {"#","Utiliser"},
 {"Ouvrir","Toucher l'icône d'écran en haut. La garder, puis la glisser : elle change de place."},
 {"MIXEUR","Toucher encore : page suivante du mixeur de la MPC."},
 {"Couleurs","La vue ouverte, la lecture, l'enregistrement et la boucle s'allument comme sur la MPC."},
 {0,0}};
static const Ligne m_ca[]={
 {"","MIDI, onglet CAPTEURS. Pencher ou tourner le téléphone, ou passer la main devant, envoie des CC."},
 {"TENIR","Envoie seulement tant que le doigt appuie."},
 {"ACTIF","Envoie en continu, même sur une autre page."},
 {"SEUL","Ce capteur envoie seul pendant 2 s : pratique pour MIDI Learn."},
 {"CALIBRER","La position et la lumière du moment deviennent le repos."},
 {"FIGER","Garde les dernières valeurs et n'envoie plus rien."},
 {"Réglages","OPTIONS, XY / CAPT. : numéro de CC, courbe, mini et maxi."},
 {0,0}};
static const Ligne m_as[]={
 {"MIDI Learn","Pour les encodeurs, choisir sur la MPC : Rel CC 2's Complement."},
 {"MODE Q-LINK ne change rien ?","Sur la MPC, Préférences > MIDI : activer Control pour ce port. Il faut aussi avoir lancé REGLER-MODE-QLINK une fois."},
 {"Encodeurs","Glisser pour tourner. Toucher la case du bas pour appuyer."},
 {"PRESETS","Dans OPTIONS : enregistre tous les réglages, pour les retrouver plus tard."},
 {"Mise à jour","Éteindre la MPC d'abord. Toucher MISE À JOUR, puis lancer ENVOYER-AU-TELEPHONE sur le PC."},
 {"Nom","Ne pas changer le nom Bluetooth du téléphone : la MPC ne le reconnaîtrait plus."},
 {0,0}};
#define NMAN 7
static const struct{const char*n,*t;const Ligne*l;}manuel[NMAN]={
 {"BLUETOOTH","Se connecter à la MPC",m_bt},{"GESTES","Verrouiller et ranger",m_ve},{"CLIPS","Gestes sur les clips",m_cl},{"MIXEUR","Gestes du mixeur",m_mx},
 {"ÉCRAN MPC","L'écran de la MPC à distance",m_rs},{"CAPTEURS","Jouer avec le téléphone",m_ca},{"ASTUCES","Bon à savoir",m_as}};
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
