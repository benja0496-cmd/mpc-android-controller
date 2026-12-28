import subprocess,os,socket,struct,threading,time
exec(open('pages.py').read().split("tabs=5;")[0].replace("sys.argv[1] if len(sys.argv)>1 else '2340x1080'","'2220x1080'"))
o.clear();conf=D+'r.conf'
for f in ('r.conf','preset1.conf'):
    if os.path.exists(D+f):os.remove(D+f)
open(conf,'w').write('canal = 2\ntheme = 9\nstyle = 1\nicones = 1\nmpc_adresse = 127.0.0.1\nmpc_mot_de_passe = essai\n')
recu=[]
def serveur():
    s=socket.socket();s.setsockopt(1,2,1);s.bind(('127.0.0.1',7447));s.listen(5)
    while 1:
        c,_=s.accept()
        def un(c):
            def env(t,d):c.sendall(bytes([t])+struct.pack('<I',len(d))+d)
            def lit(n):
                b=b''
                while len(b)<n:
                    x=c.recv(n-len(b))
                    if not x:raise EOFError
                    b+=x
                return b
            try:
                env(1,struct.pack('<IHBB',0x52435352,2,0,0)+bytes(16));h=lit(5);lit(struct.unpack('<I',h[1:])[0]);env(3,b'\1'+bytes(32))
                w,h_=1280,800;env(4,struct.pack('<HH',w,h_)+bytes([32,16,8,8,8,0,8,0,0,1]))
                px=bytearray()
                for y in range(h_):
                    for x in range(w):
                        v=255 if (x//40+y//40)%2 else 40;px+=bytes([v,x*255//w,y*255//h_,0])
                env(5,bytes(4)+bytes(1)+struct.pack('<H',1)+struct.pack('<HHHHBBI',0,0,w,h_,0,0,len(px))+bytes(px))
                while 1:
                    h=lit(5);d=lit(struct.unpack('<I',h[1:])[0]);recu.append((h[0],d))
            except Exception as e:pass
        threading.Thread(target=un,args=(c,),daemon=True).start()
threading.Thread(target=serveur,daemon=True).start()
p=subprocess.Popen(['../c/moteur-pc',conf],stdin=subprocess.PIPE,stdout=open(D+'r.txt','w'),env=dict(os.environ,TAILLE=T),text=True)
def va(att=.15):
    p.stdin.write('\n'.join(o)+'\n');p.stdin.flush();o.clear();time.sleep(att)
tabs=5;tw=(LW-158-150)//tabs;X8=lambda x:x*LW//800
c('!C 0');c('!B 0 Visible : cherche « S25 de test » sur la MPC');c('!N S25 de test');shot('60sans');va()
c('!C 1');c('!B 1 Connecté : MPC Live III');mpc();va()
c('!d 0 %d %d'%(60*S,150*S));va(1.5);mpc();shot('61garde');va(.7);mpc();shot('62garde');va(.9);c('!k');va();c('!u 0')
tap(X8(540)+X8(56)+20,450);sx(2,0,0,2,16,35,0);[sx(3,i,*noms[i%8]) for i in range(16)];shot('63clips16');va()
tap(158+2*tw+tw/2,25);va()
tap(X8(668)+X8(62)+20,450);mpc();[sx(3,i,*noms[i%8]) for i in range(8,16)];[sx(6,i,8,(i*37)%128,(i*53)%128,90,0,7,60) for i in range(8,16)];shot('65mix16');va();tap(X8(566)+20,450);shot('66plein');va();c('!X');va()
tap(158+tw+tw/2,25);tap(X8(668)+20,450);mpc();shot('67ql8');va()
tap(LW-60,25);tap(700,56+12+58+54+54+20);tap(300,186);shot('68clavier');tap(100,100);va();c('!X');va(.1)
tap(70,56+8+9*39+15);tap(500,390);shot('69preset');va(.3)
c('!X');va();c('!X');va();tap(LW*734/900,25);va(2.5);shot('70ecran');va()
bx=lambda y:int(5+44+5+y*((480-10-44-30)//6+5)+30)
def touche(x,y):
    a=len(open(D+'r.txt').read());tap(x,y);va(.2);return [l.split(' ',3)[3] for l in open(D+'r.txt').read()[a:].split('\n') if l.startswith('MIDI')]
print('gauche',[touche(40,bx(i)) for i in range(6)]);print('droite',[touche(LW-40,bx(i)) for i in range(6)],touche(LW-90,bx(3)))
sx(7,1,2,0,1,1,10,20,7,0);sx(8,40,100,*'Acid Bass');shot('73ecran');va();n=len(recu)
c('!d 0 %d %d'%(W/2+30,H/2));c('!u 0');va(.5)
print('touches recues par la fausse MPC',[(t,d.hex()) for t,d in recu[n:]])
c('!X');va(.3)
def nav(x,att):
    a=len(open(D+'r.txt').read());c('!d 3 %d %d'%(x*S,450*S))
    for k in range(int(att/.05)):c('!k');va(.05)
    if att>.4:shot('71nav')
    c('!u 3');va(.2);return [l[11:] for l in open(D+'r.txt').read()[a:].split('\n') if ' bf 3c' in l or ' bf 3d' in l or ' bf 3e' in l or ' bf 3f' in l]
tap(75-50,25);tap(158+tw/2,25);sx(2,0,3,2,8,36,0,5);mpc_=0;va()
tap(158+2*tw+tw/2,25)
def msr(l):
    r=[]
    for x,y in l:
        a=len(open(D+'r.txt').read());tap(x,y);va(.2);r+=[z.split(' ',3)[3] for z in open(D+'r.txt').read()[a:].split('\n') if z.startswith('MIDI')]
    return r
for v,xx in((8,556),(16,600)):
    tap(X8(668)+(20 if v==8 else X8(62)+20),450);mpc();[sx(3,i,*noms[i%8]) for i in range(8,16)];[sx(6,i,8|i%8,(i*37)%128,(i*53)%128,90,0,7,60) for i in range(16)];shot('74mix%d'%v);va()
    print('mixeur',v,msr([(LW*(.5+1)/v if v==8 else LW*1.5/v,480-58-138+21+46*k) for k in range(3)]))
tap(X8(566)+20,450);shot('75plein');va();c('!X');va();tap(X8(668)+20,450);tap(158+tw/2,25);va()
print('piste > court',nav(X8(188)+30,.1),'garde',nav(X8(188)+30,.7));print('scene v court',nav(X8(468)+20,.1),'garde',nav(X8(468)+20,.7));sx(2,0,3,2,8,36,0,5);shot('72clips');va()
va(1.3);p.stdin.close();p.wait();print('preset',os.path.exists(D+'preset1.conf'),'canal',[l for l in open(conf) if l.startswith(('canal','mixer_vue','qlink_vue'))])
print([l for l in open(D+'r.txt').read().split('\n') if ' bf 3' in l][:12])
