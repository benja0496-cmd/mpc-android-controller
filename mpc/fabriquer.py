# fabrique INSTALLER-SCRIPT-MPC.bat a partir de s25mpc.lua et s25mpc.ini
import hashlib,os,re
os.chdir(os.path.dirname(os.path.abspath(__file__)))
s=open('s25mpc.lua',encoding='utf-8').read();s+='' if s.endswith('\n') else '\n';ini=open('s25mpc.ini').read();v=re.search(r'v(\d\.\d)',s).group(1)
b=open('modele.bat').read().replace('@LUA@',s).replace('@INI@',ini).replace('@V@',v)
for k,x in(('@HL@',s),('@HI@',ini)):b=b.replace(k,hashlib.md5(x.encode()).hexdigest())
open('../INSTALLER-SCRIPT-MPC.bat','w',newline='',encoding='utf-8').write(b.replace('\n','\r\n'));print('script',v)
