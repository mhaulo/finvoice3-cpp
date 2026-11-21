#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

using TestSupport::elementText;
using TestSupport::requireElement;

TEST_CASE("Minimal populated invoice validates against the authoritative schema",
          "[integration][schema][foundation]")
{
    auto invoice = TestSupport::minimalInvoice();
    invoice->build();

    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    REQUIRE(invoice->validate(TestSupport::schemaPath()));

    const xmlpp::Element &root = *invoice->getDocument()->get_root_node();
    REQUIRE(root.get_name() == "Finvoice");
    REQUIRE(root.get_attribute_value("Version") == "3.0");
    REQUIRE(root.find("InvoiceRow").size() == 1);
    REQUIRE(elementText(root, "InvoiceDetails/InvoiceNumber") == "MINIMAL-1");
    REQUIRE(root.find("MessageTransmissionDetails").empty());
    REQUIRE(root.find("InvoiceDetails/VatSpecificationDetails").empty());
}

TEST_CASE("Finnish B2B invoice validates with parties VAT payment terms and multiple rows",
          "[integration][schema][foundation]")
{
    auto invoice = TestSupport::finnishB2bInvoice();
    invoice->build();

    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    REQUIRE(invoice->validate(TestSupport::schemaPath()));

    const xmlpp::Element &root = *invoice->getDocument()->get_root_node();
    REQUIRE(elementText(root, "SellerPartyDetails/SellerOrganisationName") == "Pullin Musiikki Oy");
    REQUIRE(elementText(root, "BuyerPartyDetails/BuyerOrganisationName") == "Sensorit Oy");
    REQUIRE(elementText(root, "SellerPartyDetails/SellerPostalAddressDetails/CountryCode") == "FI");
    REQUIRE(elementText(root, "BuyerPartyDetails/BuyerPostalAddressDetails/CountryCode") == "FI");
    REQUIRE(elementText(root, "MessageTransmissionDetails/MessageDetails/MessageTimeStamp")
            == "2018-12-03T12:00:00Z");
    REQUIRE(elementText(root, "InvoiceDetails/InvoiceDate") == "20181203");
    REQUIRE(elementText(root, "InvoiceDetails/PaymentTermsDetails/InvoiceDueDate") == "20181217");
    REQUIRE(elementText(root, "InvoiceDetails/PaymentTermsDetails/PaymentTermsFreeText")
            == "14 päivää netto");
    REQUIRE(elementText(root, "InvoiceDetails/VatSpecificationDetails/VatBaseAmount") == "125,00");
    REQUIRE(elementText(root, "InvoiceDetails/VatSpecificationDetails/VatRateAmount") == "30,00");
    REQUIRE(elementText(root, "InvoiceDetails/InvoiceTotalVatIncludedAmount") == "155,00");
    REQUIRE(requireElement(root, "InvoiceDetails/InvoiceTotalVatIncludedAmount")
            .get_attribute_value("AmountCurrencyIdentifier") == "EUR");
    REQUIRE(root.find("InvoiceRow").size() == 2);
    REQUIRE(elementText(root, "InvoiceRow[1]/RowPositionIdentifier") == "1");
    REQUIRE(elementText(root, "InvoiceRow[2]/RowPositionIdentifier") == "2");
    REQUIRE(elementText(root, "InvoiceRow[1]/ArticleName") == "Sisustustaulu");
    REQUIRE(elementText(root, "InvoiceRow[2]/ArticleName") == "Asennus");
    REQUIRE(elementText(root, "InvoiceRow[1]/InvoicedQuantity") == "2");
    REQUIRE(elementText(root, "InvoiceRow[2]/InvoicedQuantity") == "1");
    REQUIRE(requireElement(root, "InvoiceRow[1]/InvoicedQuantity")
            .get_attribute_value("QuantityUnitCodeUN") == "C62");
    REQUIRE(elementText(root, "EpiDetails/EpiPaymentInstructionDetails/EpiInstructedAmount") == "155,00");
    REQUIRE(elementText(root, "EpiDetails/EpiPaymentInstructionDetails/EpiDateOptionDate") == "20181217");
}

TEST_CASE("Schema helpers reject a missing required invoice number",
          "[integration][schema][foundation]")
{
    auto invoice = TestSupport::minimalInvoice();
    TestSupport::requireSubtag(*invoice->root(), "InvoiceNumber", true).setValue("");
    invoice->build();

    REQUIRE_THROWS_AS(TestSupport::validateXml(invoice->toString()), xmlpp::exception);
    REQUIRE_FALSE(TestSupport::validateInvoice(*invoice).valid);
}

TEST_CASE("Invoice fixtures own independent models", "[unit][fixtures][foundation]")
{
    auto first = TestSupport::minimalInvoice();
    auto second = TestSupport::minimalInvoice();
    REQUIRE(first->root() != second->root());
    TestSupport::requireSubtag(*first->root(), "InvoiceNumber", true).setValue("CHANGED");
    first->build();
    second->build();

    REQUIRE(elementText(*first->getDocument()->get_root_node(), "InvoiceDetails/InvoiceNumber")
            == "CHANGED");
    REQUIRE(elementText(*second->getDocument()->get_root_node(), "InvoiceDetails/InvoiceNumber")
            == "MINIMAL-1");
    REQUIRE_NOTHROW(TestSupport::validateXml(first->toString()));
    REQUIRE_NOTHROW(TestSupport::validateXml(second->toString()));
}
