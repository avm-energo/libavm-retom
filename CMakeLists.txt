cmake_minimum_required(VERSION 3.25)

set(AVM_RETOM_VERSION 1.0.2)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR
   AND DEFINED ENV{AVM_PROJECT_VERSION}) # cmake-lint: disable=W0106
  if(NOT "$ENV{AVM_PROJECT_VERSION}" STREQUAL "")
    set(AVM_RETOM_VERSION "$ENV{AVM_PROJECT_VERSION}")
  endif()
endif()

project(
  libavm-retom
  VERSION ${AVM_RETOM_VERSION}
  LANGUAGES CXX
  DESCRIPTION "RETOM-51 test-bench driver library for AVM-Energo projects"
  HOMEPAGE_URL "https://git.avmenergo.ru/avm-energo/libavm-retom")

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

find_package(Qt6 REQUIRED COMPONENTS Core SerialPort)

set(RETOM_PUBLIC_HEADERS
    include/libavm-retom/bootstrap.h include/libavm-retom/driver.h
    include/libavm-retom/framing.h include/libavm-retom/protocol.h
    include/libavm-retom/retom_export.h include/libavm-retom/transport.h)

set(RETOM_SOURCES src/bootstrap.cpp src/driver.cpp src/framing.cpp
                  src/protocol.cpp src/transport.cpp ${RETOM_PUBLIC_HEADERS})

add_library(${PROJECT_NAME} ${RETOM_SOURCES})
set(RETOM_INSTALL_TARGETS ${PROJECT_NAME})

if(BUILD_SHARED_LIBS)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE RETOM_EXPORTS
    INTERFACE RETOM_IMPORTS)
  if(PROJECT_IS_TOP_LEVEL)
    add_library(${PROJECT_NAME}-static STATIC ${RETOM_SOURCES})
    target_compile_definitions(${PROJECT_NAME}-static PUBLIC HAVE_STATIC_BUILD)
    list(APPEND RETOM_INSTALL_TARGETS ${PROJECT_NAME}-static)
  endif()
else()
  target_compile_definitions(${PROJECT_NAME} PUBLIC HAVE_STATIC_BUILD)
endif()

foreach(retom_target IN LISTS RETOM_INSTALL_TARGETS)
  set_target_properties(
    ${retom_target}
    PROPERTIES AUTOMOC ON
               CXX_STANDARD 17
               CXX_STANDARD_REQUIRED ON
               POSITION_INDEPENDENT_CODE ON
               PREFIX ""
               VERSION ${PROJECT_VERSION}
               SOVERSION ${PROJECT_VERSION_MAJOR})
  if(NOT MSVC AND retom_target STREQUAL "${PROJECT_NAME}-static")
    set_target_properties(${retom_target} PROPERTIES OUTPUT_NAME
                                                     ${PROJECT_NAME})
  endif()
  target_compile_definitions(${retom_target} PUBLIC CMAKE_CONFIG)
  target_include_directories(
    ${retom_target}
    PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
           "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  target_link_libraries(${retom_target} PUBLIC Qt6::Core Qt6::SerialPort)
  if(MSVC)
    target_compile_options(${retom_target} PRIVATE /W4)
  else()
    target_compile_options(${retom_target} PRIVATE -Wall -Wextra -Wpedantic
                                                   -Wno-nullability-extension)
  endif()
endforeach()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  option(RETOM_BUILD_TESTS "Build QtTest-based offline unit tests" ON)
  if(BUILD_TESTING AND RETOM_BUILD_TESTS)
    add_subdirectory(tests)
  endif()
  option(RETOM_BUILD_EXAMPLES "Build usage examples" ON)
  if(RETOM_BUILD_EXAMPLES)
    add_subdirectory(examples)
  endif()
  option(RETOM_BUILD_TOOLS "Build live-hardware diagnostic tools" ON)
  if(RETOM_BUILD_TOOLS)
    add_subdirectory(tools)
  endif()
endif()

set(PROJECT_INSTALL_CMAKEDIR
    "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}"
    CACHE STRING "Path to ${PROJECT_NAME} CMake files")

install(
  TARGETS ${RETOM_INSTALL_TARGETS}
  EXPORT ${PROJECT_NAME}_Targets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
          COMPONENT runtime
          NAMELINK_COMPONENT dev
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT dev)

install(
  DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  COMPONENT dev
  FILES_MATCHING
  PATTERN "*.h")

write_basic_package_version_file(
  "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)

configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in"
  "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
  INSTALL_DESTINATION "${PROJECT_INSTALL_CMAKEDIR}")

install(
  EXPORT ${PROJECT_NAME}_Targets
  FILE ${PROJECT_NAME}Targets.cmake
  NAMESPACE ${PROJECT_NAME}::
  DESTINATION "${PROJECT_INSTALL_CMAKEDIR}"
  COMPONENT dev)

install(
  FILES "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
  DESTINATION "${PROJECT_INSTALL_CMAKEDIR}"
  COMPONENT dev)

if(PROJECT_IS_TOP_LEVEL)
  include(cmake/cpack-options.cmake)
endif()
