# Guitar Hero 2 untuk Android ARM64

Port eksperimental ini memakai Vulkan dan SDL3. PS2Recomp menerjemahkan kode
Guitar Hero II versi AS untuk PS2 ke C++ di komputer saat build. NDK lalu
mengompilasinya bersama runtime dan renderer menjadi `libmain.so` untuk
`arm64-v8a`. Launcher ditulis dengan Kotlin, Jetpack Compose, dan Material 3.

Siapkan dua berkas dari salinan gim Anda sendiri.

- **Saat build**, simpan executable asli di `assets/SLUS_214.47` di akar
  repositori. Skrip memeriksa SHA-1 terhadap `config/executables.toml`.
  Berkas ini, salinan sementara, dan kode hasil rekompilasi diabaikan Git.
- **Saat bermain**, pilih citra cakram lengkap Guitar Hero II versi AS
  (`SLUS-21447`) dalam format ISO, CHD, atau BIN. Gim membaca lagu, grafik,
  dan data lain langsung dari citra itu. ELF saja tidak memuat data tersebut.

Jangan menambahkan executable, citra cakram, hasil rekompilasi, atau APK ke Git.

## Build Android

Untuk build pada host Linux, gunakan Git, Python 3.11+, CMake host 3.25+, Ninja, serta compiler C dan C++
untuk membuat alat rekompilasi. Build Android menggunakan Gradle Wrapper
9.9.4, AGP 9.5.3, Kotlin 2.5.0 dan Compose BOM 2026.12.00. JDK yang dipakai
untuk pengujian adalah JDK 27. Compiler NDK menggunakan C++23.

Dari akar repositori, pastikan `JAVA_HOME` dan `ANDROID_HOME` sudah mengarah
ke JDK dan Android SDK yang sesuai. Instal paket SDK berikut dengan
Android SDK Command-line Tools.

```sh
git submodule update --init --recursive
"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
  "platform-tools" "platforms;android-37.2-ext25" "build-tools;37.0.0" \
  "ndk;30.0.16248370" "cmake;4.4.5"
cd android
./gradlew :app:assembleDebug
```

Gradle menjalankan `:app:recompile` sebelum konfigurasi CMake. Tahap ini
bisa dijalankan tersendiri dengan `./gradlew :app:recompile`. Keluaran di
`build/android-recomp/output` relatif terhadap akar repositori. Log analisis dan rekompilasi ada di `build/logs`.
Build pertama memerlukan koneksi untuk dependensi dan mengompilasi ribuan
fungsi. Bawaan build native adalah dua pekerjaan paralel. Atur
`CMAKE_BUILD_PARALLEL_LEVEL=1` jika RAM terbatas.

Build menargetkan API 37 dan memakai SDK 37.2 ekstensi 25 untuk kompilasi.
Perangkat perlu Android 13 (API 33) atau lebih baru, ABI `arm64-v8a`, dan
Vulkan 1.0 atau lebih baru. Pasang APK debug dari direktori `android`.

```sh
"$ANDROID_HOME/platform-tools/adb" install -r app/build/outputs/apk/debug/app-debug.apk
```

Versi aplikasi di `android/version.txt` dimulai dari `0.1.0`. Gradle menghitung `versionCode` dengan
`git rev-list --count HEAD`. Gunakan riwayat Git lengkap. Pada clone dangkal,
jalankan `git fetch --unshallow` sebelum build.

## Signing APK rilis

Sebelum menjalankan `./gradlew :app:assembleRelease`, isi keempat variabel
lingkungan berikut dari penyimpanan rahasia lokal atau CI.

| Variabel | Isi |
| --- | --- |
| `GH2_KEYSTORE` | Lokasi keystore absolut atau relatif terhadap akar repositori |
| `GH2_KEYSTORE_PASSWORD` | Kata sandi keystore |
| `GH2_KEY_ALIAS` | Alias kunci rilis |
| `GH2_KEY_PASSWORD` | Kata sandi kunci rilis |

Dengan konfigurasi lengkap, Gradle menandatangani APK rilis dengan skema
V1, V2, dan V3 di `app/build/outputs/apk/release/app-release.apk`.
Jalankan `./verify-apk.py --release` untuk memeriksa ketiga skema.
Pemeriksaan tanda tangan dimulai dari API 23 agar mencakup V1 dan V2.
Versi minimum aplikasi tetap API 33. Tanpa keempat variabel,
Gradle menghasilkan `app-release-unsigned.apk`. Konfigurasi yang hanya
terisi sebagian akan ditolak. Simpan keystore di luar repositori.

Aplikasi memakai ID `com.p4z8n1vr.gh2`. Android memasangnya terpisah dari
versi lama. Impor kembali cakram di aplikasi baru. Save dan pengaturan lama
tidak ikut berpindah secara otomatis.

## Mainkan

1. Buka **Guitar Hero 2** dan ketuk **Pilih berkas cakram**. Sediakan ruang
   kosong sebesar citra cakram. Launcher menyalin berkas ke penyimpanan
   internal aplikasi dan memeriksa executable serta bagian arsip `GEN/MAIN`.
   Saat mengganti cakram, salinan lama dipertahankan sampai pemeriksaan
   salinan baru berhasil.
2. Pilih kontrol sentuh, opsi untuk melewati intro, dan resolusi 720p sesuai
   kebutuhan. Ketuk **Mainkan**. Gim berjalan dalam proses terpisah dan otomatis masuk mode landscape.
