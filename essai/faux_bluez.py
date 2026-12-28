# fausse MPC (bluetoothd) pour essayer mpc/lien : scenario complet, temps x8
import asyncio,os,subprocess,sys,time
from dbus_next import Variant,BusType
from dbus_next.aio import MessageBus
from dbus_next.service import ServiceInterface,method,dbus_property
from dbus_next.constants import PropertyAccess
from dbus_next import Message,MessageType,DBusError
U='03b80e5a-ede8-4b33-a751-6ce34ec4c700';cmd=sys.argv[1:];W='/tmp/fb/';os.makedirs(W,exist_ok=True)
open(W+'c.conf','w').write(f'<busconfig><type>system</type><listen>unix:path={W}bus</listen><auth>EXTERNAL</auth><policy context="default"><allow user="*"/><allow own="*"/><allow send_destination="*"/><allow eavesdrop="true"/></policy></busconfig>')
if os.path.exists(W+'bus'):os.remove(W+'bus')
demon=subprocess.Popen(['dbus-daemon','--config-file='+W+'c.conf','--nofork']);time.sleep(.5)
S=dict(on=False,assoc=True,app=False,co=False,rech=set(),midi=True,refus=0,port=True);J=[]
seq=W+'seq'
def maj():
    open(seq,'w').write('Client info\nClient   0 : "System" [Kernel Legacy]\n'+('Client 148 : "S25 de test" [User Legacy]\n' if S['co'] and S['port'] else ''))
maj()
def objets():
    v=Variant;d={'/org/bluez':{'org.bluez.AgentManager1':{}},'/org/bluez/hci0':{'org.bluez.Adapter1':{'Address':v('s','40:FD'),'Powered':v('b',S['on']),'Class':v('u',5),'UUIDs':v('as',['a','bc']),'Roles':v('as',[])}},
     '/org/bluez/hci0/dev_AA':{'org.bluez.Device1':{'Alias':v('s','SMC-Mixer'),'Paired':v('b',True),'Connected':v('b',False),'RSSI':v('n',-40)}},
     '/org/bluez/hci0/dev_5D':{'org.bluez.Device1':{'Alias':v('s','S25 de test'),'Paired':v('b',False),'Connected':v('b',False),'RSSI':v('n',-40)}}}
    if S['assoc']:
        p={'ManufacturerData':v('a{qv}',{76:v('ay',b'\1\2\3')}),'ServiceData':v('a{sv}',{'x':v('ay',b'\1')}),'TxPower':v('n',3),'Alias':v('s','S25 de test'),'Paired':v('b',True),'Blocked':v('b',False),
           'Connected':v('b',S['co']),'UUIDs':v('as',['1800']+([U] if S['midi'] else []))}
        if S['rech'] and S['app'] and not S['co']:p['RSSI']=v('n',-51)
        d['/org/bluez/hci0/dev_9C']={'org.freedesktop.DBus.Introspectable':{},'org.bluez.Device1':p}
    return d
async def main():
    bus=await MessageBus(bus_address='unix:path='+W+'bus',bus_type=BusType.SYSTEM).connect()
    def h(m):
        if m.message_type!=MessageType.METHOD_CALL:return
        if m.member=='GetManagedObjects':return Message.new_method_return(m,'a{oa{sa{sv}}}',[objets()])
        if m.interface not in('org.bluez.Adapter1','org.bluez.Device1'):return
        J.append(m.member+(' '+m.path[-6:] if m.member=='Connect' else ''))
        if m.member=='SetDiscoveryFilter':S['f']={k:x.value for k,x in m.body[0].items()}
        if m.member=='StartDiscovery':S['rech'].add(m.sender)
        if m.member=='StopDiscovery':S['rech'].discard(m.sender)
        if m.member=='Connect':
            if S['refus']:S['refus']-=1;return Message.new_error(m,'org.bluez.Error.Failed','le-connection-abort-by-local')
            S['co']=True;maj()
        return Message.new_method_return(m)
    bus.add_message_handler(h);await bus.request_name('org.bluez')
    env=dict(os.environ,LIEN_BUS=W+'bus',LIEN_SEQ=seq,LIEN_VITE='8')
    p=subprocess.Popen(cmd+['S25 de test'],env=env,stdout=open(W+'j.txt','w'),stderr=subprocess.STDOUT)
    async def jusque(f,t):
        e=time.time()+t
        while time.time()<e:
            if f():return True
            await asyncio.sleep(.05)
        return False
    def ok(b,s):print('OK ' if b else 'RATE',s)
    await asyncio.sleep(1.5);ok(not J,'Bluetooth eteint : ne fait rien')
    S['on']=True;await asyncio.sleep(3);ok('StartDiscovery' in J and not any('Connect' in x for x in J),'application fermee : cherche, ne se connecte pas')
    ok(S.get('f')=={'UUIDs':[U],'Transport':'le'},'recherche limitee au Bluetooth MIDI')
    S['app']=True;t=time.time();ok(await jusque(lambda:S['co'],6),'application ouverte : connecte seul en %.0f s'%((time.time()-t)*8));ok(not S['rech'],'recherche arretee');ok('Connect dev_9C' in J,'le bon appareil')
    await asyncio.sleep(.5);a=len(J);await asyncio.sleep(3);ok(len(J)==a,'connecte : plus aucune commande')
    S['co']=False;maj();S['refus']=2;ok(await jusque(lambda:S['co'],8),'coupure + 2 echecs : reconnecte')
    S['port']=False;maj();a=len(J);ok(await jusque(lambda:'Connect dev_9C' in J[a:],12),'connecte sans port MIDI : relance');S['port']=True;maj()
    S['assoc']=S['co']=False;maj();await asyncio.sleep(1);a=len(J);await asyncio.sleep(3);ok(len(J)==a,'telephone efface : ne fait rien')
    S.update(assoc=True,app=False);await asyncio.sleep(26);a=J.count('StartDiscovery');await asyncio.sleep(8);b=J.count('StartDiscovery')-a;ok(1<=b<=3,'telephone absent longtemps : %d recherches par minute'%b)
    ok(p.poll() is None,'toujours en marche');p.terminate();bus.disconnect()
asyncio.run(main());demon.terminate();print(open(W+'j.txt').read())
