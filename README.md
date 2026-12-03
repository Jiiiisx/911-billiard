# 911 Billiard (C99 + raylib 3D)

Game simulasi **8-Ball Classic** dan **9-Ball Pool (aturan resmi WPA)** berbasis **Bahasa C (C99)** dengan rendering 3D (`raylib` + model `.glb` buatan Blender) dan antarmuka 2D bertema *wooden pub* — dibangun untuk tugas proyek mata kuliah **Dasar Pemrograman (Kelompok 4)**.

---

## Fitur Utama
- **Dua Varian Permainan Resmi:**
  - **8-Ball Classic:** 15 bola (formasi segitiga), penguncian grup Solid (`1–7`) vs Stripe (`9–15`), *Open Table*, *Break Shot* bebas geser bola putih di belakang garis *Kitchen*, validasi penuh *foul* (*scratch*, *miss*, salah kontak pertama, *no cushion*), *Ball-in-Hand*, dan aturan legal Bola 8.
  - **9-Ball Pool (WPA):** 9 bola (formasi wajik/*diamond*), kontak pertama wajib mengenai bola bernomor terkecil, *Golden Break* & *Combo Win*, *respot* Bola 9 saat *foul*, dan aturan **3 foul berturut-turut = kalah**.
- **Tiga Mode Bermain:** `Player VS AI` (ghost-ball AI solver), `Player VS Player` (lokal bergantian dengan custom nama pemain), dan `Practice` (*aim training*).
- **Fisika 2D `(X, Z)` + Visual 3D:**
  - 16× *physics sub-stepping* & 3× *collision relaxation* terhadap 18 segmen dinding eksak (6 cushion + 12 *pocket jaws*).
  - Rotasi bola 3D menggelinding (*quaternion*) & animasi jatuh melengkung ke 6 lubang cekung 3D.
  - **Prediksi Garis Bidik Rekursif:** koridor selebar diameter bola, pantulan dinding rekursif (sesuai koefisien *restitution*), *ghost ball*, arah bola target, *tangent line* bola putih, dan peringatan **merah + `X`** bila membidik bola ilegal.
  - **Kontrol Titik Pukul / Cue Spin:** *Topspin (Follow)*, *Backspin (Draw)*, dan *Left/Right English* yang memengaruhi pantulan cushion & posisi *tip* stik 3D.
- **Audio Polifonik & Pengaturan:** SFX billiard (`cue_hit`, `ball_hit`, `cushion`, `pocket`, `ui_click`, `foul`, `win`), BGM *looping*, slider **Volume (`0%–100%`)**, slider **Sensitivity (`1–10`)**, serta **Shot-Clock 30 detik** berbentuk *stroke* di sekeliling kotak profil.
- **Leaderboard & Match History:** Pencatatan otomatis hasil pertandingan dengan **manual Insertion Sort** (berdasarkan skor, jumlah pukulan, atau nama) dan **case-insensitive Linear Search**.

---

## Kontrol Permainan
| Aksi | Kontrol |
| :--- | :--- |
| Putar bidikan stik 3D | Gerakkan Mouse (atau `←`/`→`, `A`/`D` untuk *micro-aim*) |
| Kunci arah & tarik power stik | **Tahan Klik Kiri** di meja → tarik mundur → **Lepas** untuk memukul (atau tarik **Power Bar** di kiri) |
| Batalkan tembakan saat charging | Dorong balik sampai `< 5%` atau tekan **Klik Kanan** |
| Geser bola putih saat *Break Shot* | **Klik & Drag bola putih** di belakang garis putih (*Kitchen*) |
| Atur titik pukul (*Spin / English*) | **Drag titik merah** di widget **Spin** sisi kanan (Klik Kanan / `Center` untuk reset) |
| Ganti kamera Top-Down ↔ 3D Orbit | Tekan **`C`** (di mode 3D Orbit: **Klik-Kanan + Drag** untuk putar 360°, **Scroll** untuk zoom) |
| Re-rack cepat | Tekan **`R`** |
| Toggle Fullscreen | Tekan **`F11`** |
| Kembali ke menu sebelumnya | Tekan **`ESC`** |

---

## Cara Build & Menjalankan (Windows / MSYS2 UCRT64)

### Prasyarat
- GCC (MSYS2 UCRT64) + `mingw32-make`
- Library `raylib` (di MSYS2 UCRT64: `pacman -S mingw-w64-ucrt-x86_64-raylib`)

### Compile & Run
```bash
mingw32-make
./billiard.exe
```
atau langsung compile + jalankan:
```bash
mingw32-make run
```

---

## Pemetaan Materi Silabus Dasar Pemrograman (Bahasa C)

| Materi Silabus | Penerapan Nyata di Kode |
| :--- | :--- |
| **P2–P3: Tipe Data, Operator, Ekspresi** | Koordinat `float`, vektor normal, *dot product* impuls tumbukan elastis, *spin/english*, gesekan kain felt (`src/physics.c`). |
| **P4: Percabangan** | *Screen router* (`src/main.c`), *phase state machine* (`AIMING`, `STRIKE_ANIM`, `MOVING`, `BALL_IN_HAND`, `GAME_OVER`), dan seluruh validasi aturan 8-Ball & 9-Ball (`src/rules.c`). |
| **P5: Perulangan** | *Main game loop* 60 FPS (`src/main.c`) dan `16×` *physics sub-stepping* anti-*tunneling* (`src/physics.c`). |
| **P7: Perulangan Bersarang** | Pengecekan tumbukan pasangan bola `for (i) for (j = i + 1)` dan inisialisasi pola rack (`src/physics.c`). |
| **P9: Fungsi & Rekursi** | Modularisasi multi-file dan fungsi rekursif `TraceAimRecursive()` untuk memprediksi lintasan pantulan dinding hingga `N` pantulan (`src/physics.c`). |
| **P10: Array Satu Dimensi** | `Ball balls[16]`, `Pocket pockets[6]`, `WallSegment walls[18]`, `MatchRecord records[64]`, `Texture2D ballTextures[16]`. |
| **P11: Array Dua Dimensi** | Pola formasi segitiga `g_rackLayout[5][5]` (8-Ball), formasi wajik `g_nineBallRack[5][3]` (9-Ball), serta matriks statistik giliran `turnLog[2][64]`. |
| **P12: Karakter & String** | Input nama pemain di Lobby, *search box* Leaderboard (`GetCharPressed`), `snprintf`, `strcmp`, dan `ContainsIgnoreCase` (`src/ui.c`, `src/screens/screen_leaderboard.c`). |
| **P13: Pointer** | *Pass-by-reference* struct (`ResolveBallCollision(Ball *a, Ball *b)`, `StepBilliardPhysics(BilliardMatch *m, ...)`, `SortRecordsManual(MatchRecord *arr, ...)`). |
| **P14: Struct & Representasi Data** | `Ball`, `Pocket`, `WallSegment`, `AimPrediction`, `BilliardMatch`, `MatchRecord`, `SettingsState`, `AppState` (`include/app_types.h`, `include/billiard_game.h`). |
| **P15: Searching & Sorting** | **Manual Insertion Sort** (`SortRecordsManual`) berdasarkan skor/pukulan/nama, **Linear Search** nama pemain (`ContainsIgnoreCase`), serta pencarian bola nomor terkecil `GetLowestRemainingBallId` di 9-Ball (`src/screens/screen_leaderboard.c`, `src/rules.c`). |

---

## Struktur Proyek
Lihat [ARCHITECTURE.md](ARCHITECTURE.md) untuk peta modul dan batasan state secara ringkas.
