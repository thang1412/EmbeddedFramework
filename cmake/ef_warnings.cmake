# Target-scoped warning profile for EmbeddedFramework CMake targets.

function(ef_enable_warnings target)
    target_compile_options(${target} PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang>:-Wall>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wextra>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wpedantic>
        $<$<C_COMPILER_ID:GNU,Clang>:-Werror>
        $<$<C_COMPILER_ID:ARMClang>:-Wall>
        $<$<C_COMPILER_ID:ARMClang>:-Wextra>)
endfunction()
