@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"
echo Installe sur la MPC le script de l'application Android, dans Devices/S25MPC.
echo Les reglages de la MPC ne sont pas touches.
echo MPC allumee et sur le Wi-Fi. Sauvegarde ton projet avant.
echo.
echo Installs the Android app's script on the MPC. MPC settings are not changed.
echo MPC on and on the Wi-Fi. Save your project first.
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
ssh -o StrictHostKeyChecking=accept-new root@%IP% "export N64=%N64%; tr -d '\r' | sed '1,/^#DEBUT/d' > /tmp/s25mpc.sh; sh /tmp/s25mpc.sh < /dev/null" < "%~f0"
if errorlevel 1 (echo ECHEC : rien n est installe. / FAILED: nothing was installed.) else (echo Eteins puis rallume maintenant la MPC. / Now turn the MPC off and on.)
echo.
:fin
pause
exit /b
#DEBUT
dec64() { if which base64 >/dev/null 2>&1; then base64 -d; else openssl base64 -d -A; fi; }
NOM=$(printf %s "$N64" | dec64); case "$NOM" in ""|*,*) echo "Nom de telephone vide ou avec une virgule : rien de change."; exit 1;; esac
D="${D:-/nvme/MPC Documents/Devices}"
[ -d "$D" ] || { echo "Dossier Devices introuvable : rien de change."; exit 1; }
mkdir -p "$D/S25MPC" && cd "$D/S25MPC" || exit 1
cat > lua.neuf <<'FIN_LUA'
@LUA@FIN_LUA
cat > ini.neuf <<'FIN_INI'
@INI@FIN_INI
[ "$(md5sum < lua.neuf | cut -c1-32)" = @HL@ ] && [ "$(md5sum < ini.neuf | cut -c1-32)" = @HI@ ] || { echo "Copie abimee : rien n'est installe."; exit 1; }
N="$NOM" awk '{ r = ""; while ((i = index($0, "@NOM@"))) { r = r substr($0, 1, i-1) ENVIRON["N"]; $0 = substr($0, i+5) } print r $0 }' ini.neuf > ini.pret && [ -s ini.pret ] || { echo "Nom impossible a ecrire : rien n'est installe."; exit 1; }
rm -f ini.neuf; mv lua.neuf s25mpc.lua && mv ini.pret s25mpc.ini && sync || exit 1
echo "OK : script @V@ du telephone installe."
