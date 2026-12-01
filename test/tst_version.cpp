#include "support/catch.h"

#include <finvoice3/finvoice3.h>

#include <string>

TEST_CASE("Version string agrees with the numeric version API", "[unit][version][foundation]")
{
    const std::string expected = std::to_string(Finvoice3::versionMajor()) + "."
            + std::to_string(Finvoice3::versionMinor()) + "."
            + std::to_string(Finvoice3::versionRevision());

    REQUIRE_FALSE(Finvoice3::version().empty());
    REQUIRE(Finvoice3::version() == expected);
    REQUIRE(Finvoice3::versionMajor() == VERSION_MAJOR);
    REQUIRE(Finvoice3::versionMinor() == VERSION_MINOR);
    REQUIRE(Finvoice3::versionRevision() == VERSION_REVISION);
}
