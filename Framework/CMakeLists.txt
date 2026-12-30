add_library(framework_headers INTERFACE)
target_include_directories(framework_headers
    INTERFACE
        ${PROJECT_SOURCE_DIR}/Framework/Inc)

add_library(framework_core STATIC
    Src/dev/dev_button.c
    Src/dev/dev_led.c
)
target_link_libraries(framework_core
    PUBLIC
        framework_headers
        framework_model_config)
ef_enable_warnings(framework_core)
