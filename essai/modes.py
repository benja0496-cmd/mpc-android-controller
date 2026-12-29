# icones COULEUR et panneau MODE Q-LINK
exec(open('pages.py').read().split("tabs=5;")[0].replace("sys.argv[1] if len(sys.argv)>1 else '2340x1080'","'2220x1080'"))
o.clear();tabs=5;tw=(LW-158-150)//tabs;X8=lambda x:x*LW//800
c('!C 1');c('!B 1 Connecté : MPC Live III');mpc()
tap(LW-60,25);tap(LW/2,56+12+58+54+54+20);tap(70,56+8+7*39+15);ww=LW-12-160;wb=(ww-124-28)//5;tap(160+62+4*(wb+7)+62+wb//2,56+25);shot('c2themes')
tap(158+3*tw+tw/2,25);mpc();shot('c3vues')
tap(158+tw+tw/2,25);mpc();shot('c4ql');tap(12+X8(276)+60,452);shot('c5modes')
conf=D+'tq%d.conf'%os.getpid();r=subprocess.run(['../c/moteur-pc',conf],input='\n'.join(o)+'\n',text=True,capture_output=True,env=dict(os.environ,TAILLE=T,ASAN_OPTIONS='detect_leaks=0'));print(r.returncode,r.stderr[-900:])
