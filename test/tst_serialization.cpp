#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

#include <finvoice3/invoicerow.h>

#include <string>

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

TEST_CASE("Text round trips special characters Unicode and apparent XML as data",
          "[integration][serialization][escaping]")
{
    const std::string examples[] = {
        "Fish & Chips <tag> \"quoted\" 'single'",
        "</InvoiceFreeText><Injected>not markup</Injected><InvoiceFreeText>",
        u8"Ää Öö Åå – 漢字 😀",
        "First line\nSecond line\tIndented",
        "&amp; already looks escaped"
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION("Text '" << example << "'") {
            auto invoice = TestSupport::minimalInvoice();
            TestSupport::requireSubtag(*invoice->root(), "InvoiceFreeText", true).setValue(example);
            invoice->build();
            const std::string xml = invoice->toString();
            REQUIRE_NOTHROW(TestSupport::validateXml(xml));

            xmlpp::DomParser parser;
            parser.set_throw_messages(true);
            REQUIRE_NOTHROW(parser.parse_memory(xml));
            const auto &root = *parser.get_document()->get_root_node();
            REQUIRE(root.find("InvoiceDetails/InvoiceFreeText").size() == 1);
            CHECK(TestSupport::elementText(root, "InvoiceDetails/InvoiceFreeText") == example);
            CHECK(root.find(".//Injected").empty());
        }
    }
}

TEST_CASE("Attributes round trip quotes markup characters and Unicode without injection",
          "[integration][serialization][escaping]")
{
    // SchemeVersion is optional string content, unlike constrained scheme/code
    // attributes. These values are legal under ArticleGroupIdentifierType.
    const std::string examples[] = {
        "Version & <tag> \"v1\" 'single'",
        "\" Injected=\"yes",
        u8"Ää & 漢字 < > \" '"
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION("Attribute '" << example << "'") {
            auto invoice = TestSupport::minimalInvoice();
            Tag &group = TestSupport::requireSubtag(*invoice->root(), "ArticleGroupIdentifier", true);
            group.setValue("Products");
            group.setAttribute("SchemeVersion", example);
            invoice->build();
            REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));

            xmlpp::DomParser parser;
            parser.set_throw_messages(true);
            REQUIRE_NOTHROW(parser.parse_memory(invoice->toString()));
            const auto &groupXml = TestSupport::requireElement(*parser.get_document()->get_root_node(),
                                                               "InvoiceRow/ArticleGroupIdentifier");
            CHECK(groupXml.get_attribute_value("SchemeVersion") == example);
            CHECK(groupXml.get_attribute("Injected") == nullptr);
            CHECK(groupXml.find("*").empty());
        }
    }
}

TEST_CASE("Repeated leaf values preserve insertion order at their schema position",
          "[integration][serialization][ordering]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &details = TestSupport::requireSubtag(*invoice->root(), "InvoiceDetails");
    TestSupport::requireSubtag(details, "InvoiceFreeText").setValue("First note");
    TestSupport::requireSubtag(details, "InvoiceVatFreeText").setValue("VAT note");
    for (const std::string value : {"Second & note", "Third note"}) {
        auto note = std::make_unique<SimpleTag>("InvoiceFreeText", 62);
        note->setValue(value);
        details.addSubtag(note.release());
    }
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &root = *invoice->getDocument()->get_root_node();
    REQUIRE(root.find("InvoiceDetails/InvoiceFreeText").size() == 3);
    CHECK(TestSupport::elementText(root, "InvoiceDetails/InvoiceFreeText[1]") == "First note");
    CHECK(TestSupport::elementText(root, "InvoiceDetails/InvoiceFreeText[2]") == "Second & note");
    CHECK(TestSupport::elementText(root, "InvoiceDetails/InvoiceFreeText[3]") == "Third note");
    CHECK(root.find("InvoiceDetails/InvoiceVatFreeText/preceding-sibling::InvoiceFreeText").size() == 3);
}