3. Di menu, gunakan panah untuk bergerak, hijau untuk memilih, dan merah
   untuk kembali. Saat bermain, tahan satu atau beberapa fret lalu ketuk
   ↑ atau ↓ untuk memetik. Geser ke kanan pada **Whammy** untuk mengubah
   tinggi nada panjang. Gunakan ★ untuk Star Power dan **Start** untuk
   menjeda. Anda juga bisa memakai gamepad atau papan ketik.

Citra cakram berada di `files/PUT_DISC_HERE/`, sedangkan `save.bin`,
`settings.ini` dan `GHClassic.log` berada di `files/` aplikasi. Menghapus
data aplikasi atau mencopot aplikasi juga menghapus berkas pribadi ini.
Untuk membaca log pada build debug, jalankan
`adb shell run-as com.p4z8n1vr.gh2 cat files/GHClassic.log`.

## Atur kontrol sentuh

Buka **Atur kontrol sentuh** di launcher. Editor bisa dipakai sebelum
mengimpor cakram. Geser tombol untuk memindahkannya. Ketuk tombol untuk
mengatur ukuran (50–175%), posisi, opasitas relatif, atau visibilitasnya.
Ketuk area kosong untuk menutup panel atau menyembunyikan bilah alat.

Di **Setelan**, atur opasitas semua tombol (10–100%, bawaan 65%), label,
getaran, tata letak kidal, dan perataan ke kisi. Opasitas relatif dikalikan
dengan opasitas global. Misalnya, 50% pada sebuah tombol dengan opasitas
global 80% menghasilkan opasitas 40%. Gunakan **Pengaturan per tombol**
untuk menampilkan kembali tombol tersembunyi atau memisahkan tombol yang
bertumpuk. Setiap tombol bisa diatur ulang secara terpisah.

Ketuk **Coba** untuk menguji kombinasi fret, petikan, dan Whammy. Kembali
ke **Edit** lalu ketuk **Simpan**. Aktifkan kontrol sentuh saat memainkan
gim. Tata letak disimpan di perangkat dan terkunci selama bermain.

## Pengujian

Jalankan `./gradlew :app:testDebugUnitTest` dari direktori `android` untuk
menguji tata letak, penyimpanan pengaturan, dan kombinasi input sentuh.

Di Linux x86-64, jalankan `./verify-apk.py` dari direktori `android` untuk
memeriksa tanda tangan debug, manifest, ABI, alignment halaman 16 KiB,
simbol JNI, shader Vulkan dan memastikan ELF asli tidak ada dalam APK.
Gunakan `./verify-apk.py --release` untuk APK rilis.

Setelah build debug, jalankan `./test-arm64.sh` dari direktori `android`
pada Linux x86-64 dengan `qemu-aarch64` dari qemu-user di PATH. Variabel
`QEMU_AARCH64` dapat menunjuk ke lokasinya. Tes menautkan objek ARM64
hasil rekompilasi yang dipakai APK dengan runtime EE dan IOP. Tes memuat
ELF lokal, memeriksa 229.160 entri fungsi, lalu menjalankan `_start`
hingga `Archive::Read` tanpa jendela atau audio.

Jika ada `assets/GH2.iso`, skrip juga menjalankan validator launcher dan
melakukan boot dengan pembaca arsip bawaan port. Saat mencapai `InitSystem`,
tes membandingkan ukuran setiap bagian dan seluruh entri indeks di memori
PS2 dengan `GEN/MAIN.HDR` pada cakram. Untuk memakai citra lain, atur
`GHC_TEST_DISC` ke jalur absolut ISO, BIN, atau CHD. Berkas dibaca langsung
dari komputer tanpa dimasukkan ke APK.

Jika `genisoimage` tersedia, skrip menguji validasi impor dan boot dengan
ISO dan BIN sementara, lalu memeriksa isi indeks uji di memori PS2.
Pasang `chdman` dari MAME Tools untuk menyertakan CHD. Data uji hanya
mencakup satu entri tiruan sehingga tes berhenti sebelum menu.

Skrip juga menguji dua fungsi gim secara terpisah, kombinasi tombol, ketukan
singkat, Whammy, pembatalan input, pemetaan pemain, penyimpanan progres,
kartu memori PS2, serta pemrosesan chart lagu.

Jalankan `./test-vulkan.sh` untuk menggambar dua rangkaian masing-masing
enam frame tanpa jendela dan membaca warna piksel di tengah serta sudut
gambar. Tes memakai renderer proyek di Linux dan shader hasil build Android.
Tes memeriksa kliping dekat kamera dalam kedua mode pencahayaan. Rangkaian
kedua menyimulasikan GPU tanpa format bayangan D32 dan tanpa MSAA 2×,
sehingga menguji D16 dan MSAA 4× bila didukung. Jika Android Emulator
terpasang, skrip memakai SwiftShader dari SDK. Anda juga dapat menentukan
driver Vulkan sendiri melalui `VK_DRIVER_FILES`.

Uji juga pada perangkat dengan cakram lengkap. Periksa impor dan pembatalan
impor, menu, audio dan sinkronisasi nada saat memainkan lagu, perpindahan
ke latar belakang dan kembali, serta pemuatan progres setelah meluncurkan
ulang gim. Tes fungsi ARM64 saja belum mencakup interaksi ini.
