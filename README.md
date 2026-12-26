# caustic-imaging

This repository contains the native Qt desktop GUI and C++ caustic solver in
`fast_caustic_design/`, plus optical design notes and PDF reports in
`report_build/`.

راهنمای مقایسهٔ دتکتور و خروجی Zemax در [راهنمای دسکتاپ](fast_caustic_design/README_DESKTOP.md) است.

## ساختار مخزن

- `fast_caustic_design/`: هستهٔ حل‌گر C++ (`otlib/`، `apps/`) و رابط گرافیکی دسکتاپ بومی Qt 6 (`desktop/`)
- `report_build/`: گزارش‌ها و یادداشت‌های تحلیلی و فیزیکی (نسخهٔ Markdown، HTML و PDF)

---

## راه‌اندازی روی لینوکس (Ubuntu / Debian)

دستورها را جداگانه و برای اجرای رابط گرافیکی در یک نشست گرافیکی اجرا کنید.

### ۱. دریافت پروژه

```bash
git clone https://github.com/sobishirvanloo/caustic-imaging.git
cd caustic-imaging/fast_caustic_design
```

> برای دریافت سورس Eigen به‌صورت زیرماژول می‌توانید هنگام clone از `--recurse-submodules` استفاده کنید، ولی دستورهای زیر از `libeigen3-dev` سیستم استفاده می‌کنند.

### ۲. نصب پیش‌نیازهای ساخت

```bash
sudo apt-get install cmake g++ libeigen3-dev libpng-dev libjpeg-dev libsuitesparse-dev qt6-base-dev libgl-dev
```

### ۳. تنظیم و ساخت حل‌گر (`caustic_design`)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_DISABLE_FIND_PACKAGE_Cholmod=TRUE
cmake --build build -j2
```

### ۴. تنظیم و ساخت رابط دسکتاپ (`caustic_desktop`)

```bash
cmake -S desktop -B build-desktop -DCMAKE_BUILD_TYPE=Release
cmake --build build-desktop -j2
```

### ۵. اجرای برنامه

```bash
./build-desktop/caustic_desktop --solver "$PWD/build/caustic_design"
```

### ۶. اجرای آزمون‌ها (اختیاری)

```bash
ctest --test-dir build-desktop --output-on-failure
```

برای اجرای آزمون یکپارچه با حل‌گر واقعی:

```bash
CAUSTIC_TEST_SOLVER="$PWD/build/caustic_design" ctest --test-dir build-desktop --output-on-failure
```

### ۷. ساخت بستهٔ مستقل لینوکس (اختیاری)

```bash
python3 desktop/package_linux.py --output dist/CausticDesktop-linux-x86_64
dist/CausticDesktop-linux-x86_64/caustic_desktop
```

این روش برنامه و کتابخانه‌های زمان اجرا (به‌جز `glibc` و درایورهای گرافیکی سیستم) را در یک پوشه بسته‌بندی می‌کند. برای سازگاری با دستگاه مقصد، بسته را روی همان توزیع یا یک نسخهٔ پایهٔ قدیمی‌تر بسازید.

---

## راه‌اندازی روی ویندوز (Windows)

در ویندوز باید هر دو فایل اجرایی `caustic_design.exe` و `caustic_desktop.exe` به‌صورت بومی ساخته شوند (فایل اجرایی لینوکس روی ویندوز کار نمی‌کند).

### ۱. پیش‌نیازها

- Visual Studio 2022 (با بار کاری **Desktop development with C++**) و Windows SDK
- CMake
- Git
- Qt 6 (نسخهٔ ۶.۲ یا جدیدتر، با کامپوننت‌های **Widgets** و **Test** برای `msvc2022_64`)
- [vcpkg](https://github.com/microsoft/vcpkg) برای نصب وابستگی‌های حل‌گر

### ۲. نصب vcpkg و وابستگی‌های حل‌گر

در PowerShell:

```powershell
cd C:\
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat
.\vcpkg.exe install eigen3 --triplet x64-windows-static
.\vcpkg.exe install libpng --triplet x64-windows-static
```

### ۳. دریافت پروژه

```powershell
git clone --recurse-submodules https://github.com/sobishirvanloo/caustic-imaging.git
cd caustic-imaging\fast_caustic_design
```

### ۴. تنظیم و ساخت حل‌گر (`caustic_design.exe`)

در ترمینال **Developer PowerShell for VS 2022** (مسیر `CMAKE_TOOLCHAIN_FILE` را در صورت نصب vcpkg در جای دیگر اصلاح کنید):

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -DCMAKE_TOOLCHAIN_FILE="C:\vcpkg\scripts\buildsystems\vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### ۵. تنظیم و ساخت رابط دسکتاپ (`caustic_desktop.exe`)

مسیر نصب Qt را به‌جای `<version>` وارد کنید:

```powershell
cmake -S desktop -B build-desktop -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH="C:\Qt\<version>\msvc2022_64"
cmake --build build-desktop --config Release
```

### ۶. اجرای برنامه

```powershell
.\build-desktop\Release\caustic_desktop.exe --solver ".\build\Release\caustic_design.exe"
```

### ۷. اجرای مستقیم حل‌گر از خط فرمان (اختیاری)

```powershell
.\build\Release\caustic_design.exe -res 512 -focal_l 1.5 -thickness 0.3 -mesh_width 1 -in_trg .\data\einstein.png
```

### ۸. ساخت بستهٔ قابل‌حمل ویندوز (اختیاری)

در ترمینال توسعه‌دهنده‌ای که `windeployqt` و `cmake` در `PATH` هستند:

```powershell
.\desktop\package_windows.ps1
```

اگر حل‌گر را به‌صورت داینامیک (`x64-windows`) ساخته‌اید و DLLهای وابسته (مثل libpng) در `PATH` نیستند، مسیر آن‌ها را با `-DependencyDirs` بدهید:

```powershell
.\desktop\package_windows.ps1 -DependencyDirs @('C:\vcpkg\installed\x64-windows\bin')
```

خروجی در `dist\CausticDesktop-windows-x64.zip` ساخته می‌شود و کاربر نهایی پس از استخراج آن، `bin\caustic_desktop.exe` را اجرا می‌کند.

---

## نکات تکمیلی

- راهنمای دقیق‌تر رابط دسکتاپ، آزمون‌ها و بسته‌بندی در [fast_caustic_design/README_DESKTOP.md](fast_caustic_design/README_DESKTOP.md) قرار دارد.
- جزئیات حل‌گر خط فرمان و الگوریتم حمل‌ونقل بهینه در [fast_caustic_design/README.md](fast_caustic_design/README.md) است.
- آرشیوهای زمان اجرا در `fast_caustic_design/dist/` به‌صورت محلی تولید می‌شوند و در Git ثبت نمی‌شوند.
- مسیرهای ساخت و بسته‌بندی ویندوز بر اساس مستندات مخزن درج شده‌اند و در محیط لینوکسی اجرا یا تأیید نشده‌اند.
