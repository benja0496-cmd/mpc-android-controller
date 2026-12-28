# MPC Android Controller

**Your phone as a touch controller for the Akai MPC Live III, over Bluetooth MIDI.**

Launch clips, mix 8 or 16 tracks, turn the Q-Links, change views and drive the transport from an Android phone. The names, colours and values come from your project, live.

**[⬇ Download version 1.8](https://github.com/benja0496-cmd/mpc-android-controller/raw/main/download/MPC-Android-Controller-1.8.zip)** (Android app + Windows installers for the MPC)

By **ABRACADABJA**. The app is in English and French. [Version française plus bas](#en-français).

| | |
| --- | --- |
| ![Clips](captures/clips.png) | ![Mixer, 8 tracks](captures/mixeur-8.png) |
| ![Mixer, 16 tracks](captures/mixeur-16.png) | ![Q-Link](captures/q-link.png) |
| ![Phone sensors](captures/capteurs.png) | ![MPC screen](captures/ecran.png) |

*Rendered previews with a made-up project.*

## What it does

- **Clips:** 8 or 16 tracks, launch, stop, create, select, delete.
- **Mixer:** 8 or 16 faders (volume, pan, sends), with Mute, Solo and Rec on every track.
- **Q-Link:** 8 or 16 encoders with their real names and values.
- **Views and transport:** open the MPC's pages, play, stop, record, loop, tempo.
- **MPC screen:** the MPC's own screen on the phone over Wi-Fi, touch included, with shortcuts around it.
- **MIDI pages:** sliders, buttons, XY pad, encoders, plus four pages of encoders to rename. Made for MIDI Learn.
- **Phone sensors:** tilt, turn, light, proximity and shake send CCs.
- **English or French:** follows the phone's language, or choose on the « Connected » page.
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

If the MPC does not see the phone, or connects without MIDI, run `REPARER-BLUETOOTH.bat`. **Do not post its result file:** it can contain Bluetooth keys.

To update later, touch « Connected » > UPDATE on the phone, then run `ENVOYER-AU-TELEPHONE.bat` on the PC. The phone accepts files only while that window is open, only from the local network, and only with the same signature.

## Remove

- App: uninstall it from the phone.
- MPC script: delete the `S25MPC` folder in `MPC Documents/Devices`.
- Reconnection helper: `sh /data/mpc-addins/s25-bluetooth/retirer.sh` on the MPC.

## Build

`construire.sh` builds the APK on Linux (the packages it needs are listed at the top) and makes its own signing key. An APK signed with another key cannot update the published one: uninstall it first. The drawing engine is in C (`c/`), the Android part in Java (`src/`), the MPC script in Lua (`mpc/`).

## En français

**Votre téléphone Android devient un contrôleur tactile pour la MPC Live III, en Bluetooth MIDI.** Clips, mixeur 8 ou 16 pistes avec Mute, Solo et Rec, Q-Link, vues, lecture, écran de la MPC à distance, pages MIDI et capteurs du téléphone. L'application est en français et en anglais, au choix dans la page « Connecté ». Le manuel est dedans : « Connecté » > MANUEL.

**[⬇ Télécharger la version 1.8](https://github.com/benja0496-cmd/mpc-android-controller/raw/main/download/MPC-Android-Controller-1.8.zip)**

1. Décompressez l'archive sur le PC. Enregistrez votre projet sur la MPC.
2. MPC allumée et sur le Wi-Fi : lancez `INSTALLER-SCRIPT-MPC.bat`. Donnez l'adresse de la MPC, puis le **nom Bluetooth exact** du téléphone, sans virgule.
3. Éteignez la MPC.
4. Installez l'APK sur le téléphone, ouvrez-le et acceptez l'autorisation Bluetooth.
5. Rallumez la MPC, ouvrez sa page Bluetooth et connectez le téléphone.
6. Sur la MPC, Préférences > MIDI : activez le port du téléphone.
7. En option : `BLUETOOTH-AUTO.bat`, pour que la MPC se reconnecte toute seule. Il faut Addin Restore 1.3.0 ou plus récent.

Essayé seulement avec un Samsung Galaxy S25 et une MPC Live III sous MPC OS 3.11. Les installateurs ont été rendus génériques pour cette version : cette partie n'a été essayée qu'en simulation. Commencez sur un projet sans importance.

## Credits

- Some reconnection and sensor ideas come from [AXiS](https://github.com/sunskiefer/AXiS) by L'Cronx / sunskiefer. The code here is written separately.
- [stb_image and stb_truetype](https://github.com/nothings/stb) (public domain or MIT), [Zstandard](https://github.com/facebook/zstd) (BSD), DejaVu Sans font ([its licence](https://dejavu-fonts.github.io/License.html)).
- Addin Restore, by the Open MPC project, is used by the reconnection helper and is not included here.

MIT licence. Not affiliated with Akai Professional, inMusic or Samsung.
