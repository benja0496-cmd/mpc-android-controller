# toutes les pages en anglais, puis retour au francais
exec(open('pages.py').read().split("tabs=5;")[0].replace("sys.argv[1] if len(sys.argv)>1 else '2340x1080'","'2220x1080'"))
o.clear();tabs=5;tw=(LW-158-150)//tabs
c('!E 12');c('!I Associé : en cours   MIDI trouvé : non|Relances : 3   Livrés : 123456');c('!C 1');c('!N S25 de test');c('!B 1 Connecté : MPC Live III');c("!J 08:00:01  La MPC n'a pas trouvé le MIDI : nouvelle demande 2/3");c('!J 08:00:02  Mode périphérique : OUI, annonces multiples : oui');c('!J 08:00:03  Visible : cherche « S25 de test » sur la MPC');mpc()
tap(LW-60,25);tap(LW-80,56+12+20);shot('a1info')
for k in range(5):
    tap(158+k*tw+tw/2,25);mpc();sx(3,0,*'Liste');sx(4,0,*'Volant');shot('a2page%d'%k)
tw4=(LW-158-150)//5
c('!d 0 %d %d'%(75*S,25*S));c('!u 0')
for k in range(5):tap(158+k*tw4+tw4/2,25);shot('a3midi%d'%k)
tap(LW-60,25);tap(LW/2,56+12+58+54+54+20)
for i in range(10):tap(70,56+8+i*39+15);shot('a4opt%d'%i)
c('!X');tap(230,56+12+58+54+54+20);pas=(480-56-8)//7
for k in range(7):tap(70,56+8+k*pas+20);shot('a5man%d'%k)
c('!X');c("!B 0 Bluetooth éteint - Allume-le, l'application reprendra toute seule");shot('a6info');tap(LW-80-150,56+12+20);shot('a7info')
conf=D+'tl%d.conf'%os.getpid();r=subprocess.run(['../c/moteur-pc',conf],input='\n'.join(o)+'\n',text=True,capture_output=True,env=dict(os.environ,TAILLE=T,LANGUE_TEL='fr',ASAN_OPTIONS='detect_leaks=0'));print(r.returncode,r.stderr[-1500:]);print([l for l in r.stdout.split('\n') if 'ACTION' in l],os.path.exists(conf))
