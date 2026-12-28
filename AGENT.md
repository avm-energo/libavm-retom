# Стандарт сборки и поставки библиотек AVM-Energo

Используй этот файл при создании проекта и при переносе существующего на общий стандарт. Ниже приведён полный профиль библиотеки. Выбор пользователя определяет набор файлов, пресетов и задач. Имена целей, исходники, публичный API, зависимости, описание, лицензия и версия принадлежат конкретному проекту.

## Перед изменениями

1. Уточни, что собирается в проекте. Для настольного приложения согласуй правила установки и состав пакетов отдельно.
2. Спроси, какие архитектуры Linux нужны. По умолчанию включи `amd64`, `arm64` и `armhf`.
3. Спроси, нужна ли сборка для Windows (по умолчанию да), и отдельно — нужен ли Windows build/test в GitLab. При выборе build/test уточни варианты shared/static (по умолчанию оба). Если нужен только локальный Windows, сохрани согласованный способ сборки, например нативный MSVC.
4. Спроси, какие форматы пакетов нужны. По умолчанию выбери DEB и RPM. Покажи доступные пары архитектуры и дистрибутива из таблицы CI ниже.
5. Спроси, подключать ли `cmake-format` и `cmake-lint` в pre-commit и какие этапы GitLab нужны. Для `lint` предложи `clang-tidy` для C++ и Clazy для Qt. Покажи условия запуска из таблицы. Для deploy уточни места публикации, для kaiten — используется ли интеграция.
6. Запиши выбранную конфигурацию в README проекта вместе с требованиями к инструментам, командами сборки, установки и примером подключения. Ответы, уже данные для этого проекта, используй сразу.

В существующем репозитории начни с `git status --short --branch` и определения основной ветки через `git symbolic-ref --short refs/remotes/origin/HEAD`. Сверь изменения от общей базы (`git diff --stat origin/main...HEAD` и `git diff origin/main...HEAD`, подставь фактическую ветку). Проверь также незакоммиченные изменения. До миграции перечисли используемые имена пакетов и целей, install-пути, публичные определения компиляции и источники истории релизов.

## Файлы проекта

| Путь | Когда добавлять и что настраивать |
|---|---|
| `CMakeLists.txt` | Всегда. Версия, цели, публичный интерфейс, install/export, подключение CPack. |
| `cmake/arch/*.cmake` | По одному файлу на выбранную архитектуру Linux. Для Windows build/test добавь `mingw64.cmake`. |
| `CMakePresets.json` | В корне. Согласуй имена с командами в выбранных CI jobs. |
| `cmake/gen/deb.cmake`, `cmake/gen/rpm.cmake` | Добавь генераторы выбранных форматов. Готовые пакеты попадают в `build/<preset>/packages/`. |
| `cmake/cpack-options.cmake`, `cmake/changelog.cmake` | Добавь при выборе упаковки. Первый файл задаёт метаданные и подключает генераторы (и `deps.cmake`, только если он есть), второй укладывает историю в DEB. |
| `cmake/deps.cmake` | Добавляй **только если у проекта есть прямые AVM-зависимости** (`имя=минимальная_версия`). Общий список явных пакетных зависимостей для DEB и RPM; подключай его из `cpack-options.cmake` перед генераторами. Если AVM-зависимостей нет — не создавай этот файл и не подключай его, а в `gen/*.cmake` не должно быть циклов и переменных, его обрабатывающих (связующего кода). |
| `.pre-commit-config.yaml`, `.cmake-format.yaml` | Конфигурация хуков в корне. Файл настроек CMake добавь при выборе CMake-линтера. |
| `.gitlab-ci.yml` | Список этапов и включаемых шаблонов. |
| `.gitignore`, `README.md`, при необходимости `README_RU.md` | Игнорируй каталоги сборок и генерируемый `/changelogs/`. Для двуязычной документации используй английский `README.md` и русскую версию `README_RU.md`. Синхронизируй команды, требования и бейджи GitLab в обеих версиях. Бейдж релиза добавляй для проектов с GitLab Releases. |

Исходный образец — репозиторий `avm-energo/libavm-zlib`, ревизия `3d3e7c6`. Файлы CPack и хуков можно перенести из этого снимка, например командой `git -C ../libavm-zlib show 3d3e7c6:cmake/gen/deb.cmake`. Перед копированием в существующий проект сопоставь настройки с его файлами. Содержимое общих toolchain и полный набор пресетов приведены ниже.

## CMake и установка библиотеки

