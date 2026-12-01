cmake_minimum_required(VERSION 3.20)

project(finvoice3 VERSION 0.2.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(FINVOICE_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
include(config/Sanitizers.cmake)

find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBXMLPP REQUIRED IMPORTED_TARGET GLOBAL libxml++-2.6)

add_subdirectory(lib)
if(BUILD_TESTING)
    add_subdirectory(test)
endif()

configure_package_config_file(
    config/finvoice3Config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/finvoice3Config.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/finvoice3"
    PATH_VARS CMAKE_INSTALL_DATADIR
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/finvoice3ConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(EXPORT finvoice3Targets
    FILE finvoice3Targets.cmake
    NAMESPACE finvoice3::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/finvoice3"
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/finvoice3Config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/finvoice3ConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/finvoice3"
)
