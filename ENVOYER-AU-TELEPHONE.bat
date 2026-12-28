@echo off
title Envoyer la mise a jour au telephone
set "MOI=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t=[IO.File]::ReadAllText($env:MOI,[Text.Encoding]::UTF8); Invoke-Expression $t.Substring($t.LastIndexOf('#SCRIPT'))"
echo.
pause
exit /b
#SCRIPT
$ErrorActionPreference='Stop'; $port=8766
$dossier=[IO.Path]::GetDirectoryName($env:MOI)
$apk=Get-ChildItem -LiteralPath $dossier -Filter 'MPC-Controleur-*.apk' | Sort-Object { [version]($_.BaseName -replace '^MPC-Controleur-','') } | Select-Object -Last 1
if(-not $apk){ Write-Host 'Aucun fichier MPC-Controleur-x.x.apk a cote de ce .bat.'; return }
Write-Host ('Version a envoyer : ' + $apk.Name)
Write-Host 'Sur le telephone : case Connecte en haut a droite, puis MISE A JOUR. Laisse la fenetre ouverte.'
Write-Host ''
function Trouve($ips){
  $l=@(foreach($ip in $ips){ $c=New-Object Net.Sockets.TcpClient; try{ [pscustomobject]@{ip=$ip;c=$c;t=$c.ConnectAsync($ip,$port)} }catch{ $c.Close() } })
  $fin=(Get-Date).AddMilliseconds(2500)
  while((Get-Date) -lt $fin -and -not ($l | Where-Object { $_.c.Connected })){ Start-Sleep -Milliseconds 50 }
  $ok=@($l | Where-Object { $_.c.Connected } | ForEach-Object { $_.ip }); foreach($x in $l){ try{ $x.c.Close() }catch{} }
  foreach($ip in $ok){ try{ $w=[Net.WebRequest]::Create("http://${ip}:$port/"); $w.Proxy=$null; $w.Timeout=4000; $s=$w.GetResponse(); $r=(New-Object IO.StreamReader($s.GetResponseStream())).ReadToEnd().Trim(); $s.Close(); if($r -like 'MPC-CONTROLEUR*'){ return [pscustomobject]@{ip=$ip;v=$r} } }catch{} }
}
$bases=@([Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces() | Where-Object { $_.OperationalStatus -eq 'Up' } | ForEach-Object { $_.GetIPProperties().UnicastAddresses } | ForEach-Object { $_.Address.ToString() } | Where-Object { $_ -match '^(192\.168\.|10\.|172\.(1[6-9]|2\d|3[01])\.)\d' -and $_ -match '^\d+\.\d+\.\d+\.\d+$' } | ForEach-Object { $_ -replace '\.\d+$','' } | Select-Object -Unique)
$tel=$null
for($n=0;$n -lt 10 -and -not $tel;$n++){ Write-Host '  Je cherche le telephone...'; foreach($b in $bases){ if(-not $tel){ $tel=Trouve (1..254 | ForEach-Object { "$b.$_" }) } } }
while(-not $tel){ $ip=(Read-Host 'Pas trouve. Tape l''adresse affichee sur le telephone (vide = abandonner)').Trim(); if(-not $ip){ return }; $tel=Trouve @($ip) }
Write-Host ('Telephone trouve : ' + $tel.ip + '   version actuelle : ' + ($tel.v -replace 'MPC-CONTROLEUR ',''))
Write-Host 'Envoi...'
$w=[Net.WebRequest]::Create("http://$($tel.ip):$port/apk"); $w.Method='PUT'; $w.Proxy=$null; $w.Timeout=120000; $w.AllowWriteStreamBuffering=$false; $w.ServicePoint.Expect100Continue=$false
$b=[IO.File]::ReadAllBytes($apk.FullName); $w.ContentLength=$b.Length
try{ $o=$w.GetRequestStream(); $o.Write($b,0,$b.Length); $o.Close(); $s=$w.GetResponse() }catch{ $e=$_.Exception; while($e -and -not ($e -is [Net.WebException])){ $e=$e.InnerException }; if($e -and $e.Response){ $s=$e.Response }else{ Write-Host ('ECHEC : ' + $_.Exception.Message); return } }
Write-Host (New-Object IO.StreamReader($s.GetResponseStream())).ReadToEnd().Trim()
