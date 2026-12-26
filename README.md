# Guitar Hero 2 untuk Android

Port rekompilasi statis untuk Android 13 ke atas dengan ARM64 dan Vulkan.
Launcher Kotlin memakai Jetpack Compose dan Material 3. Gim berjalan layar
penuh dalam mode landscape. Paket Android memakai ID `com.p4z8n1vr.gh2`.

Baca [panduan Android](android/README.md) untuk menyiapkan SDK, melakukan
build, menandatangani APK, mengimpor cakram, dan mengatur kontrol sentuh.

Build memerlukan `assets/SLUS_214.47` dari cakram PS2 versi AS milik Anda.
Gunakan citra cakram yang sesuai untuk bermain. Simpan keduanya di luar Git.

## Credits

Port Android ini berasal dari [GHClassic](https://github.com/noahbaxter/GHClassic) karya Noah Baxter dan menggunakan karya berikut.

- [PS2Recomp](https://github.com/ran-j/PS2Recomp) ([fork](https://github.com/noahbaxter/PS2Recomp/tree/ghrecomp))
- [luisfelipe1004](https://github.com/luisfelipe1004): [performance patches](https://github.com/noahbaxter/GHClassic/compare/a04cdbfc...d3485bef) for steady frame pacing
- Project Deluge: debug builds of GH1, GH2 and Rocks the 80s that the function names come from, matched onto the retail executable
- [MiloHax](https://github.com/hmxmilohax): those builds collected ([milo-executable-library](https://github.com/hmxmilohax/milo-executable-library)), menu script references ([milo-script-library](https://github.com/hmxmilohax/milo-script-library)), and [gh2-calibration-fix](https://github.com/hmxmilohax/gh2-calibration-fix)
- [PCSX2](https://github.com/PCSX2/pcsx2) and [psx-spx](https://psx-spx.consoledev.net/): SPU2 reference code/reverb coefficients
- [ps2tek](https://github.com/PSI-Rockin/ps2tek): PS2 hardware reference
- [ps2sdk](https://github.com/ps2dev/ps2sdk) and mymc: memory card format, sound library names
- [libchdr](https://github.com/rtissera/libchdr): reading `.chd` disc images
- [Redump](http://redump.org/): disc hashes the images are checked against
- ["Silent Hill 3 Ps2 Game cover"](https://skfb.ly/oR9ZT) by eyewideasca, [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/): the campaign picker's game case
- [Staszek Szybki Jest](https://commons.wikimedia.org/wiki/File:Simple_gold_crown.svg) on Wikimedia Commons: the full combo crown (public domain)

## License

GPL-3.0, see [LICENSE](LICENSE).

This is an unofficial fan project, not affiliated with or endorsed by Activision, Harmonix or RedOctane. Guitar Hero and all related names, marks and games belong to their owners. This repository does not include any game assets. You need your own copy of the game to build or play it.