Версию задай перед `project()` в переменной с префиксом проекта. У самостоятельной сборки непустая переменная окружения `AVM_PROJECT_VERSION` имеет приоритет. Вложенная библиотека в `add_subdirectory` или `FetchContent` сохраняет собственную версию.

```cmake
cmake_minimum_required(VERSION 3.25)

set(MYLIB_VERSION 1.0.0)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR
   AND DEFINED ENV{AVM_PROJECT_VERSION}) # cmake-lint: disable=W0106
  if(NOT "$ENV{AVM_PROJECT_VERSION}" STREQUAL "")
    set(MYLIB_VERSION "$ENV{AVM_PROJECT_VERSION}")
  endif()
endif()
project(mylib VERSION ${MYLIB_VERSION} LANGUAGES C)
```

Используй `PROJECT_VERSION` для версии цели и пакета. Языки, правила ABI и `SOVERSION` выбери по библиотеке. В образце `SOVERSION` равен `PROJECT_VERSION_MAJOR`. Если основная цель поддерживает оба типа библиотеки, выбирай её тип через `BUILD_SHARED_LIBS`. Для одновременной поставки `.so` и `.a` добавь отдельную цель `<имя>-static` при самостоятельной сборке с `BUILD_SHARED_LIBS=ON`. В MSVC сохраняй разные имена у статического архива и библиотеки импорта DLL. Для внутренних переменных в `CMakeLists.txt` используй верхний регистр. Сохраняй имена существующих параметров кеша, которые используют потребители. Алиасы целей для `add_subdirectory`/`FetchContent` в стиле `add_library(avm-energo::${PROJECT_NAME} ALIAS ${PROJECT_NAME})` не создавай — потребители ссылаются на цель по её имени `${PROJECT_NAME}`.

Перечисляй исходники и заголовки цели явно в `CMakeLists.txt`, чтобы изменения состава сборки были видны в diff. Для Qt включай в этот список публичные и внутренние заголовки, которые обрабатывает `AUTOMOC`. Если shared- и static-цели собираются из одних файлов, передавай им общий список. При замене `file(GLOB_RECURSE ...)` сверь новый список с файлами, которые находил прежний шаблон.

Используй `GNUInstallDirs` и относительные install-пути. Раздели каталоги заголовков через `BUILD_INTERFACE` и `INSTALL_INTERFACE`. Установи библиотеку и её публичные, в том числе сгенерированные, заголовки. Пример для уже определённых целей с заполненным свойством `PUBLIC_HEADER`:

```cmake
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(MYLIB_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}"
    CACHE STRING "Directory for installed CMake package files")
install(TARGETS ${MYLIB_INSTALL_TARGETS} EXPORT mylib_targets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT runtime NAMELINK_COMPONENT dev
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT dev
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT dev)
write_basic_package_version_file("${PROJECT_NAME}ConfigVersion.cmake"
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(EXPORT mylib_targets FILE "${PROJECT_NAME}Config.cmake"
        DESTINATION "${MYLIB_INSTALL_CMAKEDIR}" COMPONENT dev)
install(FILES "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
        DESTINATION "${MYLIB_INSTALL_CMAKEDIR}" COMPONENT dev)
```

Здесь `MYLIB_INSTALL_TARGETS` содержит устанавливаемые цели. При миграции сохраняй имена целей, которые используют потребители. Для нового проекта согласуй экспортируемые имена, включая пространство имён, если оно нужно. Если экспорт ссылается на цели зависимостей, установи его как `${PROJECT_NAME}Targets.cmake` и сгенерируй отдельный `${PROJECT_NAME}Config.cmake` через `configure_package_config_file`. В конфиге вызови `find_dependency` с нужными версиями и компонентами перед подключением файла экспорта. Для поиска установленной зависимости перед подключением её исходников используй `FIND_PACKAGE_ARGS` в `FetchContent_Declare`. Если поставка обещает статическую линковку с зависимостью, укажи её статическую цель и проверь, что пакет разработки этой зависимости её поставляет. Проверь внешний проект с установленным пакетом и при подключении библиотеки через `add_subdirectory`.

## Toolchain и пресеты

Храни компилятор и его целевую платформу в `cmake/arch`. В пресете укажи файл toolchain и каталог установки библиотек для дистрибутива. Для Linux нужны Ninja, Clang и соответствующие целевой системе заголовки, библиотеки и линкер. Для MinGW нужны prefixed GCC, G++ и windres.

**`cmake/arch/amd64.cmake`**

