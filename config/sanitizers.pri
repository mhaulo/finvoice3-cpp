# Opt-in instrumentation for both the static library and the test executable.
# Normal builds are unchanged. Select a debug build for useful stack traces.
contains(CONFIG, finvoice_sanitize) {
    !contains(QMAKE_COMPILER, gcc):!contains(QMAKE_COMPILER, clang) {
        error("finvoice_sanitize requires a GCC-compatible or Clang qmake toolchain")
    }

    FINVOICE_SANITIZER_FLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all
    QMAKE_CFLAGS += $$FINVOICE_SANITIZER_FLAGS -fno-omit-frame-pointer
    QMAKE_CXXFLAGS += $$FINVOICE_SANITIZER_FLAGS -fno-omit-frame-pointer
    QMAKE_LFLAGS += $$FINVOICE_SANITIZER_FLAGS
    message("Finvoice AddressSanitizer and UndefinedBehaviorSanitizer enabled")
}
