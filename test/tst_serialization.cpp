#include "support/catch.h"
#include "support/invoicefixtures.h"

TEST_CASE("An empty model can be serialized as well formed XML",
          "[integration][serialization][foundation]")
{
    Finvoice3 invoice;
    invoice.build();

    xmlpp::DomParser parser;
    parser.set_throw_messages(true);
    REQUIRE_NOTHROW(parser.parse_memory(invoice.toString()));
    REQUIRE(parser.get_document() != nullptr);
    REQUIRE(parser.get_document()->get_root_node()->get_name() == "Finvoice");
    // Well-formedness is deliberately not a claim of schema validity.
}

TEST_CASE("Fixed invoice inputs serialize deterministically",
          "[integration][serialization][foundation]")
{
    auto first = TestSupport::finnishB2bInvoice();
    auto second = TestSupport::finnishB2bInvoice();
    first->build();
    second->build();
    REQUIRE(first->toString() == second->toString());
}