```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR amd64)

set(TRIPLE x86_64-linux-gnu)

set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET ${TRIPLE})
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_CXX_COMPILER_TARGET ${TRIPLE})
```

**`cmake/arch/arm64.cmake`**

```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm64)

set(TRIPLE aarch64-linux-gnu)

set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET ${TRIPLE})
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_CXX_COMPILER_TARGET ${TRIPLE})
```

**`cmake/arch/armhf.cmake`**

```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(TRIPLE arm-linux-gnueabihf)

set(CMAKE_C_COMPILER clang)
set(CMAKE_C_COMPILER_TARGET ${TRIPLE})
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_CXX_COMPILER_TARGET ${TRIPLE})
```

**`cmake/arch/mingw64.cmake`**

Для кросс-сборки Qt укажи в `QT_HOST_PATH` префикс установки Qt на хосте. В образе MinGW с Qt 6 хостовые инструменты находятся в `/usr`. Включай эту настройку для проектов на Qt.

```cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(QT_HOST_PATH "/usr") # Для проектов на Qt

set(TOOLCHAIN_PREFIX x86_64-w64-mingw32)

set(CMAKE_C_COMPILER ${TOOLCHAIN_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_PREFIX}-g++)
set(CMAKE_RC_COMPILER ${TOOLCHAIN_PREFIX}-windres)

# Fedora's mingw64-gcc reports a sysroot of /usr/<prefix>/sys-root, with
# headers/libs actually living one level deeper, under .../sys-root/mingw.
# Debian/Ubuntu's gcc-mingw-w64-x86-64 has no such extra nesting: headers/libs
# live directly under /usr/<prefix>. Detect which layout is in use instead of
# hardcoding one distro's convention.
execute_process(
  COMMAND ${TOOLCHAIN_PREFIX}-gcc -print-sysroot
  OUTPUT_VARIABLE MINGW_SYSROOT
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT MINGW_SYSROOT)
  set(MINGW_SYSROOT "/usr/${TOOLCHAIN_PREFIX}")
elseif(IS_DIRECTORY "${MINGW_SYSROOT}/mingw")
  set(MINGW_SYSROOT "${MINGW_SYSROOT}/mingw")
endif()

set(CMAKE_FIND_ROOT_PATH ${MINGW_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
```

**Полный `CMakePresets.json`**

```json
{
  "version": 6,
  "configurePresets": [
    {
      "name": "default",
      "hidden": true,
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/build/${presetName}",
      "cacheVariables": {
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON",
        "CMAKE_FIND_NO_INSTALL_PREFIX": "ON",
        "CMAKE_BUILD_TYPE": "Release",
        "BUILD_SHARED_LIBS": "ON",
        "CMAKE_INSTALL_PREFIX": "/usr"
      },
      "warnings": {
        "dev": true,
        "deprecated": true,
        "uninitialized": true
      }
    },
    {
      "name": "test",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/amd64.cmake",
        "BUILD_TESTING": "ON"
      }
    },
    {
      "name": "amd64-deb",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/amd64.cmake",
        "CMAKE_INSTALL_LIBDIR": "lib/x86_64-linux-gnu"
      }
    },
    {
      "name": "arm64-deb",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/arm64.cmake",
        "CMAKE_INSTALL_LIBDIR": "lib/aarch64-linux-gnu"
      }
    },
    {
      "name": "armhf-deb",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/armhf.cmake",
        "CMAKE_INSTALL_LIBDIR": "lib/arm-linux-gnueabihf"
      }
    },
    {
      "name": "amd64-fc43",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/amd64.cmake",
        "CMAKE_INSTALL_LIBDIR": "lib64"
      }
    },
    {
      "name": "amd64-mingw64",
      "inherits": "default",
      "cacheVariables": {
        "CMAKE_TOOLCHAIN_FILE": "cmake/arch/mingw64.cmake"
      }
    }
  ],
  "buildPresets": [
    {"name": "test", "configurePreset": "test", "targets": ["mylib_tests"]},
    {"name": "amd64-deb", "configurePreset": "amd64-deb"},
    {"name": "arm64-deb", "configurePreset": "arm64-deb"},
    {"name": "armhf-deb", "configurePreset": "armhf-deb"},
    {"name": "amd64-fc43", "configurePreset": "amd64-fc43"},
    {"name": "amd64-mingw64", "configurePreset": "amd64-mingw64"}
  ],
  "testPresets": [
    {"name": "test", "configurePreset": "test", "output": {"outputOnFailure": true}, "execution": {"noTestsAction": "error"}}
  ],
  "packagePresets": [
    {"name": "deb", "hidden": true, "generators": ["DEB"]},
    {"name": "rpm", "hidden": true, "generators": ["RPM"]},
    {"name": "amd64-deb", "inherits": "deb", "configurePreset": "amd64-deb"},
    {"name": "arm64-deb", "inherits": "deb", "configurePreset": "arm64-deb"},
    {"name": "armhf-deb", "inherits": "deb", "configurePreset": "armhf-deb"},
    {"name": "amd64-fc43", "inherits": "rpm", "configurePreset": "amd64-fc43"}
  ],
  "workflowPresets": [
    {"name": "test", "steps": [{"type": "configure", "name": "test"}, {"type": "build", "name": "test"}, {"type": "test", "name": "test"}]},
    {"name": "amd64-deb", "steps": [{"type": "configure", "name": "amd64-deb"}, {"type": "build", "name": "amd64-deb"}, {"type": "package", "name": "amd64-deb"}]},
    {"name": "arm64-deb", "steps": [{"type": "configure", "name": "arm64-deb"}, {"type": "build", "name": "arm64-deb"}, {"type": "package", "name": "arm64-deb"}]},
    {"name": "armhf-deb", "steps": [{"type": "configure", "name": "armhf-deb"}, {"type": "build", "name": "armhf-deb"}, {"type": "package", "name": "armhf-deb"}]},
    {"name": "amd64-fc43", "steps": [{"type": "configure", "name": "amd64-fc43"}, {"type": "build", "name": "amd64-fc43"}, {"type": "package", "name": "amd64-fc43"}]}
  ]
}
```

