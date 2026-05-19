# Dokumentasi Rancangan Fitur: Isolasi Multi-User Windows (OS-Level Isolation)

Dokumen ini menjelaskan rancangan, konsep arsitektur, dan rencana implementasi teknis untuk menjalankan aplikasi pada tiap Workstation menggunakan akun pengguna Windows yang berbeda.

---

## 1. Pendahuluan & Latar Belakang

Pada versi sebelumnya, sistem isolasi RyzeR menggunakan teknik **Soft Isolation** dengan memodifikasi variabel lingkungan (*environment variables* seperti `APPDATA`, `LOCALAPPDATA`, `USERPROFILE`, dan `TEMP`) pada level proses. Namun, teknik tersebut telah **sepenuhnya dihapus (Deprecated & Removed)** dari basis kode karena memiliki batasan mendasar:
* **Tabrakan Registry**: Banyak aplikasi modern (seperti Microsoft Office, browser, game launcher) membaca pengaturan langsung dari Registry Hive `HKEY_CURRENT_USER` (HKCU). Karena aplikasi berjalan di bawah satu user Windows aktif yang sama, aplikasi tersebut tetap dapat saling berbenturan.
* **Keamanan Kredensial**: Password dan data auto-login browser sering kali terikat pada Windows Credential Manager bawaan user aktif, yang membuatnya sulit dipisah secara aman.
* **Deteksi Multi-Instance**: Beberapa game atau aplikasi membatasi eksekusi hanya boleh satu instance per-user aktif.

Dengan menggunakan **4 Akun Windows Lokal Terpisah** (misalnya: `Ryzer_WS1` s/d `Ryzer_WS4`), kita menerapkan **True OS-Level Isolation** (Isolasi Mutlak tingkat Sistem Operasi) yang menyelesaikan seluruh masalah di atas secara total. **Sistem sekarang mewajibkan kredensial Windows User diatur agar isolasi dapat berjalan.**

---

## 2. Arsitektur Teknis & Cara Kerja

Aplikasi yang dijalankan di bawah kredensial pengguna Windows yang berbeda akan **tetap tampil di layar monitor masing-masing dan dalam sesi desktop interaktif yang sama** (`winsta0\default`). Hal ini memastikan performa grafis (GPU/VGA) tetap maksimal tanpa overhead dari protokol RDP.

```
┌─────────────────────────────────────────────────────────────────┐
│                     Sesi Desktop Utama (winsta0)                 │
├─────────────────────────────────────────────────────────────────┤
│                                                                 │
│  ┌─────────────────┐ ┌─────────────────┐ ┌───────────────────┐  │
│  │  Workstation 1  │ │  Workstation 2  │ │   Workstation 3   │  │
│  │ (User: Ryzer_WS1)│ │ (User: Ryzer_WS2)│ │  (User: Ryzer_WS3) │  │
│  │   [Chrome.exe]  │ │   [Chrome.exe]  │ │    [Chrome.exe]   │  │
│  └────────┬────────┘ └────────┬────────┘ └─────────┬─────────┘  │
│           │                   │                    │            │
└───────────┼───────────────────┼────────────────────┼────────────┘
            │                   │                    │
            ▼                   ▼                    ▼
     [HKCU Ryzer_WS1]    [HKCU Ryzer_WS2]     [HKCU Ryzer_WS3]
     [AppData WS1]       [AppData WS2]        [AppData WS3]
```

### Flow Eksekusi:
1. Administrator memasukkan kredensial (Username & Password) untuk masing-masing Workstation di tab **Settings** GUI RyzeR.
2. Saat tombol *Launch* ditekan, backend RyzeR memanggil Windows API **`CreateProcessWithLogonW`** dengan parameter:
   * **Username & Password** user target.
   * Flag **`LOGON_WITH_PROFILE`** agar Windows memuat profile user tersebut (termasuk memuat Registry Hive HKCU yang terpisah).
3. Windows meluncurkan aplikasi dengan token keamanan pengguna baru secara aman.
4. RyzeR Backend menangkap **Process ID (PID)** untuk merutekan audio output ke hardware audio masing-masing workstation.
5. Windows Hook (Input Manager) mendistribusikan input keyboard/mouse ke aplikasi tersebut secara presisi.

---

## 3. Rencana Detail Perubahan Kode

### A. Backend Engine (`modules/session`)

