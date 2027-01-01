get_filename_component(EF_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(EF_BAREMETAL_OS_INC
    "${EF_REPO_ROOT}/Platform/OS/BareMetal/Inc")
set(EF_BAREMETAL_OS_TIME_SRC
    "${EF_REPO_ROOT}/Platform/OS/BareMetal/Src/os_time_baremetal.c")

function(ef_add_contract_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            framework_headers)
    ef_enable_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
endfunction()

ef_add_contract_test(test_os_time_contract
    ${CMAKE_CURRENT_SOURCE_DIR}/os_time/test_os_time_contract.c
    ${EF_BAREMETAL_OS_TIME_SRC})
target_include_directories(test_os_time_contract
    PRIVATE
        ${EF_BAREMETAL_OS_INC})

ef_add_contract_test(test_hal_uart_contract
    ${CMAKE_CURRENT_SOURCE_DIR}/uart/test_hal_uart_contract.c
    ${EF_REPO_ROOT}/Tests/Unit/fake_hal_uart.c)
target_include_directories(test_hal_uart_contract
    PRIVATE
        ${EF_REPO_ROOT}/Tests/Unit)

ef_add_contract_test(test_hal_spi_contract
    ${CMAKE_CURRENT_SOURCE_DIR}/spi/test_hal_spi_contract.c
    ${EF_REPO_ROOT}/Tests/Unit/fake_hal_spi.c)
target_include_directories(test_hal_spi_contract
    PRIVATE
        ${EF_REPO_ROOT}/Tests/Unit)

ef_add_contract_test(test_hal_i2c_contract
    ${CMAKE_CURRENT_SOURCE_DIR}/i2c/test_hal_i2c_contract.c
    ${EF_REPO_ROOT}/Tests/Unit/fake_hal_i2c.c)
target_include_directories(test_hal_i2c_contract
    PRIVATE
        ${EF_REPO_ROOT}/Tests/Unit)