Сохрани скрытый configure-пресет `default`. Для каждой выбранной платформы оставь configure/build. Для каждого выбранного пакета оставь package и workflow с последовательностью configure → build → package, а также его скрытый пресет генератора. Например, при сборке только RPM с Debian build/test нужны configure/build для `amd64-deb`, а package/workflow только для `amd64-fc43`. Если нужен Linux ARM без упаковки, его configure/build можно использовать самостоятельно. У MinGW есть только configure/build. Bookworm и Trixie для armhf используют один `armhf-deb` в разных образах.

Для Linux-задач из `build_test` добавь workflow-пресет `test` в `CMakePresets.json`. CI запускает его командой `cmake --workflow --preset test`.

- Если в проекте есть тесты, используй шаги configure → build → test. В configure-пресете включи `BUILD_TESTING`, а имя цели `mylib_tests` в примере замени на цель тестов проекта.
- Если тестов нет, оставь шаги configure → build. Убери `BUILD_TESTING` из configure-пресета, `targets` из build-пресета и запись `test` из `testPresets`. Build-пресет соберёт стандартные цели проекта.

## Настройка CPack

В корневом CMakeLists подключи `cmake/cpack-options.cmake` внутри `if(PROJECT_IS_TOP_LEVEL)`, если выбрана упаковка. В этом модуле задай `CPACK_PACKAGE_NAME`, версию из `PROJECT_VERSION`, контакт, вендора, homepage и описание. Укажи фактическую лицензию в RPM. Настройки из образца, содержащие слово zlib, требуют замены.

- **Единое описание проекта и пакета** (образец — `libavm-widgets`): текст описания пишется **один раз** — в `DESCRIPTION` вызова `project(...)` в корневом `CMakeLists.txt` (попадает в `PROJECT_DESCRIPTION`). В `cmake/cpack-options.cmake` не придумывай отдельные несовпадающие `CPACK_PACKAGE_DESCRIPTION_SUMMARY` и `CPACK_PACKAGE_DESCRIPTION`, а переиспользуй переменную, как в `widgets`:
  ```cmake
  set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
  set(CPACK_PACKAGE_DESCRIPTION "${PROJECT_DESCRIPTION}")
  set(CPACK_COMPONENT_RUNTIME_DESCRIPTION "${CPACK_PACKAGE_DESCRIPTION}")
  set(CPACK_COMPONENT_DEV_DESCRIPTION
      "${CPACK_PACKAGE_DESCRIPTION}\n\nHeaders, static archive and CMake files for ${PROJECT_NAME}.")
  ```
  Описание компонентов `runtime` и `dev` строится от общего `${CPACK_PACKAGE_DESCRIPTION}` (в `dev` добавляется одна фраза про его содержимое), поэтому карточки пакетов в DEB и RPM не расходятся друг с другом и с описанием проекта в CMake.

