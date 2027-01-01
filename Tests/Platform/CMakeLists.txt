get_filename_component(EF_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(EF_STM32F446RE_DRIVER_INC
    "${EF_REPO_ROOT}/Platform/STM32/STM32F4/STM32F446RE/Driver/Inc")
set(EF_STM32F446RE_DRIVER_SRC
    "${EF_REPO_ROOT}/Platform/STM32/STM32F4/STM32F446RE/Driver/Src")
set(EF_STM32F446RE_COMMON_DRIVER_SRC
    "${EF_STM32F446RE_DRIVER_SRC}/stm32f446xx_common_driver.c")
set(EF_STM32F446RE_HAL_DIR
    "${EF_REPO_ROOT}/Platform/STM32/STM32F4/STM32F446RE/HAL")
set(EF_BAREMETAL_OS_INC
    "${EF_REPO_ROOT}/Platform/OS/BareMetal/Inc")
set(EF_BAREMETAL_OS_TIME_SRC
    "${EF_REPO_ROOT}/Platform/OS/BareMetal/Src/os_time_baremetal.c")

function(ef_add_platform_test target)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target}
        PRIVATE
            framework_headers)
    ef_enable_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
endfunction()

function(ef_add_stm32f446re_driver_test target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target}
        PRIVATE
            ${EF_STM32F446RE_DRIVER_INC})
    ef_enable_warnings(${target})
    # Host driver tests exercise register helpers whose pointer-width casts are
    # intentional; keep this suppression scoped to the driver host tests only.
    target_compile_options(${target} PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang>:-Wno-int-to-pointer-cast>)
    add_test(NAME ${target} COMMAND ${target})
endfunction()

ef_add_stm32f446re_driver_test(test_common_driver
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_common_driver.c
    ${EF_STM32F446RE_COMMON_DRIVER_SRC})

ef_add_stm32f446re_driver_test(test_crc_driver
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_crc_driver.c
    ${EF_STM32F446RE_DRIVER_SRC}/stm32f446xx_crc_driver.c
    ${EF_STM32F446RE_COMMON_DRIVER_SRC})

ef_add_stm32f446re_driver_test(test_usart_driver
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_usart_driver.c
    ${EF_STM32F446RE_DRIVER_SRC}/stm32f446xx_usart_driver.c
    ${EF_STM32F446RE_COMMON_DRIVER_SRC})

ef_add_stm32f446re_driver_test(test_spi_driver
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_spi_driver.c
    ${EF_STM32F446RE_DRIVER_SRC}/stm32f446xx_spi_driver.c
    ${EF_STM32F446RE_COMMON_DRIVER_SRC})

ef_add_stm32f446re_driver_test(test_i2c_driver
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_i2c_driver.c
    ${EF_STM32F446RE_DRIVER_SRC}/stm32f446xx_i2c_driver.c
    ${EF_STM32F446RE_COMMON_DRIVER_SRC})

ef_add_platform_test(test_os_time_baremetal
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_os_time_baremetal.c
    ${EF_BAREMETAL_OS_TIME_SRC})
target_include_directories(test_os_time_baremetal
    PRIVATE
        ${EF_BAREMETAL_OS_INC})

ef_add_platform_test(test_stm32f4_os_time_provider
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_stm32f4_os_time_provider.c
    ${EF_STM32F446RE_HAL_DIR}/stm32f4_os_time_provider.c)
target_include_directories(test_stm32f4_os_time_provider
    PRIVATE
        ${EF_STM32F446RE_DRIVER_INC}
        ${EF_STM32F446RE_HAL_DIR}
        ${EF_BAREMETAL_OS_INC})
target_compile_options(test_stm32f4_os_time_provider PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-Wno-int-to-pointer-cast>)

ef_add_platform_test(test_stm32f4_hal_uart
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_stm32f4_hal_uart.c
    ${EF_STM32F446RE_HAL_DIR}/stm32f4_hal_uart.c)
target_include_directories(test_stm32f4_hal_uart
    PRIVATE
        ${EF_STM32F446RE_DRIVER_INC}
        ${EF_STM32F446RE_HAL_DIR})
target_compile_options(test_stm32f4_hal_uart PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-Wno-int-to-pointer-cast>)

ef_add_platform_test(test_stm32f4_hal_spi
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_stm32f4_hal_spi.c
    ${EF_STM32F446RE_HAL_DIR}/stm32f4_hal_spi.c)
target_include_directories(test_stm32f4_hal_spi
    PRIVATE
        ${EF_STM32F446RE_DRIVER_INC}
        ${EF_STM32F446RE_HAL_DIR})
target_compile_options(test_stm32f4_hal_spi PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-Wno-int-to-pointer-cast>)

ef_add_platform_test(test_stm32f4_hal_i2c
    ${CMAKE_CURRENT_SOURCE_DIR}/STM32F446RE/test_stm32f4_hal_i2c.c
    ${EF_STM32F446RE_HAL_DIR}/stm32f4_hal_i2c.c)
target_include_directories(test_stm32f4_hal_i2c
    PRIVATE
        ${EF_STM32F446RE_DRIVER_INC}
        ${EF_STM32F446RE_HAL_DIR})
target_compile_options(test_stm32f4_hal_i2c PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang>:-Wno-int-to-pointer-cast>)
