find_package(Qt6 REQUIRED COMPONENTS Test)

get_target_property(RETOM_MOC_EXECUTABLE Qt6::moc IMPORTED_LOCATION)

# Добавляет QtTest-исполняемый файл и регистрирует его в ctest.
function(retom_add_test name)
  set(moc_include_dir "${CMAKE_CURRENT_BINARY_DIR}/${name}_autogen/include")
  file(MAKE_DIRECTORY "${moc_include_dir}")
  # CI-линт запускает clang-tidy по compile_commands.json сразу после
  # конфигурации, до запуска AUTOMOC, поэтому .moc для #include "*.moc" создаём
  # сразу (при сборке AUTOMOC перегенерирует тот же файл).
  execute_process(
    COMMAND "${RETOM_MOC_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/${name}.cpp"
            -o "${moc_include_dir}/${name}.moc" COMMAND_ERROR_IS_FATAL ANY)
  add_executable(${name} ${name}.cpp)
  set_target_properties(${name} PROPERTIES AUTOMOC ON)
  target_link_libraries(${name} PRIVATE ${PROJECT_NAME} Qt6::Test)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

retom_add_test(test_framing)
retom_add_test(test_protocol)
retom_add_test(test_driver)
