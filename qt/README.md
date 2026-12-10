# Vetro Look: оболочка Qt Quick (прототип)

Автономный проект миграции на Windows и Linux, первая веха: окно, просмотр
фото с локальным размытием под панелями и виртуализированная галерея на
50 000 синтетических элементов. В интеграционной сборке можно открыть
папку с JPEG, PNG и GIF через C++-движок. Эталон — Vetro Look 2.4.1,
стиль Tokyo Glass.

Контракт с движком и открытые вопросы: [docs/CONTRACT.md](docs/CONTRACT.md).

## Сборка и запуск

Нужен Qt **6.12.0** (qtbase, qtdeclarative, qtshadertools; на Linux ещё
qtwayland и ICU). `scripts/fetch_qt.py` качает эти архивы с download.qt.io
в `qt/build/sdk` (Windows ≈ 243 МБ, Linux ≈ 189 МБ) и сверяет SHA-1.
Команды даны из корня репозитория.

### Windows (Visual Studio 2022 с C++)

```powershell
python qt\scripts\fetch_qt.py windows
```

```powershell
powershell -ExecutionPolicy Bypass -File qt\scripts\build.ps1 -Test
```

```powershell
powershell -ExecutionPolicy Bypass -File qt\scripts\build.ps1 -Run
```

CMake берётся из `PATH` или из установки Visual Studio. Готовый Qt можно
указать через `-Qt <префикс>`.