- Задай `CPACK_PACKAGE_DIRECTORY` равным `${PROJECT_BINARY_DIR}/packages`. Включи компонентную установку выбранных генераторов. `runtime` содержит DLL или версионную shared library и её SONAME-ссылку. `dev` содержит заголовки и файлы CMake. В shared-сборке в `dev` также входит ссылка для линковки или import library. Статический архив попадает в `dev`, если он собирается в этой конфигурации.
- Упаковка динамической библиотеки выпускает `runtime` и `dev`. Пакет разработки зависит от `runtime` той же версии. Для DEB используй `CPACK_COMPONENT_DEV_DEPENDS` и `CPACK_DEBIAN_ENABLE_COMPONENT_DEPENDS`, для RPM задай `CPACK_RPM_DEV_PACKAGE_REQUIRES`.
- Если проект отдельно поддерживает упаковку с `BUILD_SHARED_LIBS=OFF`, оставь в `CPACK_COMPONENTS_ALL` только `dev` и задавай зависимость от собственного `runtime` только в shared-сборке. Проверь оба места: список компонентов в `cpack-options.cmake` и зависимость RPM в `gen/rpm.cmake`. Пакет разработки в static-сборке содержит архив `.a`. Для такой поставки нужна проверка установки одного пакета, поскольку штатные шаблоны installcheck устанавливают оба.
- Если у проекта есть прямые AVM-зависимости, перечисли их в `cmake/deps.cmake` в общей переменной `AVM_DEPENDENCIES` в формате `имя=минимальная_версия`, например `"libavm-libzip=1.11.6"`. Подключи файл один раз из `cpack-options.cmake` перед `gen/*.cmake`. Генераторы строят требования `>=` для `runtime` и `dev` из одного списка. Для пакетов разработки они добавляют `-dev` в DEB и `-devel` в RPM. Системные пакеты разработки с разными именами укажи в `AVM_DEB_DEV_SYSTEM_DEPENDENCIES` и `AVM_RPM_DEV_SYSTEM_DEPENDENCIES` (или прямо списками в соответствующих `gen/*.cmake`), например `qt6-base-dev` и `qt6-qtbase-devel`. Автоматическое определение runtime-зависимостей по динамическим библиотекам дополняет этот список.
- Имена переменных для зависимостей должны быть общими (`AVM_DEPENDENCIES`, `AVM_DEB_DEV_SYSTEM_DEPENDENCIES`, `AVM_RPM_DEV_SYSTEM_DEPENDENCIES`) и **не должны содержать слова `GEN`** (`AVM_GEN_*`): `GEN` — это имя другого проекта (`libavm-gen`), а не общего механизма зависимостей.
- Если прямых AVM-зависимостей у проекта нет, **не добавляй `cmake/deps.cmake`** и не оставляй связующего кода под него: никаких `include(.../deps.cmake)` в `cpack-options.cmake`, циклов разбора `имя=версия` в `gen/deb.cmake`/`gen/rpm.cmake` и пустых списков `CPACK_*_DEPENDS`/`CPACK_*_REQUIRES` для runtime. Системные пакеты разработки (например, Qt) перечисли напрямую в `CPACK_DEBIAN_DEV_PACKAGE_DEPENDS` и `CPACK_RPM_DEV_PACKAGE_REQUIRES` внутри `gen/deb.cmake` и `gen/rpm.cmake` (с зависимостью от собственного `runtime` только при `BUILD_SHARED_LIBS`), а runtime-зависимости пусть формирует автоматическое определение (`dpkg-shlibdeps` / SONAME).
- Для прямых AVM-зависимостей, совместимых в пределах одной мажорной ветки, вычисляй исключающую верхнюю границу из минимальной версии в `cmake/deps.cmake`. Например, для `1.11.6` граница равна `2~`. Суффикс `~` исключает и предварительные выпуски ветки 2.x. В DEB добавляй условие `<< 2~` к зависимостям `runtime` и `-dev`. В RPM добавляй `< 2~` к зависимости `-devel`. Для RPM `runtime` совместимость ABI обеспечивает автоматически сформированное требование по SONAME, например `libavm-libzip.so.1()(64bit)`.
- В `-dev` и `-devel` укажи пакеты разработки для прямых зависимостей, цели или заголовки которых нужны потребителю. Согласуй минимальные версии с `find_dependency`. Каждая библиотека объявляет свои прямые зависимости, чтобы менеджер пакетов мог подтянуть транзитивные зависимости.
- Имена пакетов — имя проекта и суффикс `-dev` (DEB) или `-devel` (RPM). Installcheck строит эти имена из `CI_PROJECT_NAME`.
- Выбери архитектуру **целевой** платформы из toolchain. Соответствия processor → DEB/RPM в образце — `amd64` или `x86_64` → `amd64/x86_64`, `arm64` → `arm64/aarch64`, `arm` (hard float) → `armhf/armv7hl`. Дистрибутив берётся из `/etc/os-release` сборочного образа. Для поставки используй образ целевого дистрибутива.
- В `cmake/gen/deb.cmake` включи SHLIBDEPS для runtime и генерацию shlibs. Инструменты — `file`, `dpkg-shlibdeps` (dpkg-dev), для истории также `gzip`. Сохрани формат имени `<пакет>_<версия>_deb<номер>_<арх>.deb`, его разбирает deploy. Для RPM нужен `rpmbuild`, формат образца — `<пакет>-<версия>.fc43.<арх>.rpm`.
- Подключи только выбранные модули `gen/*.cmake`, затем вызови `include(CPack)`. При включённой генерации истории на `release-*` генератор DEB добавляет `cmake/changelog.cmake` в `CPACK_PRE_BUILD_SCRIPTS`. Скрипт сжимает историю в `changelog.Debian.gz` и копирует её в `/usr/share/doc/<пакет>/` каждого компонента. RPM читает `CPACK_RPM_CHANGELOG_FILE`. Если генерация истории отключена, используй согласованный источник истории или убери обращение к этим файлам из сборки релиза.

