@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Regle la touche MODE Q-LINK de l'application, puis redemarre la MPC. A faire une seule fois.
echo Change deux lignes des reglages MIDI Learn, "Q-Link Mode" et la fonction 84. Une copie est gardee sur la MPC.
echo AVANT : active Control sur le port du telephone, Preferences / MIDI, et SAUVEGARDE TON PROJET.
echo.
echo Sets up the app's Q-LINK MODE button, then restarts the MPC. Only needed once.
echo Changes two MIDI Learn entries, "Q-Link Mode" and function 84. A backup is kept on the MPC.
echo FIRST: enable Control on the phone's port, Preferences / MIDI, and SAVE YOUR PROJECT.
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
ssh -o StrictHostKeyChecking=accept-new root@%IP% "tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/mode-qlink.sh; sh /tmp/mode-qlink.sh < /dev/null" < "%~f0"
echo.
echo Pas de ligne OK ci-dessus = pas regle. / No OK line above = not set.
echo.
:fin
pause
exit /b
#DEBUT
D="${D:-/nvme/MPC Documents/Midi Learn}"; K="${K:-/nvme/MPC Documents/sauvegarde-midi-learn}"; T="${T:-/tmp}"
finir() { sync; echo "$1"; echo "La MPC redemarre. / The MPC restarts."; ${R:-reboot} </dev/null; exit "$2"; }
cd "$D" || { echo "ECHEC : dossier Midi Learn absent, rien de change. / FAILED: no Midi Learn folder, nothing changed."; exit 1; }
grep -l 'Manufacturer="User"' *.xmm >/dev/null 2>&1 || { echo "Aucun fichier MIDI Learn : active d'abord Control sur le port du telephone. Rien de change."; echo "No MIDI Learn file: enable Control on the phone port first. Nothing changed."; exit 1; }
systemctl stop acvs </dev/null || { echo "ECHEC : MPC pas arretee, rien de change. / FAILED: MPC app not stopped, nothing changed."; exit 1; }
sleep 4
mkdir -p "$K" || finir "ECHEC : sauvegarde impossible, rien de change. / FAILED: no backup possible, nothing changed." 1
n=0; ko=0
for f in *.xmm; do
  [ -f "$f" ] || continue
  grep -q '^.*Manufacturer="User"' "$f" || { echo "ignore : $f"; continue; }
  [ -f "$K/$f" ] || cp "$f" "$K/$f" || { ko=1; continue; }
  sed '/Target_control="40"/,/<\/pairing>/{
s/Mapping_type="[^"]*"/Mapping_type="2"/
s/Mapping_channel="[^"]*"/Mapping_channel="15"/
s/Mapping_data1="[^"]*"/Mapping_data1="119"/
s/Mapping_control="[^"]*"/Mapping_control="7"/
s/Mapping_reverse="[^"]*"/Mapping_reverse="0"/
}
/Target_control="84"/,/<\/pairing>/s/Mapping_control="[^"]*"/Mapping_control="7"/' "$f" > "$T/qlink.xmm"
  sed -n '/Target_control="84"/,/<\/pairing>/p' "$f" > "$T/avant84"; sed -n '/Target_control="84"/,/<\/pairing>/p' "$T/qlink.xmm" > "$T/apres84"
  if grep -q 'Mapping_type="[1-9]"' "$T/avant84"; then echo "NON regle : $f, fonction 84 deja utilisee"; cat "$T/avant84"; ko=1; continue; fi
  grep -q 'Mapping_control="7"' "$T/apres84" || { echo "NON regle : $f, fonction 84 absente"; ko=1; continue; }
  a=$(grep -c '</pairing>' "$f"); b=$(grep -c '</pairing>' "$T/qlink.xmm"); c=$(grep -c 'Mapping_data1="119"' "$T/qlink.xmm")
  if [ "$a" = "$b" ] && [ "$a" -gt 40 ] && [ "$c" -ge 1 ]; then cp "$T/qlink.xmm" "$f" && n=$((n+1)) && echo "regle : $f"; else echo "NON regle : $f ($a $b $c)"; ko=1; fi
done
[ "$n" -gt 0 ] && [ "$ko" = 0 ] && finir "OK : $n fichier(s) regle(s) / file(s) set" 0
finir "ECHEC : reglage incomplet, voir les lignes ci-dessus. / FAILED: incomplete, see the lines above." 1
