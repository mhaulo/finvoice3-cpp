#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

#include <finvoice3/invoicerow.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace {

using TestSupport::requireSubtag;

xmlpp::Element& element(xmlpp::Node &root, const std::string &xpath)
{
    const auto nodes = root.find(xpath);
    if (nodes.size() != 1) {
        throw std::runtime_error("Expected one reference element at " + xpath);
    }
    auto *result = dynamic_cast<xmlpp::Element*>(nodes.front());
    if (!result) {
        throw std::runtime_error("Expected an element at " + xpath);
    }
    return *result;
}

std::vector<std::string> childNames(const xmlpp::Node &root, const std::string &xpath)
{
    std::vector<std::string> names;
    for (const auto *node : root.find(xpath)) {
        names.push_back(node->get_name().raw());
    }
    return names;
}

// Repair only the expected empty form in a parsed reference copy. Validating
// that copy first proves the expected form is legal under the bundled schema;
// the original serialized invoice must then retain it without this repair.
void checkEmptyElement(Finvoice3 &invoice, const std::string &parentPath,
                       const std::string &name, const std::string &nextSibling)
{
    invoice.build();
    const std::string actual = invoice.toString();
    xmlpp::DomParser reference;
    reference.set_throw_messages(true);
    reference.parse_memory(actual);
    auto &root = *reference.get_document()->get_root_node();
    auto &parent = parentPath.empty() ? root : element(root, parentPath);
    if (parent.find(name).empty()) {
        parent.add_child_before(&element(parent, nextSibling), name);
    }
    REQUIRE_NOTHROW(TestSupport::validateXml(reference.get_document()->write_to_string()));

    CHECK_NOTHROW(TestSupport::validateXml(actual));
    const std::string xpath = parentPath.empty() ? name : parentPath + "/" + name;
    const auto &actualRoot = *invoice.getDocument()->get_root_node();
    REQUIRE(actualRoot.find(xpath).size() == 1);
    CHECK(TestSupport::elementText(actualRoot, xpath).empty());
}

} // namespace

TEST_CASE("Definition headers serialize text and an optional code attribute",
          "[schema][content][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &definition = requireSubtag(requireSubtag(*invoice->root(), "InvoiceDetails"), "DefinitionDetails");
    Tag &header = requireSubtag(definition, "DefinitionHeaderText");
    header.setValue("Quantity");
    requireSubtag(definition, "DefinitionValue").setValue("1");

    const auto checkHeader = [&](bool withCode) {
        if (withCode) {
            header.setAttribute("DefinitionCode", "QTY");
        }
        invoice->build();
        // Independent positive control: replace only the header in a reference
        // XML copy with the schema's simple content, not the broken class.
        xmlpp::DomParser reference;
        reference.set_throw_messages(true);
        reference.parse_memory(invoice->toString());
        auto &referenceDefinition = element(*reference.get_document()->get_root_node(),
                                             "InvoiceDetails/DefinitionDetails");
        for (auto *child : referenceDefinition.find("DefinitionHeaderText")) {
            referenceDefinition.remove_child(child);
        }
        auto *referenceHeader = referenceDefinition.add_child_before(
                    &element(referenceDefinition, "DefinitionValue"), "DefinitionHeaderText");
        referenceHeader->add_child_text("Quantity");
        if (withCode) {
            referenceHeader->set_attribute("DefinitionCode", "QTY");
        }
        REQUIRE_NOTHROW(TestSupport::validateXml(reference.get_document()->write_to_string()));

        CHECK_NOTHROW(TestSupport::validateXml(invoice->toString()));
        const auto &root = *invoice->getDocument()->get_root_node();
        const std::string path = "InvoiceDetails/DefinitionDetails/DefinitionHeaderText";
        REQUIRE(root.find(path).size() == 1);
        CHECK(TestSupport::elementText(root, path) == "Quantity");
        const auto &xmlHeader = TestSupport::requireElement(root, path);
        CHECK(xmlHeader.find("*").empty());
        if (withCode) {
            CHECK(xmlHeader.get_attribute_value("DefinitionCode") == "QTY");
        } else {
            CHECK(xmlHeader.get_attribute("DefinitionCode") == nullptr);
        }
    };

    SECTION("Text without a code") {
        checkHeader(false);
    }
    SECTION("Text with a code attribute") {
        checkHeader(true);
    }
}

TEST_CASE("All invoice rows precede a populated specification",
          "[schema][ordering][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &root = *invoice->root();
    requireSubtag(requireSubtag(root, "SpecificationDetails"), "SpecificationFreeText").setValue("Details");
    auto second = std::make_unique<InvoiceRow>();
    requireSubtag(*second, "ArticleName").setValue("Second service");
    root.addSubtag(second.release());
    invoice->build();

    CHECK_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const std::vector<std::string> expected = {"InvoiceRow", "InvoiceRow", "SpecificationDetails"};
    CHECK(childNames(*invoice->getDocument()->get_root_node(), "InvoiceRow | SpecificationDetails") == expected);
}

