# Базовая настройка пакета, его описание
# cmake-lint: disable=C0301
# https://cmake.org/cmake/help/latest/module/CPack.html#variables-common-to-all-cpack-generators
set(CPACK_PACKAGE_NAME ${PROJECT_NAME})
set(CPACK_PACKAGE_VENDOR "AVM-Energo")
set(CPACK_PACKAGE_CONTACT "AVM-Energo <support@avmenergo.ru>")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_HOMEPAGE_URL ${PROJECT_HOMEPAGE_URL})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_DESCRIPTION "${PROJECT_DESCRIPTION}")
set(CPACK_COMPONENT_RUNTIME_DESCRIPTION "${CPACK_PACKAGE_DESCRIPTION}")
set(CPACK_COMPONENT_DEV_DESCRIPTION
    "${CPACK_PACKAGE_DESCRIPTION}\n\nHeaders, static archive and CMake files for ${PROJECT_NAME}."
)

set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/packages")
set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_THREADS 0)
set(CPACK_GENERATOR DEB RPM)
set(CPACK_DEB_COMPONENT_INSTALL ON)
set(CPACK_RPM_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL dev)
if(BUILD_SHARED_LIBS)
  list(APPEND CPACK_COMPONENTS_ALL runtime)
  set(CPACK_COMPONENT_DEV_DEPENDS runtime)
endif()

set(OS_RELEASE "/etc/os-release")
set(DISTRO_TAG "unknown")

if(EXISTS "${OS_RELEASE}")
  file(STRINGS "${OS_RELEASE}" OS_RELEASE_LINES REGEX "^(ID|VERSION_ID)=")

  foreach(line IN LISTS OS_RELEASE_LINES)
    string(REGEX REPLACE "^[^=]+=" "" VALUE "${line}")
    string(REPLACE "\"" "" VALUE "${VALUE}")

    if(line MATCHES "^ID=")
      set(DISTRO_ID "${VALUE}")
    elseif(line MATCHES "^VERSION_ID=")
      set(DISTRO_VERSION "${VALUE}")
    endif()
  endforeach()

  if(DISTRO_ID AND DISTRO_VERSION)
    if(DISTRO_ID STREQUAL "debian")
      set(DISTRO_TAG "deb${DISTRO_VERSION}")
    elseif(DISTRO_ID STREQUAL "fedora")
      set(DISTRO_TAG "fc${DISTRO_VERSION}")
    else()
      set(DISTRO_TAG "${DISTRO_ID}${DISTRO_VERSION}")
    endif()
  endif()
endif()

# Архитектура целевой платформы выбирается из toolchain, а не из хоста.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(amd64|x86_64)$")
  set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE amd64)
  set(CPACK_RPM_PACKAGE_ARCHITECTURE x86_64)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
  set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE arm64)
  set(CPACK_RPM_PACKAGE_ARCHITECTURE aarch64)
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "arm")
  set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE armhf)
  set(CPACK_RPM_PACKAGE_ARCHITECTURE armv7hl)
else()
  message(WARNING "Unsupported architecture: ${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(CI_COMMIT_TAG "")
if(DEFINED ENV{CI_COMMIT_TAG})
  set(CI_COMMIT_TAG "$ENV{CI_COMMIT_TAG}")
endif()

include(${CMAKE_CURRENT_LIST_DIR}/gen/deb.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/gen/rpm.cmake)

# Сначала надо задать все настройки CPack, а уже потом его подключать, чтобы он
# подтянул их.
include(CPack)