Для видео скачайте официальный
[libmpv 0.42.0 x64 GPL](https://github.com/mpv-player/mpv/releases/download/v0.42.0/libmpv-v0.42.0-x86_64-w64-mingw32-gpl.zip),
распакуйте архив и передайте CMake `-DVETRO_QT_MPV_DIR=<каталог архива>`.
В каталоге должны быть `include/mpv/render_d3d11.h` и `libmpv-2.dll`.
SHA-256 архива — `b99e0d183024ae479d1b36a93fa262c0297dfb025b99715b98da377ffb6c2913`.
Сборка автоматически копирует DLL к приложению. RTX VSR использует
Direct3D 11 и включается автоматически для подходящих SDR-видео на NVIDIA RTX.

### Linux (GCC, CMake ≥ 3.25, Ninja)

Пакеты Ubuntu 24.04: `libgl1-mesa-dev libxkbcommon-dev libxkbcommon-x11-0
libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 libxcb-xkb1
libegl1 libfontconfig1 libdbus-1-3` и `xvfb` для прогона без экрана.
Для распаковки нужен модуль `py7zr` (в venv) или программа `7z`.

```sh
python3 qt/scripts/fetch_qt.py linux
sh qt/scripts/build.sh test
sh qt/scripts/build.sh run
```

`QT_PREFIX=<префикс>` указывает другой Qt 6.12.0.

Для сборки под Linux установите `libmpv-dev`. Переносимый пакет содержит
libmpv 0.37.0 с [патчем для Dolby Vision](patches/mpv-0.37-dolby-linux.patch).
Примените патч к [исходникам mpv 0.37.0](https://github.com/mpv-player/mpv/tree/v0.37.0)
и соберите через `meson setup build -Dlibmpv=true -Dcplayer=false -Dmanpage-build=disabled`
и `ninja -C build`. Для локального запуска укажите каталог с
`libmpv.so.2` в `LD_LIBRARY_PATH`. Для Dolby Vision нужен Vulkan.
Qt выводит видео программно с буфером до 1280 × 720.
Для умной галереи передайте CMake `-DVETRO_ONNXRUNTIME_ROOT=<каталог SDK>`.
Подходит CPU-пакет [Microsoft.ML.OnnxRuntime 1.22.0](https://www.nuget.org/packages/Microsoft.ML.OnnxRuntime/1.22.0).
Для запуска нужна библиотека из этого пакета под её SONAME
`libonnxruntime.so.1` в пути загрузчика. Модель и файлы политики
лежат в `models/` рядом с приложением или в каталоге `VETRO_MODELS`.

Ключи приложения: `--light`, `--assets <число>`, `--smoke`,
`--screenshots <каталог>` (вместе с `--smoke`).

### Расширенные форматы

Для полной локальной сборки передайте CMake
`-DVETRO_MEDIA_TOOLS_DIR=<каталог>` и
`-DVETRO_IMAGE_PLUGINS_DIR=<каталог>`.
Поместите в первый каталог официальные исполняемые файлы и их лицензии.

| Подкаталог | Что положить |
| --- | --- |
| `magick/` | [ImageMagick 7.1.2-36 Q16-HDRI](https://imagemagick.org/script/download.php), `magick.exe` или `magick` из portable-сборки x64 с делегатами HEIF, AVIF, JXL, LibRaw, TIFF и OpenEXR. |
| `exiftool/` | [ExifTool 13.64](https://exiftool.org/), `exiftool.exe` и `exiftool_files/` на Windows или `exiftool` и `lib/` на Linux. На Linux нужен Perl. |
| `7z/` | [7-Zip 26.01](https://www.7-zip.org/download.html), `7z.exe` и `7z.dll` на Windows, `7zz` под именем `7z` на Linux. |

Во второй каталог положите плагины WebP и ICNS из
[Qt Image Formats 6.12.0](https://github.com/qt/qtimageformats/tree/v6.12.0)
для той же платформы и конфигурации Qt. Цели исходной сборки плагинов
называются `QWebpPlugin` и `QICNSPlugin`.

Архив открывается через Ctrl+O, а просмотрщик читает отдельные изображения в
память. Поддерживаются обычные записи без пароля размером до 96 МиБ на файл.
В открытой фотографии Info показывает поля EXIF, IPTC и XMP. Для файлов
с внедрённым клипом и пар Apple Live Photo с совпадающим идентификатором
в окне просмотра появляется кнопка воспроизведения.

`--format-smoke <файлы>` проверяет декодирование, количество открытых
страниц архива и наличие кадров анимации и метаданных.
`--full-size` запрашивает декодирование полного исходника. Без него
проверяются превью.

### Реальные файлы

Укажите папку через боковое меню или `--folder <каталог>`. Приложение
показывает корневую папку сразу и добавляет вложенные по мере сканирования.
Ctrl+O открывает системный диалог выбора файла. Без аргументов приложение
открывает сохранённую папку или системную папку «Изображения».
Используйте `--demo` для синтетической галереи.

Windows с SDK из `qt/build/sdk/windows`:

```powershell
$env:PATH = "$(Resolve-Path qt/build/sdk/windows/bin);$env:PATH"
& qt/build/windows/Release/VetroLook.exe --folder "D:/Photos"
```

Linux:

```sh
sh qt/scripts/build.sh run --folder /path/to/photos
```

Связь с движком включается в интеграционной рабочей копии. Для отдельной
сборки оболочки используйте `-DVETRO_SHELL_WITH_ENGINE=OFF`.

## Тесты

| CTest | Что проверяет |
| --- | --- |
| `session-contract` | Контракт сессии без окна: устаревшие ответы, ошибки, потоки, стабильные ID |
| `shell-smoke` | Настоящее окно: клавиши и клик, 50 000 элементов, темы, размеры, размытие |
| `engine-folder` | Настоящая папка: Qt-сессия получает кадр от C++-движка после смены выбранного файла |

`shell-smoke` открывает окно примерно на 20 секунд и шлёт в него события.
Если другая программа забирает фокус, тест дожидается его возвращения и пишет
`NOTE`. Без экрана на Linux:

```sh
xvfb-run -a -s "-screen 0 1920x1080x24" qt/build/linux/vetrolook --smoke
```

Размытие проверяется по пикселям: на клетчатом кадре разброс яркости под
доком должен быть меньше четверти разброса рядом с ним.

## Проверки автономного прототипа

| Окружение | Рендер | Результат |
| --- | --- | --- |
| Windows 11 26200, MSVC 2022, RTX 3060 Ti | Direct3D 11 | оба теста пройдены |
| то же, масштаб 150 % (`QT_SCALE_FACTOR`) | Direct3D 11 | smoke пройден |
| то же, `QT_QUICK_BACKEND=software` | software | smoke пройден, проверка размытия пропущена |
| Ubuntu 24.04 в WSL2, GCC 13.3, WSLg, xcb | OpenGL, llvmpipe | оба теста пройдены |
| то же, нативный Wayland (WSLg) | OpenGL | smoke пройден |
| то же, Xvfb | OpenGL | smoke пройден |

**Не проверено:** Linux на настоящем железе и GPU, GNOME и KDE, X11 без
композитора; перетаскивание и изменение размера мышью (`startSystemMove`,
`startSystemResize`), кнопки окна; несколько мониторов и смена DPI на лету;
HDR; плавность прокрутки и расход памяти в цифрах; экранный диктор.

## Клавиатура

| Галерея | Действие |
| --- | --- |
| Стрелки, Home, End, Page Up/Down | Выбор |
| Enter, Space | Открыть |
| Ctrl+F, `/` | Поиск; Esc очищает, затем возвращает в сетку |

| Просмотр | Действие |
| --- | --- |
| ←, →, Home, End | Соседнее, первое, последнее фото |
| `+`, `-`, `0`, `1` | Масштаб, по окну, 1:1 |
| R, Shift+R | Поворот |
| Esc, Backspace | Назад |

Общие: F11 — полный экран, Ctrl+W — закрыть, **Ctrl+T — тема** (сочетания нет
в 2.4.1, добавлено для прототипа).

## Устройство

```
src/session/   MediaBackend (шов с движком), ViewerSession, GalleryModel
src/demo/      DemoBackend: синтетические имена, миниатюры и кадры
src/engine/    EngineBackend: реальные папки и декодирование через ветку движка
src/frameview  поверхность кадра
src/smoke      smoke-тест
qml/           окно, галерея, просмотр, стеклянные компоненты, Theme
shaders/       стекло и скругление
tests/         контракт сессии
```

Все цвета лежат в `qml/Theme.qml` и взяты из `src/theme.cpp` 2.4.1. Иконки —
те же 24-единичные пути, что в 2.4.1.

## Стекло

`FrostBackdrop` держит одну размытую копию содержимого в четверть
разрешения, `GlassPanel` берёт из неё только участок под своей формой и
добавляет тон, зерно, кромку, внутренний блик и тень. Копия обновляется,
когда меняется содержимое; в просмотре она отключается, когда панели скрыты.
Без шейдеров (software) рисуется плотная непрозрачная поверхность.

## Отклонения от эталона и ограничения

- **Размытие.** Одна общая копия вместо отдельной на панель; насыщенность
  1,16 и контраст 1,05; сигма подобрана на глаз (`blurMax: 16` в четверти
  разрешения), с Win32 попиксельно не сверялась. Меню темы размывает контент
  под ним, а не панели, лежащие ниже.
- **Шрифты.** Windows: Segoe UI Variable и Arial. Linux без них берёт Inter,
  Noto или DejaVu: метрики и вид отличаются (на снимках WSL — DejaVu). Шрифты
  с проектом не поставляются.
- **Иконки.** `design.md` требует Phosphor, но фото-интерфейс 2.4.1 рисует
  собственные пути; взяты они, потому что эталон — 2.4.1.
- **Окно без рамки.** Скругление 26 DIP делает сама оболочка. На X11 без
  композитора углы, вероятно, будут непрозрачными. Системной тени и Snap
  Layouts Windows 11 нет. Wayland не даёт приложению задавать положение окна.
- **Движение.** Только затухание и сжатие при нажатии; пружин 2.4.1 и
  настройки Reduce Motion нет.
- **Не перенесено** (кнопки показаны выключенными): папки, область поиска,
  обновление, сортировка, фильтр, сведения, копирование, избранное, меню
  «ещё», редактирование. Нет видео, настроек и боковой панели.
- **Локализация.** Строки обёрнуты в `qsTr`/`tr`, переводов пока нет.
- **Галерея.** Плитки фиксированной высоты без группировки по датам. Поиск —
  линейный проход по 50 000 имён в GUI-потоке.
- **Масштаб.** Метаданные и 1:1 считаются от размера декодированного кадра.
- **Сборка.** Оба исполняемых файла консольные, чтобы тесты писали в stdout.
  Установщика и `windeployqt` нет.

`docs/TOKYO_GLASS.md` в этой рабочей копии отсутствует (не отслеживается
git); использован экземпляр из соседней копии `VetroView/docs` (версия 2.3.1).
