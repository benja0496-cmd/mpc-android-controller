import subprocess,sys,os,struct,time,threading,select
cmd=sys.argv[1:];D='../essai/';W,H=2340,1080;S=2.25
img=D+'image';open(img,'wb').close();conf=D+'proto.conf'
for f in os.listdir(D):
    if f.startswith('proto.conf') or f.startswith('preset'):os.remove(D+f)
p=subprocess.Popen(cmd+['--android',img,str(W),str(H),conf],stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0)
ev=[];auto=[True]
def lire():
    def n(k):
        b=b''
        while len(b)<k:
            x=p.stdout.read(k-len(b))
            if not x:return None
            b+=x
        return b
    while 1:
        h=n(3)
        if not h:return
        t=chr(h[0]);d=n(h[1]|h[2]<<8) if h[1]|h[2] else b'';ev.append((time.time(),t,d))
        if t=='F':dire('f')
        if t=='M' and auto[0]:dire('k')
threading.Thread(target=lire,daemon=True).start()
def dire(s):p.stdin.write((s+'\n').encode())
def pt(x,y):return '%d %d'%(x*S,y*S)
def midi(depuis):return [d.hex(' ') for t,k,d in ev[depuis:] if k=='M']
def ok(c,m):print('OK ' if c else 'ECHEC',m);assert c,m
time.sleep(1);dire('N S25');dire('B 0 Visible');dire('P 0');time.sleep(1.2);n=len(ev)
ok(not midi(0),'rien envoye sans liaison')
dire('C 1');time.sleep(.5);m=midi(n);ok(any('bf 40 01' in x for x in m),'annonce de la page CLIPS au script : %s'%m[:2])
dire('R 8080f07d4e020000020823'+'00'+'80f7');dire('R 8080f07d4e0100040a0b0104057f80f7');time.sleep(.3)
n=len(ev);dire('d 0 '+pt(60,110));time.sleep(.05);dire('u 0');time.sleep(.3);ok(any('bf 00 7f' in x for x in midi(n)),'clip 1 lance : %s'%midi(n))
n=len(ev);dire('d 0 '+pt(75,25));dire('u 0');time.sleep(.3);n=len(ev);t0=time.time()
dire('d 0 '+pt(70,300));time.sleep(.3);a=[(t,d) for t,k,d in ev[n:] if k=='M' and b'\xb1\x14' in d];ok(a,'slider 1 = CC 20 canal 2 en %.1f ms'%((a[0][0]-t0)*1000))
auto[0]=False;n=len(ev);
for y in range(300,200,-2):dire('m 0 '+pt(70,y));time.sleep(.004)
b=midi(n);ok(len(b)==1,'liaison occupee : un seul paquet en attente (%d)'%len(b));auto[0]=True;dire('k');time.sleep(.3);c=midi(n);ok(len(c)==2,'puis la derniere valeur seulement : %s'%c);dire('u 0')
time.sleep(.8);tw=(1040-158-150)//5;dire('d 0 '+pt(158+tw*1.5,25));dire('u 0');time.sleep(.3);n=len(ev)
for i in range(4):dire('d %d %s'%(i,pt(100+i*250,100)))
time.sleep(.2);dire('l');time.sleep(.2);m=' '.join(midi(n));ok(m.count(' 91 ')==4 and m.count(' 81 ')==4,'4 boutons ensemble puis tout relache')
dire('U 1');n=len(ev);dire('d 1 '+pt(100,100));time.sleep(.2);dire('u 1');time.sleep(.2);ok(midi(n)==['91 24 64','81 24 00'],'cable USB : MIDI ordinaire %s'%midi(n))
dire('r b11440');dire('r f07d4e0903f7');dire('U 0')
dire('d 0 '+pt(158+tw*3.5,25));dire('u 0');time.sleep(.3);n=len(ev);dire('d 0 '+pt(100,240));time.sleep(.1);dire('u 0');time.sleep(.2);ok(len(midi(n))>=1 and 'b1 34' in midi(n)[0] or '91 34' in midi(n)[0],'poussoir 1 : %s'%midi(n))
n=len(ev);dire('d 0 '+pt(1000,25));dire('u 0');time.sleep(.3);dire('d 0 '+pt(200,56+12+58+20));dire('u 0');time.sleep(.3);ok(any(k=='A' and d==b'\1' for t,k,d in ev[n:]),'bouton RELANCER')
dire('X');dire('P 1');time.sleep(.3);n=len(ev);time.sleep(1.5);ok(not [1 for t,k,d in ev[n:] if k=='F'],'aucun dessin en arriere-plan');dire('P 0');time.sleep(.5)
f=[t for t,k,d in ev[n:] if k=='F'];ok(f,'image au retour')
dire('d 0 '+pt(75,25));dire('u 0');dire('d 0 '+pt(158+tw*.5,25));dire('u 0');time.sleep(.2);n=len(ev);dire('d 0 '+pt(70,300))
for k in range(240):dire('m 0 '+pt(70,150+k%200));time.sleep(1/240)
f=[1 for t,k,d in ev[n:] if k=='F'];print('images en 1 s de glissement :',len(f));dire('u 0')
p.stdin.close();ok(p.wait(5)==0,'arret propre')
