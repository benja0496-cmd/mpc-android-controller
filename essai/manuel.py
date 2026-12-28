# manuel : tous les chapitres, toutes les pages, caracteres presents dans la police, retour
exec(open('pages.py').read().split("tabs=5;")[0].replace("sys.argv[1] if len(sys.argv)>1 else '2340x1080'","'2220x1080'"))
import re;o.clear();c('!C 1');c('!B 1 Connecté : MPC Live III');mpc();tap(LW-60,25);shot('90info');tap(230,56+12+58+54+54+20);pas=(480-56-8)//7
for k in range(7):tap(70,56+8+k*pas+20);shot('91man%d'%k);tap(LW-40,80);shot('92man%d'%k)
c('!X');shot('93retour')
conf=D+'tm%d.conf'%os.getpid();r=subprocess.run(['../c/moteur-pc',conf],input='\n'.join(o)+'\n',text=True,capture_output=True,env=dict(os.environ,TAILLE=T));print(r.returncode,r.stderr[-300:])
