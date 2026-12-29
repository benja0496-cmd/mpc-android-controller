# MPC Android Controller

**Your phone as a touch controller for the Akai MPC Live III: an Android app over Bluetooth MIDI, or a web page over Wi-Fi for any phone, tablet or computer.**

Launch clips, mix 8 or 16 tracks, turn the Q-Links, change views and drive the transport from an Android phone. The names, colours and values come from your project, live.

**[⬇ Download version 1.9](https://github.com/benja0496-cmd/mpc-android-controller/raw/main/download/MPC-Android-Controller-1.9.zip)** (Android app + Windows installers for the MPC)

By **ABRACADABJA**. The app is in English and French. [Version française plus bas](#en-français).

| | |
| --- | --- |
| ![Clips](captures/clips.png) | ![Mixer, 8 tracks](captures/mixeur-8.png) |
| ![Mixer, 16 tracks](captures/mixeur-16.png) | ![Q-Link](captures/q-link.png) |
| ![Q-Link mode](captures/q-link-mode.png) | ![Views, colour icons](captures/views.png) |
| ![Phone sensors](captures/capteurs.png) | ![MPC screen](captures/ecran.png) |

*Rendered previews with a made-up project.*

## What it does

- **Clips:** 8 or 16 tracks, launch, stop, create, select, delete.
- **Mixer:** 8 or 16 faders (volume, pan, sends), with Mute, Solo and Rec on every track.
- **Q-Link:** 8 or 16 encoders with their real names and values.
- **Q-Link mode in one touch (new in 1.9):** Screen, Project 1, Project 2, Track, Pad Scene, Pad Param. [Needs a one-time setup](#q-link-mode).
- **Three icon styles:** drawings, symbols, colour (new in 1.9).
- **Views and transport:** open the MPC's pages, play, stop, record, loop, tempo.
- **MPC screen:** the MPC's own screen on the phone over Wi-Fi, touch included, with shortcuts around it.
- **MIDI pages:** sliders, buttons, XY pad, encoders, plus four pages of encoders to rename. Made for MIDI Learn.
- **Phone sensors:** tilt, turn, light, proximity and shake send CCs.
- **English or French:** follows the phone's language, or choose on the « Connected » page.
- **Browser version (new):** the same pages in a web browser, nothing to install on the phone, tablet or computer. [How to install it](#browser-version).
- **Manual inside the app:** « Connected » > MANUAL, for the gestures you would not guess.

## What you need

- An MPC Live III on MPC OS 3.11, with SSH access as root.
- An Android phone (Android 6 or later, 64-bit) that can act as a Bluetooth peripheral.
- A Windows PC for the installers.
- For automatic reconnection only: *Addin Restore* 1.3.0 or later, from [Open MPC](https://github.com/open-mpc/mpc-vst-plugins).

**Tested on one setup only:** a Samsung Galaxy S25 and an MPC Live III. Other phones and other MPC models are untested. The installers were made generic for this release (they ask for your phone's name and the MPC's address); that part has only been tested in simulation. Try it on a project you don't care about first, and please report what you find.

## Install

1. Unzip the download on the PC. Save your project on the MPC.
2. MPC on and on the Wi-Fi: run `INSTALLER-SCRIPT-MPC.bat`. Type the MPC's address, then your phone's **exact Bluetooth name**. The name must not contain a comma.
3. Turn the MPC off.
4. Install the APK on the phone, open it, and accept the Bluetooth permission.
5. Turn the MPC on, open its Bluetooth page and connect the phone.
6. On the MPC, Preferences > MIDI: enable the phone's port.
7. Optional: run `BLUETOOTH-AUTO.bat`, so the MPC reconnects to the phone by itself.

### Q-Link mode

The « Q-LINK MODE » button on the Q-LINK page does nothing until both of these are done:

1. On the MPC, Preferences > MIDI: **enable Control on the phone's port**, not only the port itself.
2. Once only: save your project, then run `REGLER-MODE-QLINK.bat`. It links the button to the MPC's « Q-Link Mode » MIDI Learn function and restarts the MPC. It changes two entries, « Q-Link Mode » and function 84, in the MIDI Learn files and keeps the originals in `MPC Documents/sauvegarde-midi-learn`.

The MPC's MIDI Learn reaches these six modes only. Volume, pan and sends are on the MIXER page, FADER button.

### If it does not connect

If the MPC does not see the phone, or connects without MIDI, run `REPARER-BLUETOOTH.bat`. **Do not post its result file:** it can contain Bluetooth keys.

To update later, touch « Connected » > UPDATE on the phone, then run `ENVOYER-AU-TELEPHONE.bat` on the PC. The phone accepts files only while that window is open, only from the local network, and only with the same signature.

## Browser version

The same controller as a web page served by the MPC itself: clips, mixer, Q-Links, views, transport and MIDI pages. It does not use Bluetooth and works with or without the Android app. The MPC's screen and the phone's sensors are in the Android app only.

You need *Addin Restore* 1.3.0 or later on the MPC (from [Open MPC](https://github.com/open-mpc/mpc-vst-plugins)). Without it, the page stops working at the next restart.

1. Save your project. MPC on and on the Wi-Fi: run `NAVIGATEUR-MPC.bat` and type the MPC's address.
2. Turn the MPC off and on, then wait a minute.
3. On the MPC, Preferences > MIDI: enable « MPC Navigateur », and **Control** on that port too for the Q-LINK MODE button.
4. On a device on the same Wi-Fi, open `http://` + the MPC's address + `:6741`, for example `http://192.168.1.50:6741`.

One device at a time: the last one opened takes control. **There is no password:** anyone on the same local network can open the page, so use it on a network you trust.

## Remove

- Browser version: `sh /data/mpc-addins/mpc-navigateur/retirer.sh` on the MPC, then restart it.

- App: uninstall it from the phone.
- MPC script: delete the `S25MPC` folder in `MPC Documents/Devices`.
- Reconnection helper: `sh /data/mpc-addins/s25-bluetooth/retirer.sh` on the MPC.

## Build

`construire.sh` builds the APK on Linux (the packages it needs are listed at the top) and makes its own signing key. An APK signed with another key cannot update the published one: uninstall it first. The drawing engine is in C (`c/`), the Android part in Java (`src/`), the MPC script in Lua (`mpc/`). For the browser version, run `construire.sh` first, then `web/construire.sh` and `web/fabriquer.py`: the same engine becomes WebAssembly, served by a small C program on the MPC.

## En français

**Votre téléphone Android devient un contrôleur tactile pour la MPC Live III, en Bluetooth MIDI.** Clips, mixeur 8 ou 16 pistes avec Mute, Solo et Rec, Q-Link, vues, lecture, écran de la MPC à distance, pages MIDI et capteurs du téléphone. L'application est en français et en anglais, au choix dans la page « Connecté ». Le manuel est dedans : « Connecté » > MANUEL.

**[⬇ Télécharger la version 1.9](https://github.com/benja0496-cmd/mpc-android-controller/raw/main/download/MPC-Android-Controller-1.9.zip)**

1. Décompressez l'archive sur le PC. Enregistrez votre projet sur la MPC.
2. MPC allumée et sur le Wi-Fi : lancez `INSTALLER-SCRIPT-MPC.bat`. Donnez l'adresse de la MPC, puis le **nom Bluetooth exact** du téléphone, sans virgule.
3. Éteignez la MPC.
4. Installez l'APK sur le téléphone, ouvrez-le et acceptez l'autorisation Bluetooth.
5. Rallumez la MPC, ouvrez sa page Bluetooth et connectez le téléphone.
6. Sur la MPC, Préférences > MIDI : activez le port du téléphone.
7. En option : `BLUETOOTH-AUTO.bat`, pour que la MPC se reconnecte toute seule. Il faut Addin Restore 1.3.0 ou plus récent.

**Mode Q-Link (nouveau dans la 1.9).** La touche « MODE Q-LINK » de la page Q-LINK choisit en un toucher Écran, Projet 1, Projet 2, Piste, Scène pads ou Param. pad. Elle ne fait rien tant que ces deux réglages ne sont pas faits :

1. Sur la MPC, Préférences > MIDI : **activez Control sur le port du téléphone**, pas seulement le port.
2. Une seule fois : enregistrez votre projet, puis lancez `REGLER-MODE-QLINK.bat`. Il relie la touche à la fonction MIDI Learn « Q-Link Mode » et redémarre la MPC. Il change deux lignes, « Q-Link Mode » et la fonction 84, et garde les originaux dans `MPC Documents/sauvegarde-midi-learn`.

Volume, pan et sends sont dans la page MIXER, touche FADER.

**Version navigateur (nouveau).** Le même contrôleur dans une page web, en Wi-Fi, sur téléphone, tablette ou ordinateur, sans rien installer dessus. L'écran de la MPC et les capteurs restent réservés à l'application Android. Il faut Addin Restore 1.3.0 ou plus récent sur la MPC, sinon la page s'arrête au redémarrage.

1. Enregistrez votre projet. MPC allumée et sur le Wi-Fi : lancez `NAVIGATEUR-MPC.bat` et donnez l'adresse de la MPC.
2. Éteignez et rallumez la MPC, puis attendez une minute.
3. Sur la MPC, Préférences > MIDI : activez « MPC Navigateur », et aussi **Control** sur ce port pour la touche MODE Q-LINK.
4. Sur le même Wi-Fi, ouvrez `http://` + l'adresse de la MPC + `:6741`, par exemple `http://192.168.1.50:6741`.

Un seul appareil à la fois : le dernier ouvert prend la main. **Il n'y a pas de mot de passe :** toute personne sur le même réseau local peut ouvrir la page.

Essayé seulement avec un Samsung Galaxy S25 et une MPC Live III sous MPC OS 3.11. Les installateurs ont été rendus génériques pour cette version : cette partie n'a été essayée qu'en simulation. Commencez sur un projet sans importance.

## Credits

- Some reconnection and sensor ideas come from [AXiS](https://github.com/sunskiefer/AXiS) by L'Cronx / sunskiefer. The code here is written separately.
- [stb_image and stb_truetype](https://github.com/nothings/stb) (public domain or MIT), [Zstandard](https://github.com/facebook/zstd) (BSD), DejaVu Sans font ([its licence](https://dejavu-fonts.github.io/License.html)).
- Addin Restore, by the Open MPC project, is used by the reconnection helper and is not included here.

MIT licence. Not affiliated with Akai Professional, inMusic or Samsung.
