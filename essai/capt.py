import subprocess,os,math,time,re
D='../essai/';conf=D+'cap.conf';S=2.25
if os.path.exists(conf):os.remove(conf)
p=subprocess.Popen(['../c/moteur-pc',conf],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,env=dict(os.environ,TAILLE='2340x1080'))
L=[]
import threading;threading.Thread(target=lambda:[L.append(x.strip()) for x in p.stdout],daemon=True).start()
def c(*a):p.stdin.write('\n'.join(a)+'\n');p.stdin.flush()
def d(i,x,y):c('!d %d %d %d'%(i,x*S,y*S))
def tap(x,y):d(0,x,y);c('!u 0')
def q(ax,deg):
    a=math.radians(deg)/2;v=[math.cos(a)]+[math.sin(a)*k for k in ax];return v
def mul(a,b):w,x,y,z=a;W,X,Y,Z=b;return [w*W-x*X-y*Y-z*Z,w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W]
def env(v,rot=1,n=25):c(*(['!G '+' '.join(str(int(k*1e4)) for k in v)+' %d'%rot]*n))
def vals(n):
    r={}
    for l in L[n:]:
        b=l.split()[1:] if l.startswith('MIDI') else []
        for i in range(len(b)-2):
            if b[i]=='b1' and int(b[i+1],16)<128 and int(b[i+2],16)<128:r[(b[i],int(b[i+1],16))]=int(b[i+2],16)
    return r
c('!C 1');tw=(1040-158-150)//5;tap(75,25);tap(158+4.5*tw,25)
base=mul(q((0,0,1),70),q((1,0,0),35));env(base);tap(120,450)
w=(1040-24-40)/6
n=len(L);env(mul(base,q((1,0,0),20)));time.sleep(.3);assert not vals(n),vals(n);print('OK rien envoye capteurs eteints')
env(base);y2=56+8+36+104+8
for i in range(3):tap(12+i*(w+8)+75,y2+115)
time.sleep(.2)
def essai(nom,ax,deg,rot,att):
    env(base,rot);time.sleep(.1);n=len(L);env(mul(base,q(ax,deg)),rot);time.sleep(.2);v=vals(n);print(nom,v);
    for k,(a,b) in att.items():assert a<=v.get(('b1',k),64)<=b,(k,v)
c0=(60,68)
essai('droite, ecran 90',(1,0,0),30,1,{86:(100,112),85:c0,87:c0});essai('avant, ecran 90',(0,1,0),30,1,{85:(100,112),86:c0,87:c0})
essai('droite, ecran 270',(1,0,0),-30,3,{86:(100,112),85:c0});essai('volant horaire',(0,0,1),-30,1,{87:(100,112),85:c0,86:c0});essai('butee',(1,0,0),80,1,{86:(127,127)});essai('butee -',(1,0,0),-80,1,{86:(0,0)})
env(base);c('!H 3000');c('shot '+D+'80capt.ppm')
tap(12+3*(w+8)+75,y2+115);n=len(L)
for l in (3000,1500,300,0,0):
    c('!H %d'%l)
    for k in range(40):c('!t');time.sleep(.012)
print('lumiere',vals(n));c('shot '+D+'81capt.ppm')
c('!D 500 500');tap(12+4*(w+8)+75,y2+115);n=len(L);t0=time.time()
def tours(k):
    for _ in range(k):c('!t');time.sleep(.011)
tours(5);c('!D 0 500');tours(70);print('proximite proche',vals(n));assert vals(n)[('b1',89)]==127;c('shot '+D+'82prox.ppm');n=len(L);c('!D 500 500');tours(70);assert vals(n)[('b1',89)]==0;print('loin',vals(n))
c('!D 200 500');tours(40);print('distance 2 cm sur 5',vals(n))
for i in range(5):tap(12+i*(w+8)+75,y2+115)
n=len(L);d(0,12+75,y2+20);env(mul(base,q((0,1,0),-20)));time.sleep(.2);a=vals(n);c('!u 0');time.sleep(.1);n=len(L);env(base);time.sleep(.2);print('TENIR',a,'relache',vals(n));assert a and not vals(n)
n=len(L);c('!A 900');tours(4);assert not [l for l in L[n:] if '5a' in l.split()];tap(12+5*(w+8)+75,y2+115);n=len(L);c('!A 2500');tours(20)
f=[l for l in L[n:] if l.startswith('MIDI')];print('secousse',f);assert '5a 7f' in f[0] and '5a 00' in f[-1]
n=len(L);tap(12+2*(w+8)+110,y2+178);tours(60);f=[l for l in L[n:] if l.startswith('MIDI')];print('SEUL volant :',len(f),set(x.split(' b1 ')[1][:2] for x in f));tours(150);c('shot '+D+'82prox.ppm')
tap(400,450);n=len(L);env(mul(base,q((1,0,0),40)));time.sleep(.2);assert not vals(n);print('FIGER ok');tap(400,450)
tap(1000,25);tap(700,254);
tap(70,56+8+2*39+15);tap(560,80);tap(412,262);[tap(558,337) for _ in range(10)];c('shot '+D+'83opt.ppm');tap(190,122);c('shot '+D+'84opt.ppm')
for k in range(20):c('!t');time.sleep(.1)
time.sleep(.5);tap(70,25);tap(75,25);tap(158+4.5*tw,25);tap(12+75,y2+115);n=len(L);env(mul(base,q((0,1,0),22.5)));time.sleep(.3);v=vals(n)[('b1',85)];print('mini 10 + courbe douce, 3/4 de course ->',v);assert abs(v-(10+117*.75**2))<4,v
p.stdin.close();p.wait();print(open(conf).read().count('capteur') if os.path.exists(conf) else 'pas de conf')
