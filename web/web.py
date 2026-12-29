# moteur.c (Android) -> moteur_web.c : meme interface, sans le materiel, pour le navigateur
import re
s=open('../c/moteur.c').read()
def r(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a[:90]);s=s.replace(a,b)
def bloc(debut,b=''):
    """remplace une fonction entiere"""
    global s
    i=s.index(debut);k=s.index('{',i);p=0;j=k;q=None
    while True:
        c=s[j]
        if q:
            if c=='\\':j+=1
            elif c==q:q=None
        elif c in '"\'':q=c
        elif s.startswith('/*',j):j=s.index('*/',j)+1
        elif c=='{':p+=1
        elif c=='}':
            p-=1
            if not p:break
        j+=1
    s=s[:i]+b+s[j+1:]
def coupe(a,b,mis=''):
    global s
    i=s.index(a);j=s.index(b,i);s=s[:i]+mis+s[j:]
for h in('sys/ioctl.h','sys/mman.h','sys/socket.h','sys/resource.h','linux/fb.h','linux/input.h','net/if.h','sys/klog.h','sys/eventfd.h','pthread.h','linux/i2c.h','linux/i2c-dev.h','netinet/in.h','arpa/inet.h','signal.h','poll.h'):r('#include <%s>\n'%h,'')
r('#include "ecran_tel.h"','#include "sans_ecran.h"');r('static volatile sig_atomic_t quit_;','static int quit_;')
for h in('logo.h','dessin.h','mixer16.h','capteurs.h','manuel.h','commandes.h'):
    r('#include "%s"'%h,'#include "%s"'%('manuel_web.h' if h=='manuel.h' else '../c/'+h))
coupe('static int mod_lire(int f,int mcp)','static int mod_ici(void)','static int mod_vu;')
bloc('static void*mod_fil(void*x)');bloc('static void ecrire_f(');bloc('static void*enc_fil(void*x)')
bloc('static void ip_get(char*o,int n)','static void ip_get(char*o,int n){snprintf(o,n,"-");}')
r('fchmod(fileno(f),0600);','');r('&&!fsync(fileno(f))','')
coupe('/* ------------------------------------------------ serveur GATT minimal */','static void setlum(int X)')
bloc('static void draw_info(void){','static void draw_info(void){static char sv_[8];\n'
'  char l[200];int y=BAR+12,x0=112,g=8,w=(W-M-x0-2*g)/3;\n'
'  text(&FM,M,y+8,"Liaison",TXT);text(&FS,x0+12,y,ble_msg,absent?0xf0605a:abonne?OKC:TXT);\n'
'  snprintf(l,sizeof l,"Script MPC : %s     Coupures : %d",!sc_vit()?"non vu":scv?(snprintf(sv_,8,"%d.%d",scv/10,scv%10),sv_):"OK",coupures);\n'
'  if(tenvoi)snprintf(l+strlen(l),40,"     Envoi : %d ms",tenvoi);text(&FS,x0+12,y+24,l,MUT);{int lw=(w-g)/2;for(int i=0;i<2;i++)bouton(x0+2*(w+g)+i*(lw+g),y-4,lw,46,i?"ENGLISH":"FRANÇAIS",langue==i,ACC,A_LG,i);}y+=58;\n'
'  text(&FM,M,y+10,"Aide",TXT);bouton(x0,y,w,46,"MANUEL",0,ACC,A_MAN,0);bouton(x0+w+g,y,w,46,"OPTIONS",0,ACC,A_OPT,0);bouton(x0+2*(w+g),y,w,46,"PLEIN ÉCRAN",0,ACC,A_TEL,4);y+=56;\n'
'  text(&FT,M,y,"Navigateur 1.9     Verrouiller : doigt 2 s sur « Connecté »",MUT);y+=24;\n'
'  int n=(H-6-y)/18;if(n>NJ)n=NJ;for(int i=0;i<n;i++)text(&FT,M,y+i*18,jrn[NJ-n+i],MUT);\n}')
r('Lancer INSTALLER-SCRIPT-MPC sur le PC, puis redémarrer la MPC','Lancer NAVIGATEUR-MPC sur le PC, puis redémarrer la MPC')
r('Bluetooth de la MPC : choisir','Vérifier que la MPC est allumée et sur le Wi-Fi')
r(':tel_nom,MUT,0);return;}',':"puis Préférences > MIDI : activer « MPC Navigateur »",MUT,0);return;}')
r('static int ong_n(void){return secv==2?4:5;}','static int ong_n(void){return secv?4:5;}')      # pas de page CAPTEURS
i=s.index('static void map(int rx,int ry');s=s[:i]+'#include "web.h"\n'
open('moteur_web.c','w').write(s)
