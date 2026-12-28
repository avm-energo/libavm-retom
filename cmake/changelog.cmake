if(NOT CPACK_GENERATOR STREQUAL "DEB")
  return()
endif()

set(CHANGELOG_FILE "${CMAKE_CURRENT_LIST_DIR}/../changelogs/deb/changelog")
set(COMPRESSED_CHANGELOG "${CPACK_TOPLEVEL_DIRECTORY}/changelog.Debian.gz")
find_program(GZIP_EXECUTABLE gzip REQUIRED)

execute_process(
  COMMAND "${GZIP_EXECUTABLE}" -9 -n -c "${CHANGELOG_FILE}"
  OUTPUT_FILE "${COMPRESSED_CHANGELOG}" COMMAND_ERROR_IS_FATAL ANY)

foreach(component IN LISTS CPACK_COMPONENTS_ALL)
  string(TOUPPER "${component}" component_upper)
  set(PACKAGE_NAME "${CPACK_DEBIAN_${component_upper}_PACKAGE_NAME}")
  file(
    COPY "${COMPRESSED_CHANGELOG}"
    DESTINATION
      "${CPACK_TEMPORARY_DIRECTORY}/${component}/usr/share/doc/${PACKAGE_NAME}")
endforeach()
