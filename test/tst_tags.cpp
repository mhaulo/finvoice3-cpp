#include "support/catch.h"
#include "support/invoicefixtures.h"

#include <stdexcept>

TEST_CASE("Tag lookup distinguishes direct recursive and missing children",
          "[unit][tags][foundation]")
{
    Finvoice3 invoice;
    Tag &root = *invoice.root();

    REQUIRE(root.findSubtag("MessageTransmissionDetails") != nullptr);
    REQUIRE(root.findSubtag("MessageSenderDetails") == nullptr);
    REQUIRE(root.findSubtag("MessageSenderDetails", true) != nullptr);
    REQUIRE(root.findSubtag("NotAFinvoiceElement", true) == nullptr);
}

TEST_CASE("Fixture lookup reports missing tags without dereferencing null",
          "[unit][fixtures][foundation]")
{
    Finvoice3 invoice;
    REQUIRE_THROWS_AS(TestSupport::requireSubtag(*invoice.root(), "NotAFinvoiceElement"),
                      std::runtime_error);
}