## Хуки разработчика

Создай в корне `.pre-commit-config.yaml`. Полный профиль библиотеки:

```yaml
repos:
  - repo: https://git.avmenergo.ru/avm-energo/pre-commit-hooks
    rev: v6.0.0
    hooks:
      - id: check-yaml
      - id: check-json
  - repo: local
    hooks:
      - id: clang-format
        name: Format C and C++ files
        entry: clang-format -i --style=file
        language: system
        types_or: [c, c++]
      - id: cmake-format
        name: Format CMake files
        entry: cmake-format -i
        language: system
        files: '(^|/)CMakeLists\.txt$|\.cmake$'
      - id: cmake-lint
        name: Lint CMake files
        entry: cmake-lint
        language: system
        files: '(^|/)CMakeLists\.txt$|\.cmake$'
```

При выборе линтера добавь в корень `.cmake-format.yaml`. Эти настройки сохраняют разметку комментариев и согласуют проверку переноса скобок с форматтером.

```yaml
# Чтобы не слипались несколько маленьких комментарием в один или один большой
# не разбивался на маленькие
markup:
  enable_markup: false

# Проверка переноса скобочек. Если сделать cmake-format по всему проекту,
# то cmake-lint будет ругаться, что скобочки поставлены не правильно.
# Отключаем, чтобы cmake-lint не ругался на cmake-format.
lint:
  disabled_codes:
    - C0307
```

При отключении проверки CMake убери соответствующие локальные хуки. Сохрани хуки проекта для других языков. Для `language: system` проверь наличие выбранных программ в PATH — `clang-format`, `cmake-format`, `cmake-lint` (последние две входят в cmakelang). Для check-yaml и check-json нужен доступ к указанному Git-репозиторию хуков.

Проверь `pre-commit --version`. Если программа отсутствует, определи ОС и дай команду пользователю для его системы. Например, в Manjaro/Arch — `sudo pacman -S pre-commit`, в Debian/Ubuntu — `sudo apt install pre-commit`, в Fedora — `sudo dnf install pre-commit`, с установленным pipx — `pipx install pre-commit`. В каждом новом клоне выполни:

```sh
pre-commit validate-config
pre-commit install
```

Хук выполняется **до создания коммита**. После автоформатирования проверь diff, добавь исправления в индекс и повтори коммит. Для проверки всего дерева используй `pre-commit run --all-files`, учитывая, что форматтеры могут менять существующие файлы.

При подключении этапа `lint` запускай `clang-tidy` в GitLab CI. Для проектов на Qt добавляй Clazy. Локальные хуки проверяют YAML и JSON, форматируют C/C++ и проверяют формат и стиль CMake согласно настройкам проекта.

## GitLab CI

Проверь задачи и их правила в соседнем клоне `../ci-templates`, включая наследуемые `base.yml`. В проекте подключай публичные файлы задач через `include:project`. Ниже пример корневого `.gitlab-ci.yml` для библиотеки на Qt. Ссылка `ref: main` следует за изменениями общего репозитория.

