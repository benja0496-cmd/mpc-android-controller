#!/bin/sh
# Lance l'assistant de reconnexion du telephone. Appele par Addin Restore a chaque demarrage (ADDIN_BOOT), ou a la main.
D=$(cd "$(dirname "$0")" && pwd); U=s25-bluetooth
[ "$1" = marche ] && exec "$D/lien" "$(cat "$D/telephone.txt")" >> "$D/journal.txt" 2>&1
if systemctl is-active --quiet $U && [ "$1" = boot ]; then exit 0; fi
systemctl stop $U 2>/dev/null; systemctl reset-failed $U 2>/dev/null
[ "$1" = arret ] && exit 0
[ "$( [ -f "$D/journal.txt" ] && wc -c < "$D/journal.txt" || echo 0)" -gt 100000 ] && mv "$D/journal.txt" "$D/journal-ancien.txt"
exec systemd-run --quiet --unit=$U --property=Restart=always --property=RestartSec=10 --property=Nice=10 --property=MemoryMax=32M \
  /bin/sh "$D/lien.sh" marche
