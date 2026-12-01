set(FINVOICE_CATCH2_DISCOVERY "AUTO" CACHE STRING "Catch2 discovery: AUTO, CONFIG or PKGCONFIG")
set_property(CACHE FINVOICE_CATCH2_DISCOVERY PROPERTY STRINGS AUTO CONFIG PKGCONFIG)
set(FINVOICE_CATCH2_PREFIX "" CACHE PATH "Optional exclusive Catch2 CMake-package installation prefix")
if(NOT FINVOICE_CATCH2_DISCOVERY MATCHES "^(AUTO|CONFIG|PKGCONFIG)$")
    message(FATAL_ERROR "FINVOICE_CATCH2_DISCOVERY must be AUTO, CONFIG or PKGCONFIG")
endif()

if(FINVOICE_CATCH2_PREFIX)
    if(FINVOICE_CATCH2_DISCOVERY STREQUAL "PKGCONFIG")
        message(FATAL_ERROR "FINVOICE_CATCH2_PREFIX cannot be combined with PKGCONFIG discovery")
    endif()
    # Explicit matrix selections must not silently fall back to another
    # system-installed Catch version if the requested prefix is incomplete.
    unset(Catch2_DIR CACHE)
    unset(Catch2_DIR)
    find_package(Catch2 CONFIG REQUIRED PATHS "${FINVOICE_CATCH2_PREFIX}" NO_DEFAULT_PATH)
elseif(NOT FINVOICE_CATCH2_DISCOVERY STREQUAL "PKGCONFIG")
    if(FINVOICE_CATCH2_DISCOVERY STREQUAL "CONFIG")
        find_package(Catch2 CONFIG REQUIRED)
    else()
        find_package(Catch2 CONFIG QUIET)
    endif()
endif()

if(TARGET Catch2::Catch2 AND NOT FINVOICE_CATCH2_DISCOVERY STREQUAL "PKGCONFIG")
    set(FINVOICE_CATCH2_TARGET Catch2::Catch2)
    set(FINVOICE_CATCH2_VERSION "${Catch2_VERSION}")
else()
    pkg_check_modules(CATCH2 REQUIRED IMPORTED_TARGET catch2)
    set(FINVOICE_CATCH2_TARGET PkgConfig::CATCH2)
    set(FINVOICE_CATCH2_VERSION "${CATCH2_VERSION}")
endif()
if(FINVOICE_CATCH2_VERSION VERSION_LESS 2 OR NOT FINVOICE_CATCH2_VERSION VERSION_LESS 4)
    message(FATAL_ERROR "Catch2 v2 or v3 is required; found '${FINVOICE_CATCH2_VERSION}'")
endif()
message(STATUS "Using Catch2 ${FINVOICE_CATCH2_VERSION} (${FINVOICE_CATCH2_DISCOVERY})")

add_executable(finvoice3_tests
    main.cpp
    support/invoicefixtures.cpp
    support/xmlhelpers.cpp
    tst_lifecycle.cpp
    tst_schema_boundaries.cpp
    tst_schema_mapping.cpp
    tst_schema_regressions.cpp
    tst_schema_validation.cpp
    tst_serialization.cpp
    tst_tags.cpp
    tst_test_support.cpp
    tst_version.cpp
)
# The project supplies its own main; do not link Catch2::Catch2WithMain.
target_link_libraries(finvoice3_tests PRIVATE finvoice3::finvoice3 ${FINVOICE_CATCH2_TARGET})
set_target_properties(finvoice3_tests PROPERTIES CXX_EXTENSIONS OFF)
finvoice_enable_sanitizers(finvoice3_tests)

set(FINVOICE_SCHEMA_PATH "${PROJECT_SOURCE_DIR}/lib/Finvoice3.0.xsd")
configure_file(support/test_config.h.in test_config.h @ONLY)
target_include_directories(finvoice3_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# Register the complete Catch suite once, identically for either Catch version
# and either dependency-discovery method. No regressions are hidden by default.
set(FINVOICE_TEST_FILTER "" CACHE STRING "Explicit optional Catch2 filter for CTest (empty means all tests)")
add_test(NAME finvoice3.tests COMMAND finvoice3_tests ${FINVOICE_TEST_FILTER})
set_tests_properties(finvoice3.tests PROPERTIES
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    LABELS "cpp"
)

# Let automation locate the executable without assuming a generator's layout.
file(GENERATE OUTPUT "${PROJECT_BINARY_DIR}/test-executable-$<CONFIG>.txt"
    CONTENT "$<TARGET_FILE:finvoice3_tests>\n")

find_package(Python3 3.8 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME finvoice3.matrix_runner
        COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover
            -s "${CMAKE_CURRENT_SOURCE_DIR}" -p test_run_matrix.py -v
    )
    set_tests_properties(finvoice3.matrix_runner PROPERTIES LABELS "infrastructure")
endif()
