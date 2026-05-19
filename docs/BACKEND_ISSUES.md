# 🚀 RyzeR PRO - Daftar Isu & Tantangan Backend

Dokumen ini mencatat tantangan teknis inti (*Core Issues*) yang harus diselesaikan pada komponen *backend* (`multiseat_service.exe`) untuk mewujudkan fitur **Single-Account Multi-Seat** sejati tanpa perlu membuat banyak akun Windows.

---

## 🛑 Isu Kritis (Prioritas Tinggi)

### 1. Masalah Fokus Jendela Aktif (Window Focus Spoofing)
- **Deskripsi:** OS Windows secara bawaan (*native*) hanya mengizinkan 1 jendela (*window*) berada di status aktif (*Foreground/Focus*) pada satu waktu. Jika WS 1 sedang mengetik di Microsoft Word dan WS 2 mengklik Google Chrome, maka Word di WS 1 akan seketika kehilangan fokus dan berhenti menerima ketikan *keyboard*.
- **Target Solusi:** 
  - Modul `InputRouter` harus menangkap ketikan dari Keyboard khusus WS 2 melalui *Raw Input*.
  - Ketikan tersebut tidak dikirim ke OS secara global, melainkan disuntikkan secara gaib (menggunakan `SendMessage` / `PostMessage` API) spesifik ke *Handle* (ID) jendela aplikasi di WS 2, **meskipun jendela tersebut sedang tidak fokus menurut Windows**.

### 2. Isolasi Batas Koordinat Mouse (Cursor Confinement)
- **Deskripsi:** Pengguna di setiap Workstation harus memiliki kursor *mouse* independen yang tidak bisa menyeberang atau mengganggu layar pengguna lain.
- **Target Solusi:** 
  - Menggunakan API Windows (seperti `ClipCursor` atau membuat *Virtual Mouse Cursor* dengan *Overlay*) yang digabungkan dengan pembacaan ID *Hardware*. 
  - Pergerakan *Mouse* 1 secara paksa dibatasi (*clamped*) di dalam kotak koordinat resolusi Monitor 1, dan *Mouse* 2 di Monitor 2.

---

## ⚠️ Isu Menengah (Fitur Lanjutan)

### 3. Isolasi Profil Aplikasi / Sandboxing (Mencegah Bentrok File)
- **Deskripsi:** Aplikasi modern (seperti Google Chrome atau *game* PC) sering kali memblokir upaya menjalankan dua *instance* (jendela) secara bersamaan pada *user account* Windows yang sama karena mereka mencoba menulis ke *file cache* atau *save data* yang sama.
- **Target Solusi:**
  - Membuat sistem *Launcher* pintar di RyzeR. Misalnya saat pengguna WS 2 membuka Chrome, RyzeR diam-diam menyisipkan perintah `--user-data-dir="C:\RyzeR_Profiles\WS2"`.
  - Untuk aplikasi *strict* yang memblokir Mutex, diperlukan injeksi *DLL Hooking* ringan (*Detours*) untuk menipu aplikasi seolah-olah ia dijalankan oleh pengguna yang berbeda.

### 4. Isolasi Rute Audio (Per-Application Audio Routing)
- **Deskripsi:** Suara dari video YouTube di WS 1 tidak boleh bocor dan terdengar di *Headset* milik pengguna WS 2, padahal semua audio diproses oleh 1 mesin Windows yang sama.
- **Target Solusi:**
  - Mengimplementasikan sistem *Audio Routing* (seperti teknologi *EarTrumpet* atau *Audio Policy API* Windows 10/11) yang mendeteksi aplikasi mana yang terbuka di Monitor mana, lalu memaksa *output* suaranya diarahkan ke perangkat audio (*speaker/headset*) yang sudah dipetakan (*Mapping*) untuk WS tersebut.
