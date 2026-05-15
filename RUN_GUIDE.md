# Panduan Menjalankan Multiseat Professional

File ini berisi instruksi cara menjalankan dan mengelola aplikasi Multiseat yang telah di-build.

## Lokasi File Executable
Seluruh file aplikasi berada di folder build:
*   **GUI**: `build\apps\gui\Release\multiseat_gui.exe`
*   **Service**: `build\apps\service\Release\multiseat_service.exe`

---

## Cara Menjalankan (Step-by-Step)

### 1. Menjalankan Service (WAJIB PERTAMA)
Service adalah "mesin" utama. Tanpa ini, pembagian keyboard dan monitor tidak akan bekerja.

*   **Opsi A (Klik 2x)**: Buka folder service, lalu klik dua kali `multiseat_service.exe`. Akan muncul jendela hitam (CMD). **Jangan ditutup selama pemakaian.**
*   **Opsi B (Lewat Terminal - Direkomendasikan)**: 
    Buka CMD sebagai Administrator, lalu ketik:
    ```cmd
    cd c:\laragon\www\NextJS\aster\build\apps\service\Release
    multiseat_service.exe --console
    ```

### 2. Menjalankan GUI Admin
*   Buka folder GUI, lalu klik dua kali `multiseat_gui.exe`.
*   Aplikasi akan terbuka. Jika diminta aktivasi, masukkan: `PRO-TEST-2026`.
*   Semua tab (Workstation, Monitor, Input) akan terbuka otomatis setelah aktivasi sukses.

---

## Cara Mematikan Aplikasi
*   **GUI**: Klik tanda silang (X) di pojok kanan atas seperti aplikasi biasa.
*   **Service**:
    *   Jika lewat CMD: Tekan `Ctrl + C` atau tutup jendela CMD-nya.
    *   Jika lewat Klik 2x: Tutup jendela hitamnya.
    *   **Opsi Darurat**: Jika macet, buka *Task Manager* (Ctrl+Shift+Esc), cari `multiseat_service.exe`, lalu pilih *End Task*.

---

## Prosedur Update Kode
Jika ada perubahan kode atau update dari developer:
1.  **Matikan Service** (Pastikan sudah benar-benar berhenti).
2.  Lakukan build ulang lewat terminal:
    ```cmd
    cd c:\laragon\www\NextJS\aster\build
    cmake --build . --config Release
    ```
3.  Jalankan kembali Service, lalu jalankan GUI.

---

## Troubleshooting (Masalah Umum)
*   **Error DLL Missing**: Jalankan perintah `windeployqt.exe multiseat_gui.exe` di folder Release GUI (sudah dilakukan di sesi sebelumnya).
*   **Status Tetap Trial**: Pastikan Service sudah berjalan SEBELUM membuka GUI.
*   **Monitor Tidak Muncul**: Klik tab Monitors untuk merefresh daftar perangkat yang terhubung.
