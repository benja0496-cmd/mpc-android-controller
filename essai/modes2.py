# pas envoyes pour chaque mode, en temps reel ; fausse MPC qui bute de 0 a 5 et part de n'importe ou
import subprocess,os,time,struct,threading,sys
exec(open('pages.py').read().split("tabs=5;")[0].split("def sx(")[0].replace("sys.argv[1] if len(sys.argv)>1 else '2340x1080'","'2220x1080'"))
X8=lambda x:x*LW//800;tw=(LW-158-150)//5
p=subprocess.Popen(['../c/moteur-pc',D+'tz%d.conf'%os.getpid()],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,bufsize=1,env=dict(os.environ,TAILLE=T,ASAN_OPTIONS='detect_leaks=0'))
L=[];threading.Thread(target=lambda:[L.append((time.time(),l)) for l in p.stdout],daemon=True).start()
def e(s):p.stdin.write(s+'\n');p.stdin.flush()
def tap(x,y):e(f'!d 0 {int(x*S)} {int(y*S)}');e('!u 0')
def att(s):
    f=time.time()+s
    while time.time()<f:e('!C 1');time.sleep(.012)
e('!C 1');e('!B 1 x');e('!r f0 7d 4e 08 28 64 41 f7');att(.2);tap(158+tw*1.5,25);att(.3)
g=10;cw=(LW-24-2*g)//3
for depart in(5,2,0,8):
  for i in range(6):
    e('!r f0 7d 4e 08 28 64 41 f7')
    tap(12+X8(276)+60,452);att(.15);n=len(L);t0=time.time();tap(12+(i%3)*(cw+g)+50,56+8+(i//3)*175+40);att(1.0)
    m=depart;k=0
    for t,l in L[n:]:
        h=l.lower().replace('midi','').split()
        for a in range(len(h)-2):
            if h[a]=='be' and h[a+1]=='77':m=max(0,min(5,m+(1 if h[a+2]=='01' else -1)));k+=1;fin=t
    if m!=i or depart==5:print('OK ' if m==i else 'RATE','depart',depart,'mode',i,'arrive',m,'pas',k,'%.0f ms'%((fin-t0)*1000 if k else 0))
p.stdin.close()
