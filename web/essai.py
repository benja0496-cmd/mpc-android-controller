# vrai serveur + vrai Chrome + fausse MPC (memes octets que le sequenceur ALSA)
import socket,struct,subprocess,os,time,threading,sys
from playwright.sync_api import sync_playwright
a,b=socket.socketpair(socket.AF_UNIX,socket.SOCK_STREAM)
b.setblocking(False);os.set_inheritable(b.fileno(),True)
srv=(sys.argv[1:] or ['./serveur-pc'])
p=subprocess.Popen(srv+['6791'],env=dict(os.environ,SEQ_FAUX=str(b.fileno())),close_fds=False,stdout=open('/tmp/srv.txt','w'),stderr=subprocess.STDOUT)
recu=[]
def ecoute():
    t=b''
    while True:
        try:d=a.recv(4096)
        except OSError:return
        if not d:return
        t+=d
        while len(t)>=28:
            e,t=t[:28],t[28:]
            if e[0]==10:recu.append((e[16],struct.unpack('<I',e[20:24])[0],struct.unpack('<i',e[24:28])[0]))
            else:recu.append(('n',e[0],e[16],e[17],e[18]))
threading.Thread(target=ecoute,daemon=True).start()
def sysex(x):
    x=bytes(x)
    for i in range(0,len(x),256):
        c=x[i:i+256];a.sendall(struct.pack('<BBBB',130,4,0,253)+bytes(12)+struct.pack('<IQ',len(c),0)+c+bytes(-len(c)%28))
