# ❄️ Sarajevo Winter Engine

C++ backend (Drogon framework) i web frontend za prikaz i upravljanje lokacijama u Sarajevu.

---

## 📁 Struktura projekta
* `Backend/` – C++ izvorni kod (`Apicontroller`, `solver`, `main`)
* `frontend/pub/` – HTML/JS/CSS fajlovi i Leaflet mapa
* `CMakeLists.txt` – Build konfiguracija

---

## 🪟 Pokretanje na Windowsu (MSYS2 UCRT64)

### 1. Instalacija potrebnih alata (jednokratno)
1. Preuzmi i instaliraj [MSYS2](https://www.msys2.org/).
2. Otvori **MSYS2 UCRT64** terminal iz Windows Start menija i instaliraj kompajler, CMake i potrebne biblioteke:
   ```bash
   pacman -S --needed --noconfirm git mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-jsoncpp mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-zlib
   ```
3. Preuzmi i instaliraj Drogon framework:
   ```bash
   git clone --recursive --depth 1 https://github.com/drogonframework/drogon /tmp/drogon
   cmake -S /tmp/drogon -B /tmp/drogon/build -G "MinGW Makefiles" -DCMAKE_INSTALL_PREFIX=/ucrt64 -DBUILD_EXAMPLES=OFF -DBUILD_CTL=OFF -DBUILD_ORM=OFF
   cmake --build /tmp/drogon/build -j4 && cmake --install /tmp/drogon/build
   ```

### 2. Kompajliranje i pokretanje servera
U **MSYS2 UCRT64** terminalu uđi u glavni folder projekta i pokreni:
```bash
rm -rf build
cmake -B build -G "MinGW Makefiles"
cmake --build build
cd build
./sarajevo_server.exe
```

---

## 🐧 Pokretanje na Linuxu (Ubuntu / Debian)

### 1. Instalacija potrebnih alata (jednokratno)
Otvori terminal i instaliraj potrebne razvojne pakete:
```bash
sudo apt update
sudo apt install -y git cmake g++ libjsoncpp-dev uuid-dev zlib1g-dev libssl-dev
```
Preuzmi i instaliraj Drogon framework:
```bash
git clone --recursive --depth 1 https://github.com/drogonframework/drogon /tmp/drogon
cmake -S /tmp/drogon -B /tmp/drogon/build -DBUILD_EXAMPLES=OFF -DBUILD_CTL=OFF -DBUILD_ORM=OFF
cmake --build /tmp/drogon/build -j$(nproc)
sudo cmake --install /tmp/drogon/build
sudo ldconfig
```

### 2. Kompajliranje i pokretanje servera
U glavnom folderu projekta pokreni:
```bash
rm -rf build
cmake -B build
cmake --build build -j$(nproc)
cd build
./sarajevo_server
```

---

## 🌐 Pristup aplikaciji
1. Ostavi terminal u kojem je pokrenut server otvorenim.
2. Otvori web browser (Chrome, Edge, Firefox) i posjeti:
   **http://localhost:8080**

> **Važna napomena:** Server se uvijek mora pokretati iz `build/` foldera (`cd build`), kako bi aplikacija mogla pronaći frontend fajlove na putanji `../frontend/pub/`.