Fungsi peluncuran aplikasi pada [SessionManager.h](file:///c:/Users/ALHAWARI/Documents/RyzeR/RhansoftAster/modules/session/SessionManager.h) dan [SessionManager.cpp](file:///c:/Users/ALHAWARI/Documents/RyzeR/RhansoftAster/modules/session/SessionManager.cpp) dioptimalkan secara mutlak:

```cpp
// SessionManager.h
bool launchUniversalIsolatedApp(
    int wsId, 
    const std::wstring& appPath, 
    const std::wstring& arguments = L"",
    const std::wstring& username = L"",
    const std::wstring& password = L""
);
```

Di dalam `SessionManager.cpp`, seluruh boilerplate direktori manual dan blok environment dimusnahkan. Kode sepenuhnya ramping dan terfokus pada keandalan peluncuran Multi-User:

```cpp
bool SessionManager::launchUniversalIsolatedApp(int wsId, const std::wstring& appPath, const std::wstring& arguments, const std::wstring& username, const std::wstring& password) {
    if (username.empty() || password.empty()) {
        multiseat::core::Logger::getInstance().error("Failed to launch app: Username or password is empty for WS " + std::to_string(wsId));
        return false;
    }

    std::wstring commandLine = L"\"" + appPath + L"\" " + arguments;
    
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    std::vector<wchar_t> cmdLineBuf(commandLine.begin(), commandLine.end());
    cmdLineBuf.push_back(L'\0');

    BOOL success = CreateProcessWithLogonW(
        username.c_str(),
        L".", 
        password.c_str(),
        LOGON_WITH_PROFILE, // Memuat profile & registry HKCU user tersebut
        NULL,
        cmdLineBuf.data(),
        CREATE_UNICODE_ENVIRONMENT | CREATE_NEW_CONSOLE,
        NULL, // Gunakan default environment block milik user tersebut
        NULL,
        &si,
        &pi
    );

    if (success) {
        // Route Audio untuk proses baru
        std::wstring audioId = multiseat::modules::audio::AudioManager::getInstance().getAssignedAudioDevice(wsId);
        if (!audioId.empty()) {
            multiseat::modules::audio::AudioManager::setProcessDefaultAudioDevice(pi.dwProcessId, audioId);
        }

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        multiseat::core::Logger::getInstance().info("Multi-User app launched successfully for WS " + std::to_string(wsId));
        return true;
    }

    multiseat::core::Logger::getInstance().error("CreateProcessWithLogonW failed for WS " + std::to_string(wsId) + " with error code: " + std::to_string(GetLastError()));
    return false;
}
```

---

### B. Antarmuka GUI (`apps/gui`)

Di dalam panel **Settings** GUI ([apps/gui/main.cpp](file:///c:/Users/ALHAWARI/Documents/RyzeR/RhansoftAster/apps/gui/main.cpp)), kita menambahkan UI input akun:
1. **Penyimpanan Kredensial**:
   * Data akun disimpan di `config.json`.
   * Kolom **Password** dikaburkan menggunakan format **Base64** sebelum disimpan ke disk untuk menjaga keamanan dasar.
2. **Validasi Peluncuran**:
   * Sebelum meluncurkan aplikasi di tab Launcher, GUI memvalidasi apakah kolom kredensial workstation terkait telah diisi. Jika kosong, GUI akan langsung membatalkan proses peluncuran dan menampilkan kotak dialog peringatan yang interaktif (`QMessageBox::warning`) kepada pengguna agar mengisi kredensial terlebih dahulu.

---

## 4. Langkah Persiapan Sistem (Prerequisites)

Sebelum fitur ini diaktifkan di GUI, Administrator harus mempersiapkan akun Windows lokal terlebih dahulu. Berikut panduan praktisnya:

### Langkah A: Membuat Akun Windows Baru via CMD
Buka **Command Prompt (CMD) sebagai Administrator**, lalu jalankan perintah berikut untuk membuat 4 User Windows Lokal (ganti `SandiAman123` dengan sandi kuat pilihan Anda):

```cmd
net user Ryzer_WS1 SandiAman123 /add
net user Ryzer_WS2 SandiAman123 /add
net user Ryzer_WS3 SandiAman123 /add
net user Ryzer_WS4 SandiAman123 /add
```

### Langkah B: Daftarkan ke Grup Standard Users
Pastikan akun-akun ini terdaftar di grup pengguna biasa (Standard Users) agar tidak memiliki hak akses administrator demi keamanan:

```cmd
net localgroup Users Ryzer_WS1 /add
net localgroup Users Ryzer_WS2 /add
net localgroup Users Ryzer_WS3 /add
net localgroup Users Ryzer_WS4 /add
```

---

## 5. Keuntungan Rancangan Baru

1. **Kode Jauh Lebih Ramping & Cepat**: Penghapusan soft isolation meniadakan 100+ baris pemanipulasian folder manual, pembuatan environment block custom, dan argumen browser khusus yang rawan kegagalan izin akses.
2. **Isolasi Mutlak & Stabil**: Karena ditenagai oleh subsistem Windows native, keamanan dan pemisahan registry HKCU, AppData, kredensial browser, dan multi-instance terjamin 100% stabil.
3. **Fleksibilitas Tinggi**: Memungkinkan kustomisasi penuh per-workstation (misalnya, workstation 1 menggunakan user admin, workstation 2-4 menggunakan standard user).