TEST_CASE("Repeated complex invoice rows retain distinct values and insertion order",
          "[integration][serialization][ordering]")
{
    auto invoice = TestSupport::minimalInvoice();
    for (const std::string value : {"Second service", "Third service"}) {
        auto row = std::make_unique<InvoiceRow>();
        TestSupport::requireSubtag(*row, "ArticleName").setValue(value);
        invoice->root()->addSubtag(row.release());
    }
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &root = *invoice->getDocument()->get_root_node();
    REQUIRE(root.find("InvoiceRow").size() == 3);
    CHECK(TestSupport::elementText(root, "InvoiceRow[1]/ArticleName") == "Service");
    CHECK(TestSupport::elementText(root, "InvoiceRow[2]/ArticleName") == "Second service");
    CHECK(TestSupport::elementText(root, "InvoiceRow[3]/ArticleName") == "Third service");
}

TEST_CASE("Repeated builds do not duplicate document roots children or attributes",
          "[integration][serialization][lifecycle]")
{
    for (const bool b2b : {false, true}) {
        DYNAMIC_SECTION((b2b ? "B2B invoice" : "Minimal invoice")) {
            auto invoice = b2b ? TestSupport::finnishB2bInvoice() : TestSupport::minimalInvoice();
            invoice->build();
            const std::string original = invoice->toString();
            REQUIRE_NOTHROW(TestSupport::validateXml(original));
            for (int build = 0; build < 3; ++build) {
                CAPTURE(build);
                REQUIRE_NOTHROW(invoice->build());
                CHECK(invoice->toString() == original);
                REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
                xmlpp::DomParser parser;
                parser.set_throw_messages(true);
                REQUIRE_NOTHROW(parser.parse_memory(invoice->toString()));
                const auto &root = *parser.get_document()->get_root_node();
                CHECK(root.find("/Finvoice").size() == 1);
                CHECK(root.find("InvoiceRow").size() == (b2b ? 2 : 1));
                CHECK(root.find("@Version").size() == 1);
            }
        }
    }
}

TEST_CASE("Unused optional placeholders are omitted while the required empty EPI reference remains",
          "[integration][serialization]")
{
    auto invoice = TestSupport::minimalInvoice();
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &root = *invoice->getDocument()->get_root_node();
    CHECK(root.find("InvoiceDetails/OrderIdentifier").empty());
    CHECK(root.find("InvoiceDetails/InvoiceFreeText").empty());
    CHECK(root.find("InvoiceDetails/PaymentTermsDetails").empty());
    const std::string reference = "EpiDetails/EpiIdentificationDetails/EpiReference";
    REQUIRE(root.find(reference).size() == 1);
    CHECK(TestSupport::elementText(root, reference).empty());
}

TEST_CASE("Populated tag serializers agree after explicit compaction",
          "[unit][serialization]")
{
    ComplexTag tag("Details", 0);
    auto field = std::make_unique<SimpleTag>("Field", 0);
    field->setValue(u8"Ää & <text>");
    field->setAttribute("Label", "\"quoted\" & value");
    tag.addSubtag(field.release());
    tag.addSubtag(new SimpleTag("Unused", 1));
    tag.compact();

    xmlpp::Document direct;
    tag.toXml(direct.create_root_node("Wrapper"));
    xmlpp::Document built;
    tag.build(built.create_root_node("Wrapper")->add_child(tag.getName()));
    CHECK(direct.write_to_string_formatted() == built.write_to_string_formatted());
    CHECK(TestSupport::elementText(*direct.get_root_node(), "Details/Field") == u8"Ää & <text>");
    CHECK(TestSupport::requireElement(*built.get_root_node(), "Details/Field")
          .get_attribute_value("Label") == "\"quoted\" & value");
    CHECK(direct.get_root_node()->find("Details/Unused").empty());
    CHECK(built.get_root_node()->find("Details/Unused").empty());
    // Generic tag serialization is tested here, not a complete Finvoice document.
}
