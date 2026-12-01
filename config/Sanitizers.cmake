if(FINVOICE_ENABLE_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    message(FATAL_ERROR "FINVOICE_ENABLE_SANITIZERS requires GCC or Clang")
endif()

function(finvoice_enable_sanitizers target)
    if(FINVOICE_ENABLE_SANITIZERS)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=all
            -fno-omit-frame-pointer
        )
        # Static archives have no link step. Propagate runtime link requirements
        # to executables (including consumers of an instrumented installation).
        target_link_options(${target} PUBLIC
            -fsanitize=address,undefined
            -fno-sanitize-recover=all
        )
    endif()
endfunction()