TEST_CASE("Delivery country codes follow names and subdivisions",
          "[schema][ordering][regression]")
{
    for (const std::string prefix : {"Deliverer", "Manufacturer"}) {
        DYNAMIC_SECTION(prefix) {
            auto invoice = TestSupport::minimalInvoice();
            Tag &delivery = requireSubtag(*invoice->root(), "DeliveryDetails");
            requireSubtag(delivery, prefix + "Name").setValue("Example Oy");
            requireSubtag(delivery, prefix + "CountrySubdivision").setValue("Uusimaa");
            requireSubtag(delivery, prefix + "CountryCode").setValue("FI");
            invoice->build();

            CHECK_NOTHROW(TestSupport::validateXml(invoice->toString()));
            const std::vector<std::string> expected = {
                prefix + "Name", prefix + "CountrySubdivision", prefix + "CountryCode"
            };
            CHECK(childNames(*invoice->getDocument()->get_root_node(), "DeliveryDetails/*") == expected);
        }
    }
}

TEST_CASE("Shipment subdivision remains before its country code",
          "[schema][ordering][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &shipment = requireSubtag(requireSubtag(*invoice->root(), "DeliveryDetails"), "ShipmentPartyDetails");
    requireSubtag(shipment, "ShipmentOrganisationName").setValue("Shipper Oy");
    Tag &address = requireSubtag(shipment, "ShipmentPostalAddressDetails");
    requireSubtag(address, "ShipmentStreetName").setValue("Mallikatu 1");
    requireSubtag(address, "ShipmentTownName").setValue("Helsinki");
    requireSubtag(address, "ShipmentPostCodeIdentifier").setValue("00100");
    requireSubtag(address, "ShipmentCountrySubdivision").setValue("Uusimaa");
    requireSubtag(address, "CountryCode").setValue("FI");
    invoice->build();

    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const std::vector<std::string> expected = {"ShipmentCountrySubdivision", "CountryCode"};
    CHECK(childNames(*invoice->getDocument()->get_root_node(),
                      "DeliveryDetails/ShipmentPartyDetails/ShipmentPostalAddressDetails/"
                      "*[self::ShipmentCountrySubdivision or self::CountryCode]") == expected);
}

TEST_CASE("Required BFI container survives with no optional children",
          "[schema][compaction][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    requireSubtag(*invoice->root(), "EpiBfiName", true).setValue("");
    checkEmptyElement(*invoice, "EpiDetails/EpiPartyDetails", "EpiBfiPartyDetails", "EpiBeneficiaryPartyDetails");
}

TEST_CASE("Required definition headers survive with empty text and no attributes",
          "[schema][compaction][regression]")
{
    for (const bool subrow : {false, true}) {
        DYNAMIC_SECTION((subrow ? "Subrow header" : "Row header")) {
            auto invoice = subrow ? TestSupport::subrowInvoice() : TestSupport::minimalInvoice();
            Tag &row = requireSubtag(*invoice->root(), "InvoiceRow");
            Tag &parent = subrow ? requireSubtag(row, "SubInvoiceRow") : row;
            const std::string prefix = subrow ? "SubRow" : "Row";
            Tag &definition = requireSubtag(parent, prefix + "DefinitionDetails");
            Tag *value = definition.findSubtag(prefix + "DefinitionValue");
            if (!value) {
                // Isolate empty-header preservation from the missing row-value
                // placeholder, which is asserted separately by mapping tests.
                value = new SimpleTag(prefix + "DefinitionValue", 1);
                definition.addSubtag(value);
            }
            value->setValue("1");
            const std::string path = subrow ? "InvoiceRow/SubInvoiceRow/" : "InvoiceRow/";
            checkEmptyElement(*invoice, path + prefix + "DefinitionDetails",
                               prefix + "DefinitionHeaderText", prefix + "DefinitionValue");
        }
    }
}

TEST_CASE("Required factoring agreement identifier survives with empty text",
          "[schema][compaction][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &factoring = requireSubtag(*invoice->root(), "FactoringAgreementDetails");
    requireSubtag(factoring, "FactoringPartyName").setValue("Factor Oy");
    checkEmptyElement(*invoice, "FactoringAgreementDetails", "FactoringAgreementIdentifier", "FactoringPartyName");
}

TEST_CASE("A schema permitted empty invoice row is retained",
          "[schema][compaction][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    requireSubtag(requireSubtag(*invoice->root(), "InvoiceRow"), "ArticleName").setValue("");
    checkEmptyElement(*invoice, "", "InvoiceRow", "EpiDetails");
}

TEST_CASE("Required AnyPartyCode attribute retains a permitted empty value",
          "[schema][compaction][regression]")
{
    auto invoice = TestSupport::minimalInvoice();
    Tag &party = requireSubtag(*invoice->root(), "AnyPartyDetails");
    Tag &text = requireSubtag(party, "AnyPartyText");
    text.setValue("Agent");
    text.setAttribute("AnyPartyCode", "");
    requireSubtag(party, "AnyPartyOrganisationName").setValue("Agent Oy");
    invoice->build();

    xmlpp::DomParser reference;
    reference.set_throw_messages(true);
    reference.parse_memory(invoice->toString());
    element(*reference.get_document()->get_root_node(), "AnyPartyDetails/AnyPartyText")
            .set_attribute("AnyPartyCode", "");
    REQUIRE_NOTHROW(TestSupport::validateXml(reference.get_document()->write_to_string()));

    CHECK_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &xmlText = TestSupport::requireElement(*invoice->getDocument()->get_root_node(),
                                                     "AnyPartyDetails/AnyPartyText");
    REQUIRE(xmlText.get_attribute("AnyPartyCode") != nullptr);
    CHECK(xmlText.get_attribute_value("AnyPartyCode").empty());
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(), "AnyPartyDetails/AnyPartyText") == "Agent");
}
