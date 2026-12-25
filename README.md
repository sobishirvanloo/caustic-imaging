# caustic-imaging

This repository contains the native Qt desktop GUI and C++ caustic solver in
`fast_caustic_design/`, plus optical design notes and PDF reports in
`report_build/`.

## اجرا روی Ubuntu (رابط گرافیکی)

دستورها را جداگانه و در یک نشست گرافیکی اجرا کنید. برای حفظ نسخهٔ قبلی پروژه، از یک پوشهٔ جدید شروع کنید:

1. دریافت پروژه:

```bash
git clone https://github.com/sobishirvanloo/caustic-imaging.git
```

2. ورود به پوشهٔ برنامه:

```bash
cd caustic-imaging/fast_caustic_design
```

3. نصب پیش‌نیازهای ساخت:

```bash
sudo apt install cmake g++ libceres-dev libeigen3-dev libpng-dev libjpeg-dev libsuitesparse-dev qt6-base-dev libgl-dev
```

4. تنظیم و ساخت حل‌گر (هر دستور جداگانه):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-I/usr/include/eigen3 -DCMAKE_DISABLE_FIND_PACKAGE_Cholmod=TRUE
```

```bash
cmake --build build -j2
```

5. تنظیم و ساخت رابط دسکتاپ (هر دستور جداگانه):

```bash
cmake -S desktop -B build-desktop -DCMAKE_BUILD_TYPE=Release
```

```bash
cmake --build build-desktop -j2
```

6. اجرای برنامه:

```bash
./build-desktop/caustic_desktop --solver "$PWD/build/caustic_design"
```

این روش برنامه را از سورس می‌سازد؛ آرشیو آمادهٔ لینوکس در Git قرار ندارد. بستهٔ `libceres-dev` کتابخانهٔ زمان اجرای Ceres را نیز برای حل‌گرِ ساخته‌شده روی همین سیستم فراهم می‌کند. برای دریافت سورس Eigen به‌صورت زیرماژول می‌توان هنگام clone از `--recurse-submodules` استفاده کرد، ولی دستورهای بالا از `libeigen3-dev` سیستم استفاده می‌کنند.

راهنمای تکمیلی ساخت، آزمون و بسته‌بندی لینوکس و ویندوز در
`fast_caustic_design/README_DESKTOP.md` است. آرشیوهای زمان اجرا در
`fast_caustic_design/dist/` محلی تولید می‌شوند و در Git ثبت نمی‌شوند.