noms=['Kick','Bass','Acid Bass','Hats','Perc loop','Drone','Lead','FX']
def sx(*b):sysex([0xf0,0x7d,0x4e]+[ord(x) if isinstance(x,str) else x for x in b]+[0xf7])
src=open('../essai/pages.py').read();i=src.index('def mpc():');exec(src[i:src.index("c('!E 12')")])
def ok(x,t):print('OK  ' if x else 'RATE',t)
def cc():return [r for r in recu if r[0]==15]
with sync_playwright() as pw:
    br=pw.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--no-sandbox'])
    U='http://127.0.0.1:6791/'
    def ouvre(w,h,d,lang='fr-BE'):
        x=br.new_context(viewport={'width':w,'height':h},device_scale_factor=d,has_touch=True,locale=lang);g=x.new_page();g.on('console',lambda m:print('console',m.text));g.on('pageerror',lambda e:print('ERREUR',e))
        g.goto(U);g.wait_for_function('window.pret===1',timeout=20000);return g
    vivant=[1]
    g=ouvre(892,412,2.6);time.sleep(.6);mpc();time.sleep(.5);g.screenshot(path='/tmp/w1.png')
    ok(any(r[1]==64 for r in cc()),'le script est appele a l ouverture')
    r=g.evaluate("(()=>{const r=document.querySelector('canvas').getBoundingClientRect();return [r.x,r.y,r.width,r.height]})()");LW=480*r[2]/r[3];print('zone',[round(v) for v in r],'W',int(LW))
    def tape(g,x,y,garde=0):
        s=r[3]/480;X,Y=r[0]+x*s,r[1]+y*s
        if garde:g.mouse.move(X,Y);g.mouse.down();time.sleep(garde);g.mouse.up()
        else:g.touchscreen.tap(X,Y)
        time.sleep(.15)
    tw=(LW-158-150)/5
    n=len(cc());tape(g,60,130);ok(len(cc())>n and any(q[1]<48 or q[1]==54 for q in cc()[n:]),'clip touche : %s'%cc()[n:][:3])
    tape(g,158+2.5*tw,25);mpc();time.sleep(.4);g.screenshot(path='/tmp/w2.png')
    n=len(cc());tape(g,60,480-58-138+21);ok((15,74,0) in cc()[n:] or any(q[1]==74 for q in cc()[n:]),'mute : %s'%cc()[n:][:3])
    s=r[3]/480;n=len(cc());g.mouse.move(r[0]+60*s,r[1]+200*s);g.mouse.down()
    for k in range(30):g.mouse.move(r[0]+60*s,r[1]+(200-k*3)*s);time.sleep(.01)
    g.mouse.up();time.sleep(.2);f=[q for q in cc()[n:] if q[1]==80];ok(len(f)>5,'fader glisse : %d valeurs'%len(f))
    time.sleep(.8);tape(g,158+1.5*tw,25);mpc();time.sleep(.4);g.screenshot(path='/tmp/w3.png')
    # notes tenues : relachees si la page disparait
    tape(g,79,25);tw4=(LW-158-150)/4;tape(g,158+1.5*tw4,25);time.sleep(.3);g.screenshot(path='/tmp/w4.png')
    n=len(recu);g.mouse.move(r[0]+80*s,r[1]+100*s);g.mouse.down();time.sleep(.2);q=recu[n:];print('  notes',q[:3])
    ok(any(x[0]=='n' and x[1]==6 for x in q),'note jouee')
    # reglage garde : langue
    g.mouse.up();tape(g,LW-60,25);g.screenshot(path='/tmp/w5.png');w3=(LW-12-112-16)/3;tape(g,112+2*(w3+8)+w3*.75,85);time.sleep(1.6);g.screenshot(path='/tmp/w6.png')
    print('  gardes',g.evaluate("Object.keys(localStorage)"))
    tape(g,130,56+12+58+20);time.sleep(.2);g.screenshot(path='/tmp/w7.png')
    g.reload();g.wait_for_function('window.pret===1');time.sleep(.8);g.screenshot(path='/tmp/w8.png');ok('langue = 1' in (g.evaluate("localStorage['mpc:reglages.conf']||''")),'langue gardee apres rechargement')
    m=g.evaluate("(async()=>{const t=[];for(let i=0;i<60;i++){dit('d 0 100 300');dit('u 0');const a=performance.now();X.tour_();X.dessine_();t.push(performance.now()-a);await new Promise(r=>setTimeout(r,5))}t.sort((a,b)=>a-b);return [t[30],t[55]]})()");print('  dessin ms (median, 90%%) : %.1f %.1f'%tuple(m))
    # deuxieme appareil : prend la main
    h=ouvre(1180,820,2,'en-US');time.sleep(.8);mpc();time.sleep(.4);h.screenshot(path='/tmp/w9.png');g.screenshot(path='/tmp/w10.png');ok(g.is_visible('#b'),'le premier appareil est prevenu')
    n=len(cc());g.click('#b');time.sleep(.6);ok(h.is_visible('#b') and not g.is_visible('#b'),'reprise en main')
    # page fermee avec une note tenue
    h.close();r=g.evaluate("(()=>{const r=document.querySelector('canvas').getBoundingClientRect();return [r.x,r.y,r.width,r.height]})()")
    v=ouvre(412,892,2.6);time.sleep(.3);v.screenshot(path='/tmp/w11.png')
    # securite
    import urllib.request
    def brut(q):
        k=socket.create_connection(('127.0.0.1',6791));k.sendall(q.encode());d=k.recv(200);k.close();return d.split(b'\r\n')[0]
    W='GET /ws HTTP/1.1\r\nHost: %s\r\nOrigin: %s\r\nUpgrade: websocket\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n'
    ok(b'403' in brut(W%('127.0.0.1:6791','http://mechant.com')),'autre site refuse');ok(b'403' in brut(W%('mechant.com','http://mechant.com')),'faux nom refuse');ok(b'404' in brut('GET /../etc/passwd HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n'),'fichier inconnu refuse');ok(b'101' in brut(W%('192.168.1.50:6791','http://192.168.1.50:6791')),'adresse de la MPC acceptee')
    ok(p.poll() is None,'serveur toujours en marche');br.close()
p.terminate();print(open('/tmp/srv.txt').read())
