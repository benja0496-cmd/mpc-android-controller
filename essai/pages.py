import subprocess,sys,os
D='../essai/';T=sys.argv[1] if len(sys.argv)>1 else '2340x1080'
W,H=map(int,T.split('x'));S=H/480;LW=int(W/S)
o=[]
def c(x):o.append(x)
def sx(*b):c('!r f0 7d 4e '+' '.join('%02x'%(ord(x) if isinstance(x,str) else x) for x in b)+' f7')
def tap(x,y,i=0):c(f'!d {i} {int(x*S)} {int(y*S)}');c(f'!u {i}')
def shot(n):c(f'shot {D}{n}.ppm')
noms=['Kick','Bass','Acid Bass','Hats','Perc loop','Drone','Lead','FX']
def mpc():
    sx(2,0,0,2,8,35,0)
    for i in range(8):sx(3,i,*noms[i])
    k=[1]
    for i in range(48):k+=[i,[2,1,4,2,2,1,5,2,0][(i*7+i//8)%9],(i*37)%128,(i*53)%128]
    for j in range(1,len(k),40):sx(1,*k[j:j+40])
    sx(10,0,*sum([[ (i*37+20)%128,(i*53+9)%128] for i in range(8)],[]))
    for i in range(16):sx(4,i,*['Cutoff','Resonance','Env Amt','Decay','Attack','Drive','Mix','Volume'][i%8]);sx(5,i,(i*17)%128,*('%d %%'%(i*6)))
    for i in range(8):sx(6,i,8|(1 if i==3 else 0),(i*37+20)%128,(i*53+9)%128,(60+i*8)%128,0,7,(100-i*9)%128)
    sx(7,1,0,0,1,1,10,20,2,0);sx(8,40,100,*'Acid Bass');sx(9,*'Dark Acid 03')
c('!E 12');c('!I Associé : en cours   MIDI trouvé : non|Relances : 3   Livrés : 123456');c('!C 1');c('!N S25 de test');c('!B 1 Connecté : MPC Live III');c('!J 08:00:01  Mode périphérique : OUI');mpc()
tabs=5;tw=(LW-158-150)//tabs
for k,n in enumerate(['clips','qlink','mixer','vues','lecture']):
    tap(158+k*tw+tw/2,25);mpc();shot('1'+str(k)+n)
c('!d 0 %d %d'%(75*S,25*S));c('!u 0')
tw=(LW-158-150)//4
for k,n in enumerate(['sliders','boutons','xy','encodeurs']):tap(158+k*tw+tw/2,25);shot('2'+str(k)+n)
tap(130,25);shot('30live')
tap(LW-60,25);shot('40info')
tap(LW/2+150,56+12+58+54+54+20);shot('41options')
pos=[0,1,2,5,6,7,3,8,9,4]
for i in range(1,10):tap(70,56+8+pos[i]*39+15);shot('5%d'%i+'opt')
subprocess.run(['rm','-f',D+'t.conf']) if False else None
env=dict(os.environ,TAILLE=T)
conf=D+'t%d.conf'%os.getpid()
r=subprocess.run(['../c/moteur-pc',conf],input='\n'.join(o)+'\n',text=True,capture_output=True,env=env)
print(r.returncode,r.stderr[-600:]);open(D+'sortie.txt','w').write(r.stdout)