```yaml
stages:
  - build/test
  - lint
  - changelogs
  - package
  - deploy
  - installcheck
  - release
  - kaiten

include:
  - project: avm-energo/ci-templates
    ref: main
    file:
      - /build_test/linux-debian.yml
      - /build_test/linux-fedora.yml
      - /build_test/windows-mingw-dynamic.yml
      - /build_test/windows-mingw-static.yml
      - /lint/clang-tidy.yml
      - /lint/clazy.yml # Для проектов на Qt
      - /changelogs/from-tags.yml
      - /package/amd64-deb-trixie.yml
      - /package/arm64-deb-trixie.yml
      - /package/armhf-deb-trixie.yml
      - /package/armhf-deb-bookworm.yml
      - /package/amd64-fc43.yml
      - /deploy/rserver.yml
      - /deploy/aptly.yml
      - /deploy/fedora.yml
      - /installcheck/amd64-deb-trixie.yml
      - /installcheck/arm64-deb-trixie.yml
      - /installcheck/armhf-deb-trixie.yml
      - /installcheck/armhf-deb-bookworm.yml
      - /installcheck/amd64-fc43.yml
      - /release/library.yml
      - /kaiten/link-mr.yml
```

| Этап | Когда запускается | Что получает и что делает |
|---|---|---|
| build/test | Push ветки или ручной запуск пайплайна через GitLab UI, без тегов | Запускает workflow `test` на Debian и Fedora для amd64. Он конфигурирует и собирает проект, затем запускает тесты, если они есть. Для Windows кросс-компилирует и линкует shared/static в двух задачах MinGW. |
| lint | Те же push/web без тега | Запускает `clang-tidy` и, для Qt, Clazy по отслеживаемым исходникам из `compile_commands.json`. Пресет `test` создаёт базу при конфигурации. Предупреждения выбранных проверок завершают задачу ошибкой. |
| changelogs | Тег `release-X.Y.Z` | Получает полную историю и теги. Передаёт два changelog в package артефактом на сутки. |
| package | Теги `dev-X.Y.Z`, `beta-X.Y.Z`, `release-X.Y.Z` | Экспортирует числовую версию как `AVM_PROJECT_VERSION`, запускает workflow, проверяет версию в метаданных каждого пакета. Артефакты доступны сутки. |
| deploy | Rserver — все три типа тегов. Aptly и Fedora — только release | Rserver раскладывает пакеты по SMB по проекту, каналу, версии и платформе. Aptly проверяет достижимость коммита из основной ветки и публикует DEB. Fedora подписывает RPM, проверяет подпись и обновляет репозиторий. |
| installcheck | Только release после публикации | В чистом образе устанавливает точную версию runtime и dev/devel из APT/DNF репозитория. |
| release | Тег `release-X.Y.Z` | Публикует DEB и RPM, включая пакеты разработки, в Generic Package Registry и добавляет ссылки в GitLab Release. Если подключён installcheck, выполняется после него. |
| kaiten | Pipeline типа `merge_request_event` | Ищет ссылку на карточку или `#123` в заголовке и описании MR, добавляет ссылку на MR в карточку. При отсутствии номера пропускает действие. Ошибка допустима. |

Здесь X, Y, Z — целые неотрицательные числа. Другие теги не запускают перечисленные tag jobs.

Задачи `lint` используют нативный пресет `test` с включённым `CMAKE_EXPORT_COMPILE_COMMANDS`. Для анализа достаточно конфигурации CMake. Если пресет называется иначе, задай `LINT_CMAKE_PRESET`. В CI-образе нужны выбранные анализаторы. Для этапа `release` включи Package Registry проекта.

| Формат | Образ | Архитектуры package и installcheck | Workflow |
|---|---|---|---|
| DEB | Debian Trixie | amd64, arm64, armhf | `amd64-deb`, `arm64-deb`, `armhf-deb` |
| DEB | Debian Bookworm | armhf | `armhf-deb` |
| RPM | Fedora 43 | x86_64 | `amd64-fc43` |

Сократи список `file` и `stages` согласно ответам. Сохрани порядок зависимых этапов. Для installcheck нужны опубликованные пакеты соответствующей версии, для deploy — артефакты package, для package — соответствующие workflow. Один лишь выбор ARM и RPM требует отдельного согласования сборочного образа и задач — готовая RPM-цепочка рассчитана на x86_64.

