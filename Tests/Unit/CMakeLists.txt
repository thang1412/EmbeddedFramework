add_library(test_fakes STATIC
    fake_hal_gpio.c
    fake_hal_i2c.c
    fake_hal_spi.c
    fake_hal_uart.c
    fake_os_time.c
)
target_include_directories(test_fakes
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test_fakes
    PUBLIC
        framework_headers)
ef_enable_warnings(test_fakes)

function(ef_add_unit_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            framework_core
            framework_headers
            test_fakes)
    ef_enable_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
endfunction()

ef_add_unit_test(test_common test_common.c)
ef_add_unit_test(test_common_assert_disabled test_common_assert_disabled.c)
target_compile_definitions(test_common_assert_disabled
    PRIVATE
        FW_ASSERT_ENABLED=0)
ef_add_unit_test(test_hal_gpio test_hal_gpio.c)
ef_add_unit_test(test_hal_i2c test_hal_i2c.c)
ef_add_unit_test(test_hal_spi test_hal_spi.c)
ef_add_unit_test(test_hal_uart test_hal_uart.c)
ef_add_unit_test(test_dev_led test_dev_led.c)
ef_add_unit_test(test_dev_button test_dev_button.c)
ef_add_unit_test(test_common_time test_common_time.c)
ef_add_unit_test(test_os_time test_os_time.c)
