isEmpty(CATCH2_INSTALL_DIR):CATCH2_INSTALL_DIR=$$(CATCH2_INSTALL_DIR)

isEmpty(CATCH2_INSTALL_DIR) {
    CATCH2_INSTALL_DIR = "" # set by QC
    !isEmpty(CATCH2_INSTALL_DIR) {
        warning("Using Catch2 installation specified at Qt Creator wizard.")
        message("Set CATCH2_INSTALL_DIR as environment variable or qmake variable to get rid of this message")
    } else {
        message("Using Catch2 from system - set CATCH2_INSTALL_DIR if it cannot be found automatically.")
    }
}

!isEmpty(CATCH2_INSTALL_DIR): {
    INCLUDEPATH *= "$$CATCH2_INSTALL_DIR/include"

    # Catch2 v2 is header-only; v3 needs the library, but not Catch2Main
    # because main.cpp supplies our own runner.
    exists("$$CATCH2_INSTALL_DIR/include/catch2/catch_session.hpp") {
        LIBS *= -L"$$CATCH2_INSTALL_DIR/lib" -lCatch2
    } else:!exists("$$CATCH2_INSTALL_DIR/include/catch2/catch.hpp") {
        error("Catch2 headers not found in CATCH2_INSTALL_DIR/include")
    }
} else {
    # The catch2 package supplies no library flags for v2 and -lCatch2 for v3.
    CONFIG += link_pkgconfig
    packagesExist(catch2) {
        PKGCONFIG += catch2
    } else {
        error("Catch2 not found via pkg-config; set CATCH2_INSTALL_DIR to its installation prefix")
    }
}