Переменные задаются в GitLab проекта или группы, Settings → CI/CD → Variables. Для Rserver нужны `SMB_HOST`, `SMB_SHARE`, `SMB_USER`, `SMB_PASSWORD`. Для Aptly — `APTLY_SSH_TARGET`, `APTLY_INBOX`, при необходимости `APTLY_SSH_PORT` и `APTLY_PUBLISH_ROOT`. Для Fedora — `RPM_SSH_TARGET`, `RPM_SIGNING_FPR` и файловые `RPM_SIGNING_PRIVATE_KEY`, `RPM_SIGNING_PASSPHRASE`. Оба SSH-деплоя используют файловые `SSH_PRIVATE_KEY` и `SSH_KNOWN_HOSTS`. Для Kaiten нужны `KAITEN_DOMAIN` и `KAITEN_API_TOKEN`.

### История релизов

Используй аннотированные теги `release-X.Y.Z`. Имя пакета генератор берёт из `CI_PROJECT_NAME`. Если имя отличается, задай `CHANGELOG_PACKAGE_NAME` для задачи changelogs. Для первой миграции перенеси старые записи из Debian changelog и RPM spec в аннотацию, пока история доступна. Пример содержимого `release-notes.txt` для перехода на версию 1.1.0:

```yaml
- Добавлена статическая библиотека в пакет разработки.
---
releases:
  - version: "1.0.0"
    date: "2026-01-15T12:00:00+03:00"
    packager: "Имя Фамилия <maintainer@example.org>"
    deb:
      distribution: unstable
      urgency: low
    changes:
      - Первый выпуск библиотеки.
```

При выпуске тег создаётся командой `git tag -a release-1.1.0 -F release-notes.txt`. Для следующих релизов достаточно списка изменений в аннотации. Генератор читает достижимые релизные теги по убыванию версии, берёт автора и дату из тега, а при встрече блока `releases` берёт из него более раннюю историю. GitLab передаёт `changelogs/deb/changelog` и `changelogs/rpm/changelog` следующему этапу. Создание стандарта или миграция сборки сами по себе не требуют публикации тега.

## Проверка результата миграции

1. Выполни `cmake --list-presets=all` и сверь имена со всеми активными jobs. Для Windows проверь оба выбранных режима в отдельных каталогах сборки. Для Linux проверь выбранные workflow в соответствующих образах, например `cmake --workflow --preset armhf-deb`.
2. Установи библиотеку во временный префикс через `cmake --install <build-dir> --prefix <prefix>`. Собери внешний потребитель через `find_package` и `target_link_libraries` для экспортируемых целей и проверь подключение через `add_subdirectory`. Если проект обещает статическую линковку с зависимостями, проверь её на внешнем потребителе.
3. Проверь архитектуру, версию, зависимости и содержимое выпускаемых компонентов (`dpkg-deb -I/-c` или `rpm -qpi/-qpl`). Если поставляется `.a`, проверь его наличие в пакете разработки. Для совместной поставки runtime и dev проверь точную зависимость между ними. Сверь ссылки и расположение истории для release и обнови README с рабочими командами.

### Что учитывать при сравнении с прежней libavm-zlib

Между основной веткой `main` (`e364855`) и `AddCICD` (`3d3e7c6`) изменилось 30 файлов. Для других проектов этот список служит памяткой при сверке:

- CMake минимум вырос с 3.12 до 3.25. Локальная версия библиотеки изменилась с 2.0.0 на 2.0.1, версия из окружения применяется только на верхнем уровне.
- Старые `VERSION.in`, `package/src/VERSION`, ручные Debian control/changelog и дерево rpmbuild со spec заменены компонентами CPack. Сверь со старой упаковкой имена, зависимости, лицензию и историю выпусков.
- В standalone shared-сборке появился статический архив. Изменились публичные определения компиляции, проверки large-file/visibility и флаги компилятора. Старая проверка fseeko и определение `HAVE_STATIC_BUILD` убраны. Эти изменения относятся к реализации zlib.
- Изменились экспорт CMake и имя cache-переменной пути установки. В прежнем Config потребители могли использовать `libavm-zlib::libavm-zlib` и `avm-energo::libavm-zlib`. В новой версии экспортируются цели без пространства имён. При переносе действующей библиотеки проверь эти сценарии у потребителей перед сменой интерфейса.
- Обновлены три Linux toolchain, MinGW перенесён в `cmake/arch`, добавлены пресеты, настройки форматтера и pre-commit. Прежние три CI-сборки заменены общими шаблонами. README описывает новую установку, упаковку и подключение, а `.gitignore` покрывает `/build*` и `/changelogs/`.