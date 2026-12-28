# libavm-retom

[![pipeline status](https://git.avmenergo.ru/avm-energo/libavm-retom/badges/master/pipeline.svg)](https://git.avmenergo.ru/avm-energo/libavm-retom/-/pipelines)
[![latest release](https://git.avmenergo.ru/avm-energo/libavm-retom/-/badges/release.svg)](https://git.avmenergo.ru/avm-energo/libavm-retom/-/releases)

English: [README.md](README.md)

**libavm-retom** — библиотека-драйвер для устройств испытательного стенда **РЕТОМ-51** производства
НПП «Динамика» (<https://dynamics.com.ru/>), для проектов АВМ-Энерго. Графический клиент —
[avm-retom](https://git.avmenergo.ru/avm-energo/avm-retom).

Программа разработана ООО «АВМ-Энерго» с помощью Claude.

Библиотека общается с устройством через его виртуальный COM-порт FTDI (`QSerialPort`, VID/PID `0403:6001`).

API реализует: `connect`/`disconnect`, `enable`/`disable`, `apply`/`off`/`safetyStop`, `readInputContacts`, `setOutContact`.

## Требования

- CMake 3.25+ и Ninja.
- Компилятор с поддержкой C++17. Toolchain-файлы в `cmake/arch` используют `clang` / `clang++` с целевым триплетом; для кросс-сборок `arm64` и `armhf` нужны соответствующий GNU sysroot и пакеты разработки Qt 6 под целевую архитектуру (`g++-aarch64-linux-gnu`, `g++-arm-linux-gnueabihf`, `qt6-base-dev:arm64`, `qt6-serialport-dev:arm64`, `qt6-serialport-dev:armhf`).
- Qt 6 (`Core`, `SerialPort`, а для юнит-тестов ещё `Test`).
- Для `amd64-mingw64` (кросс-сборка Windows): MinGW `x86_64-w64-mingw32-gcc`, `x86_64-w64-mingw32-g++`, `x86_64-w64-mingw32-windres`, кросс-Qt 6 для MinGW и хостовые инструменты Qt 6 в `/usr` (`QT_HOST_PATH`).
- Инструменты упаковки: `dpkg-shlibdeps` (`dpkg-dev`) и `file` для DEB, `rpmbuild` для RPM, `gzip` для ченджлогов релиза.
- Хуки разработчика (опционально): `pre-commit`, `clang-format` и `cmakelang` (`cmake-format`, `cmake-lint`).

## Сборка и тесты

Стандартные пресеты CMake заданы в `CMakePresets.json`. В пресетах `BUILD_SHARED_LIBS=ON`. При конфигурации самостоятельной сборки непустая переменная окружения `AVM_PROJECT_VERSION` переопределяет версию проекта.

| Пресет | Назначение |
|---|---|
| `test` | Нативная Linux-сборка `clang` (`x86_64-linux-gnu`) и юнит-тесты QtTest (`BUILD_TESTING=ON`). |
| `amd64-deb` | Сборка пакета Debian/Ubuntu amd64 (`CMAKE_INSTALL_LIBDIR=lib/x86_64-linux-gnu`). |
| `arm64-deb` | Кросс-сборка для Debian arm64 (`lib/aarch64-linux-gnu`). |
| `armhf-deb` | Кросс-сборка для Debian armhf (`lib/arm-linux-gnueabihf`), Trixie и Bookworm. |
| `amd64-fc43` | Сборка для Fedora 43 x86_64 (`lib64`). |
| `amd64-mingw64` | Кросс-сборка Windows x86_64 с MinGW. |

```bash
# configure -> сборка целей тестов -> ctest
cmake --workflow --preset test

# ручной запуск конфигурации и сборки по пресету
cmake --preset amd64-deb
cmake --build --preset amd64-deb
```

Параметры кеша:
- `BUILD_SHARED_LIBS` (`ON`/`OFF`) — динамическая или статическая основная библиотека.
- `BUILD_TESTING` / `RETOM_BUILD_TESTS` — юнит-тесты в `tests/` (собираются на верхнем уровне при обоих `ON`).
- `RETOM_BUILD_EXAMPLES` — примеры в `examples/` (по умолчанию `ON` на верхнем уровне).
- `RETOM_BUILD_TOOLS` — диагностические утилиты для живого прибора в `tools/` (по умолчанию `ON` на верхнем уровне).
- `PROJECT_INSTALL_CMAKEDIR` — каталог установки файлов CMake-пакета (по умолчанию `${CMAKE_INSTALL_LIBDIR}/cmake/libavm-retom`).

В самостоятельной shared-сборке (`BUILD_SHARED_LIBS=ON`, верхний уровень) дополнительно собирается цель `${PROJECT_NAME}-static`, чей архив на системах не-MSVC называется `libavm-retom.a`.

`tests/`, `examples/` и `tools/` подключаются только когда этот репозиторий — корневой проект: при `add_subdirectory()`/`FetchContent` собирается только сама библиотека.

## Установка и подключение

```bash
cmake --preset amd64-deb
cmake --build --preset amd64-deb
cmake --install build/amd64-deb --prefix /tmp/libavm-retom-prefix
```

Установленный CMake-пакет экспортирует `libavm-retom::libavm-retom` (и `libavm-retom::libavm-retom-static` при самостоятельной shared-сборке). `libavm-retomConfig.cmake` вызывает `find_dependency(Qt6 REQUIRED COMPONENTS Core SerialPort)`.

Через `find_package`:

```cmake
find_package(libavm-retom CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE libavm-retom::libavm-retom)
```

Через `add_subdirectory` / `FetchContent` цель указывается по её имени (алиас `avm-energo::` не создаётся):

```cmake
add_subdirectory(libavm-retom)
target_link_libraries(my_app PRIVATE libavm-retom)
```

## Использование

```cpp
#include <libavm-retom/driver.h>

retom::RetomConfig cfg;
retom::RetomDriver driver(cfg);  // настоящий FtdiTransport, поиск по VID/PID

driver.connect(/* enable = */ true);

retom::RetomSignalSet sigSet;
sigSet.u["A"] = 1.0;   // Ua = 1.0 В
sigSet.freq = 50.0;
driver.apply(sigSet);

driver.off();
driver.disconnect();
```

Если к стенду подключено несколько устройств FTDI, передайте явный `FtdiTransport` с COM-портом вместо поиска по VID/PID:

```cpp
retom::RetomDriver driver(cfg, std::make_unique<retom::FtdiTransport>(
    retom::kRetomVid, retom::kRetomPid, "COM10"));
```

При ошибке каждый вызов бросает `retom::RetomError` (или подкласс). Полный цикл на реальном оборудовании — `tools/live_smoke_test.cpp` (требует включённого РЕТОМ-51 и согласования безопасности стенда).
