# fabrique BLUETOOTH-AUTO.bat a partir de mpc/lien
import base64,hashlib,os
os.chdir(os.path.dirname(os.path.abspath(__file__))+'/../mpc/lien')
lit=lambda f:open(f,'rb').read()
b=lit('lien');t=base64.encodebytes(b).decode()
s=r'''@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Installe sur la MPC l'assistant qui reconnecte le telephone tout seul.
echo Les autres appareils et les reglages de la MPC ne sont pas touches.
echo MPC allumee et sur le Wi-Fi. Le relancer met l'assistant a jour.
echo.
echo Installs the helper that reconnects the phone by itself. Other devices and MPC settings are not changed.
echo MPC on and on the Wi-Fi. Run it again to update.
echo.
set "IP="
if exist adresse-mpc.txt set /p IP=<adresse-mpc.txt
if defined IP echo Adresse de la MPC, Entree pour garder / MPC address, Enter to keep : !IP!
if not defined IP echo Adresse de la MPC sur le Wi-Fi / MPC address on the Wi-Fi, ex. 192.168.1.50
set /p "IP=> "
if not defined IP goto fin
>adresse-mpc.txt echo !IP!
set "NOM="
if exist nom-telephone.txt set /p NOM=<nom-telephone.txt
if defined NOM echo Nom Bluetooth du telephone, Entree pour garder / Phone Bluetooth name, Enter to keep : !NOM!
if not defined NOM echo Nom Bluetooth du telephone, exactement comme dans les reglages Android
echo Phone Bluetooth name, exactly as in the Android settings
set /p "NOM=> "
if not defined NOM goto fin
>nom-telephone.txt echo !NOM!
set "N64="
for /f %%A in ('powershell -NoProfile -Command "[Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($env:NOM.Trim()))"') do set "N64=%%A"
if not defined N64 goto fin
echo.
echo Mot de passe de la MPC, compte root en SSH / MPC password, root account over SSH
echo.
ssh -o StrictHostKeyChecking=accept-new root@%IP% "export N64=%N64%; tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/bt-auto.sh; sh /tmp/bt-auto.sh < /dev/null; r=$?; rm -f /tmp/bt-auto.sh; exit $r" < "%~f0" > resultat-bluetooth-auto.txt
if errorlevel 1 echo Pas reussi : le detail est dans le fichier resultat, a cote de ce .bat. NE PAS le publier : il peut contenir des cles Bluetooth. / Failed: details are in the result file next to this .bat. DO NOT post it, it can contain Bluetooth keys.
echo.
:fin
pause
exit /b
#DEBUT
exec 3>&2 2>&1
dec64() { if which base64 >/dev/null 2>&1; then base64 -d; else openssl base64 -d -A; fi; }
NOM=$(printf %s "$N64" | dec64); case "$NOM" in ""|*,*) echo "Nom de telephone vide ou avec une virgule : rien de change."; exit 1;; esac
R=${RACINE:-}; A="$R/data/mpc-addins/s25-bluetooth"; echo "BLUETOOTH AUTO 1"; date
rate() { echo "ECHEC : $1"; echo "  ECHEC : $1" >&3; exit 1; }
[ -d "$R/data" ] || rate "dossier /data introuvable, rien n'est change."
which systemd-run >/dev/null || rate "systemd-run absent, rien n'est change."
T="$A.neuf"; mkdir -p "$T" "$A" || rate "impossible d'ecrire dans /data."
if which base64 >/dev/null 2>&1; then d="base64 -d"; else d="openssl base64 -d"; fi
$d > "$T/lien" <<'FIN_B'
@B@FIN_B
cat > "$T/lien.sh" <<'FIN_S'
@S@FIN_S
cat > "$T/install.sh" <<'FIN_I'
@I@FIN_I
cat > "$T/addin.manifest" <<'FIN_M'
@M@FIN_M
cat > "$T/retirer.sh" <<'FIN_R'
#!/bin/sh
# Retire l'assistant : sh /data/mpc-addins/s25-bluetooth/retirer.sh
A=/data/mpc-addins/s25-bluetooth; sh $A/lien.sh arret; rm -rf $A; echo "Assistant retire."
FIN_R
printf '%s\n' "$NOM" > "$T/telephone.txt"
[ "$(md5sum < "$T/lien" | cut -c1-32)" = @H@ ] || { rm -rf "$T"; rate "copie abimee, rien n'est installe."; }
chmod 755 "$T/lien" "$T"/*.sh
[ -f "$A/lien.sh" ] && sh "$A/lien.sh" arret
for f in lien lien.sh install.sh retirer.sh addin.manifest telephone.txt; do mv "$T/$f" "$A/$f" || rate "copie impossible : $f"; done
rmdir "$T"; sync
sh "$A/lien.sh"; sleep 6
echo "--- service"; systemctl status s25-bluetooth --no-pager | head -n 12
echo "--- journal"; tail -n 20 "$A/journal.txt"
echo "--- addin restore"; B=; for d in /nvme /sdcard /storage /data/UserData; do f="$R$d/MPC Documents/Devices/Addin Restore/addin_restore.so"; [ -f "$f" ] && { ls -la "$f"; grep -q "boot hook" "$f" && B=1; }; done; cat "$R/tmp/addin-restore.log"
systemctl is-active --quiet s25-bluetooth || rate "l'assistant ne demarre pas."
if [ -n "$B" ]; then echo "INSTALLE"; echo "  REUSSI : l'assistant tourne, et il se relancera a chaque demarrage de la MPC. / DONE: the helper is running and will start with the MPC." >&3; exit 0; fi
echo "INSTALLE SANS DEMARRAGE AUTO"; echo "  L'assistant tourne, mais Addin Restore est absent ou trop ancien : il ne se relancera pas tout seul. / The helper is running, but Addin Restore is missing or too old: it will not start by itself." >&3; exit 1
'''
for k,v in(('@B@',t),('@S@',lit('lien.sh').decode()),('@I@',lit('install.sh').decode()),('@M@',lit('addin.manifest').decode()),('@H@',hashlib.md5(b).hexdigest())):s=s.replace(k,v)
open('../../BLUETOOTH-AUTO.bat','w',newline='').write(s.replace('\n','\r\n'))
