#!/bin/bash
# Paquets : aapt apksigner dalvik-exchange libandroid-23-java zipalign, un JDK, et pip install ziglang
set -e; cd "$(dirname "$0")"; unset JAVA_TOOL_OPTIONS
V=1.9; A=/usr/lib/android-sdk/platforms/android-23/android.jar; rm -rf b; mkdir -p b/c
aapt package -f -M AndroidManifest.xml -S res -I $A --min-sdk-version 23 --target-sdk-version 33 -0 arsc -F b/a.apk
aapt package -f -m -J b -M AndroidManifest.xml -S res -I $A
javac -Xlint:-options -encoding UTF-8 -source 8 -target 8 -bootclasspath $A -d b/c b/be/abracadabja/mpc/R.java src/be/abracadabja/mpc/*.java
dalvik-exchange --dex --min-sdk-version=23 --output=b/classes.dex b/c
(cd c && python3 langue.py && python3 porter.py)
mkdir -p lib/arm64-v8a; python3 -m ziglang cc -target aarch64-linux-musl -mcpu=cortex_a55 -O2 -s -static -Wl,-z,max-page-size=16384 -Wno-everything c/moteur.c -o lib/arm64-v8a/libmoteur.so -lm
(cd b && mkdir -p lib && cp -r ../lib/arm64-v8a lib/ && aapt add a.apk classes.dex lib/arm64-v8a/libmoteur.so >/dev/null)
zipalign -f 4 b/a.apk b/z.apk
[ -f cle/abracadabja.jks ] || { mkdir -p cle; keytool -genkeypair -keystore cle/abracadabja.jks -storepass abracadabja -alias abracadabja -keyalg RSA -keysize 3072 -validity 20000 -dname "CN=ABRACADABJA"; }
apksigner sign --ks cle/abracadabja.jks --ks-pass pass:abracadabja --min-sdk-version 23 --out "MPC-Controleur-$V.apk" b/z.apk
rm -f ./*.idsig; apksigner verify -v --min-sdk-version 23 "MPC-Controleur-$V.apk" | head -5
zipalign -c -v 4 "MPC-Controleur-$V.apk" | grep -E 'arsc|classes|Verif'
