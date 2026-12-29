# fabrique NAVIGATEUR-MPC.bat : script MPC + serveur
import base64,hashlib,os,re
os.chdir(os.path.dirname(os.path.abspath(__file__)))
lua=open('../mpc/s25mpc.lua',encoding='utf-8').read().replace('s25mpc','mpcweb').replace('Telephone S25, copie','Navigateur, copie').replace('"S25','"WEB');lua+='' if lua.endswith('\n') else '\n'
open('mpcweb.lua','w',encoding='utf-8',newline='').write(lua)
ini='[info]\n; Script MPC pour MPC Navigateur\ndevice=MPC Navigateur\nmanufacturer=DIY\ninput=MPC Navigateur\noutput=MPC Navigateur\nscript=mpcweb.lua\nscriptVersion=1.0\n'
b=open('serveur','rb').read();m=lambda x:hashlib.md5(x).hexdigest()
s=r'''@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Installe sur la MPC le controleur dans le navigateur : telephone, tablette ou ordinateur, sans application.
echo Le Bluetooth, l'application Android et les reglages de la MPC ne sont pas touches.
echo Il faut Addin Restore 1.3.0 ou plus recent sur la MPC, sinon la page s'arrete au redemarrage.
echo MPC allumee et sur le Wi-Fi, sans musique en cours. Sauvegarde ton projet avant.
echo.
echo Installs the browser version on the MPC: phone, tablet or computer, no app needed.
echo Bluetooth, the Android app and the MPC settings are not changed.
echo Addin Restore 1.3.0 or later is needed on the MPC, or the page stops at the next restart.
echo MPC on and on the Wi-Fi, no music playing. Save your project first.
echo.
set "IP="
if exist adresse-mpc.txt set /p IP=<adresse-mpc.txt
if defined IP echo Adresse de la MPC, Entree pour garder / MPC address, Enter to keep : !IP!
if not defined IP echo Adresse de la MPC sur le Wi-Fi / MPC address on the Wi-Fi, ex. 192.168.1.50
set /p "IP=> "
if not defined IP goto fin
>adresse-mpc.txt echo !IP!
echo.
echo Mot de passe de la MPC, compte root en SSH / MPC password, root account over SSH
echo.
ssh -o StrictHostKeyChecking=accept-new root@%IP% "tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/mpc-nav.sh; sh /tmp/mpc-nav.sh < /dev/null; r=$?; rm -f /tmp/mpc-nav.sh; exit $r" < "%~f0" > resultat-navigateur.txt
if errorlevel 1 goto rate
echo.
echo Eteins puis rallume la MPC, attends une minute, puis ouvre / Turn the MPC off and on, wait a minute, then open :
echo   http://%IP%:6741
echo MPC, Preferences / MIDI : active "MPC Navigateur" / enable "MPC Navigateur"
goto fin
:rate
echo.
echo ECHEC : details dans resultat-navigateur.txt / FAILED: details in resultat-navigateur.txt
:fin
echo.
pause
exit /b
#DEBUT
exec 3>&2 2>&1
R=${RACINE:-}; A="$R/data/mpc-addins/mpc-navigateur"; V="$R/nvme/MPC Documents/Devices"; echo "NAVIGATEUR 1"; date
rate() { echo "ECHEC : $1"; echo "  ECHEC : $1" >&3; exit 1; }
[ -d "$R/data" ] && [ -d "$V" ] || rate "dossiers de la MPC introuvables, rien n'est change. / MPC folders not found, nothing changed."
which systemd-run >/dev/null || rate "systemd-run absent, rien n'est change."
T="$A.neuf"; mkdir -p "$T" "$A" "$V/MPCWEB" || rate "impossible d'ecrire sur la MPC. / cannot write on the MPC."
if which base64 >/dev/null; then d="base64 -d"; else d="openssl base64 -d"; fi
$d > "$T/serveur" <<'FIN_B'
@B@FIN_B
cat > "$T/web.sh" <<'FIN_S'
@S@FIN_S
cat > "$T/mpcweb.lua" <<'FIN_L'
@L@FIN_L
cat > "$T/mpcweb.ini" <<'FIN_I'
@I@FIN_I
cat > "$T/addin.manifest" <<'FIN_M'
ADDIN_ID=mpc-navigateur
ADDIN_NAME="MPC Navigateur ABRACADABJA"
ADDIN_BOOT=web.sh
FIN_M
cat > "$T/install.sh" <<'FIN_C'
#!/bin/sh
# Pour la cle USB autorun
exec sh "$(dirname "$0")/web.sh" boot
FIN_C
cat > "$T/retirer.sh" <<'FIN_R'
#!/bin/sh
# Retire tout : sh /data/mpc-addins/mpc-navigateur/retirer.sh
A=/data/mpc-addins/mpc-navigateur; sh $A/web.sh arret; rm -rf $A "/nvme/MPC Documents/Devices/MPCWEB"; echo "MPC Navigateur retire. Redemarre la MPC."
FIN_R
c() { md5sum < "$T/$1" | cut -c1-32; }
[ "$(c serveur)" = @HB@ ] && [ "$(c mpcweb.lua)" = @HL@ ] || { rm -rf "$T"; rate "copie abimee, rien n'est installe. / damaged copy, nothing installed."; }
chmod 755 "$T/serveur" "$T"/*.sh
[ -f "$A/web.sh" ] && sh "$A/web.sh" arret
for f in mpcweb.lua mpcweb.ini; do mv "$T/$f" "$V/MPCWEB/$f" || rate "copie impossible : $f"; done
for f in serveur web.sh install.sh retirer.sh addin.manifest; do mv "$T/$f" "$A/$f" || rate "copie impossible : $f"; done
rmdir "$T"; sync
sh "$A/web.sh"; sleep 4
echo "--- service"; systemctl status mpc-navigateur --no-pager | head -n 12
echo "--- journal"; tail -n 20 "$A/journal.txt"
echo "--- port"; grep -A3 'MPC Navigateur' "$R/proc/asound/seq/clients"
echo "--- addin restore"; B=; for d in /nvme /sdcard /storage /data/UserData; do f="$R$d/MPC Documents/Devices/Addin Restore/addin_restore.so"; [ -f "$f" ] && grep -q "boot hook" "$f" && B=1; done; echo "demarrage auto : ${B:-non}"
systemctl is-active --quiet mpc-navigateur || rate "le serveur ne demarre pas. / the server does not start."
[ -n "$B" ] || echo "  Attention : Addin Restore 1.3.0 absent, la page s'arretera au redemarrage. / Addin Restore 1.3.0 missing: the page stops at the next restart." >&3
echo "INSTALLE"; echo "  REUSSI : le serveur tourne. / OK: the server is running." >&3
'''
for k,v in(('@B@',base64.encodebytes(b).decode()),('@S@',open('web.sh').read()),('@L@',lua),('@I@',ini),('@HB@',m(b)),('@HL@',m(lua.encode()))):s=s.replace(k,v)
open('../NAVIGATEUR-MPC.bat','w',newline='',encoding='utf-8').write(s.replace('\n','\r\n'));print('NAVIGATEUR-MPC.bat',len(s)//1024,'Ko')
