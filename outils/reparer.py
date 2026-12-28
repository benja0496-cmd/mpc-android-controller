import os
s=r'''@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Associe le telephone a la MPC, sans passer par la liste de la MPC.
echo Les autres appareils ne sont pas touches.
echo.
echo AVANT de continuer :
echo  1. Telephone : reglages Bluetooth, dissocie la MPC si elle y est.
echo  2. Ouvre l'application, touche la case en haut a droite, et laisse cette page a l'ecran.
echo  3. MPC : ouvre la page Bluetooth et laisse-la a l'ecran, Bluetooth allume.
echo.
echo Pairs the phone with the MPC. Other devices are not changed. BEFORE you continue:
echo  1. Phone: Bluetooth settings, unpair the MPC if it is there.
echo  2. Open the app, touch the box at the top right, and leave that page open.
echo  3. MPC: open the Bluetooth page and leave it open, Bluetooth on.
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
ssh -o StrictHostKeyChecking=accept-new root@%IP% "export N64=%N64%; tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/reparer-bt.sh; sh /tmp/reparer-bt.sh < /dev/null; rm -f /tmp/reparer-bt.sh" < "%~f0" > resultat-bluetooth.txt
if errorlevel 1 echo Pas reussi : le detail est dans le fichier resultat, a cote de ce .bat. NE PAS le publier : il peut contenir des cles Bluetooth. / Failed: details are in the result file next to this .bat. DO NOT post it, it can contain Bluetooth keys.
echo.
:fin
pause
exit /b
#DEBUT
exec 3>&2 2>&1
dec64() { if which base64 >/dev/null 2>&1; then base64 -d; else openssl base64 -d -A; fi; }
NOM=$(printf %s "$N64" | dec64); case "$NOM" in ""|*,*) echo "Nom de telephone vide ou avec une virgule : rien de change."; exit 1;; esac
echo "REPARER 2"; date
H=/org/bluez/hci0; MIDI=03b80e5a
prop() { busctl --system get-property org.bluez $1 org.bluez.Device1 $2 2>/dev/null; }
appel() { busctl --system --timeout=45 call org.bluez $1 org.bluez.Device1 $2; }
liste() { busctl --system tree --list org.bluez 2>/dev/null | grep -E "^$H/dev_[0-9A-F_]{17}\$"; }
etat() { echo "$(date +%T) $1 : nom=$(prop $1 Alias) paired=$(prop $1 Paired) connected=$(prop $1 Connected) uuids=$(prop $1 UUIDs)"; }
midi() { case "$(prop $1 UUIDs)" in *$MIDI*) return 0;; esac; return 1; }
vrai() { [ "$(prop $1 $2)" = "b true" ]; }
F=$H/aucun; for d in $(liste); do case "$(prop $d Alias)" in *"$NOM"*) vrai $d Paired && F=$d;; esac; done
btmon -t > /tmp/ecoute-bt.txt 2>&1 &
M=$!
fin() {
  kill $M 2>/dev/null; wait $M 2>/dev/null
  echo "--- tous"; for d in $(liste); do etat $d; done
  echo "--- ports"; grep -E '^Client' /proc/asound/seq/clients
  echo "--- journal"; journalctl -b --no-pager | grep -i -E "s25mpc|bluetoothd" | tail -n 60
  echo "--- trames"; tail -n 40000 /tmp/ecoute-bt.txt; rm -f /tmp/ecoute-bt.txt; echo "=== FIN $1 ==="
  exit $1
}
trap 'kill $M 2>/dev/null; rm -f /tmp/ecoute-bt.txt; exit 1' HUP TERM INT PIPE
echo "--- depart"; for d in $(liste); do etat $d; done
[ "$(busctl --system get-property org.bluez $H org.bluez.Adapter1 Powered)" = "b true" ] || { echo "ADAPTATEUR ETEINT"; echo "  Le Bluetooth de la MPC est eteint : allume-le, puis relance. / MPC Bluetooth is off: turn it on, then try again." >&3; fin 1; }
# 1. deja associe, mais sans MIDI : s'y connecter pour que la MPC le relise
if vrai $F Paired; then
  if ! midi $F; then
    echo "--- essai par simple connexion"; echo "  Telephone connu sans MIDI : j'essaie de le faire relire..." >&3
    appel $F Connect; i=0
    while [ $i -lt 35 ] && ! midi $F; do sleep 1; i=$((i+1)); done; etat $F
  fi
  if midi $F; then
    vrai $F Connected || appel $F Connect; sleep 3; etat $F
    if vrai $F Connected; then echo "REUSSI PAR CONNEXION"; echo "  REUSSI : telephone connecte, avec le MIDI. / DONE: phone connected, with MIDI." >&3; fin 0; fi
  fi
  echo "--- on repart de zero"; busctl --system call org.bluez $H org.bluez.Adapter1 RemoveDevice o $F && echo "EFFACE"
fi
# 2. attendre qu'il apparaisse avec le MIDI, puis l'associer d'ici
echo "" >&3; echo "  J'attends le telephone (90 secondes au plus)... / Waiting for the phone (90 seconds at most)..." >&3
i=0; T=
while [ $i -lt 90 ] && [ -z "$T" ]; do
  for d in $(liste); do case "$(prop $d Alias)" in *"$NOM"*) midi $d && T=$d;; esac; done
  [ -n "$T" ] || { sleep 1; i=$((i+1)); }
done
[ -n "$T" ] || { echo "PAS VU"; echo "  Telephone pas vu. L'application est-elle ouverte, sur la page Connecte ? / Phone not seen. Is the app open, on the Connected page?" >&3; fin 1; }
etat $T
echo "  Telephone trouve. ACCEPTE la demande d'association sur le telephone ! / Phone found. ACCEPT the pairing request on it!" >&3
appel $T Pair && echo "ASSOCIATION OK" || echo "ASSOCIATION RATEE"
sleep 2; N=; for d in $T $F; do vrai $d Paired && N=$d; done; echo "apres association : $N"
[ -n "$N" ] || { echo "  Association refusee. Dissocie la MPC sur le telephone, puis relance. / Pairing refused. Unpair the MPC on the phone, then try again." >&3; fin 1; }
busctl --system set-property org.bluez $N org.bluez.Device1 Trusted b true
vrai $N Connected || appel $N Connect
i=0; while [ $i -lt 30 ] && ! { midi $N && vrai $N Connected; }; do sleep 1; i=$((i+1)); done; etat $N
if midi $N && vrai $N Connected; then sleep 3; echo "REUSSI PAR ASSOCIATION"; echo "  REUSSI : telephone associe et connecte, avec le MIDI. / DONE: phone paired and connected, with MIDI." >&3; fin 0; fi
echo "INCOMPLET"; echo "  Associe, mais le MIDI n'est pas la." >&3; fin 1
'''
open(os.path.dirname(os.path.abspath(__file__))+'/../REPARER-BLUETOOTH.bat','w',newline='').write(s.replace('\n','\r\n'))
