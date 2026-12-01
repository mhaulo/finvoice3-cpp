#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

#include <finvoice3/vatspecificationdetails.h>

#include <string>

namespace {

using TestSupport::requireSubtag;

struct FieldCase {
    const char *parent;
    const char *name;
    const char *oldName;
    const char *value;
    const char *type;
    short weight;
};

Tag& modelElement(Tag &root, const std::string &path)
{
    Tag *tag = &root;
    std::size_t start = 0;
    while (start < path.size()) {
        const auto end = path.find('/', start);
        tag = &requireSubtag(*tag, path.substr(start, end - start));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return *tag;
}

void setValue(Tag &parent, const std::string &name, const std::string &value)
{
    requireSubtag(parent, name).setValue(value);
}

void setField(Tag &field, const FieldCase &example)
{
    field.setValue(example.value);
    const std::string type = example.type;
    if (type == "amount") {
        field.setAttribute("AmountCurrencyIdentifier", "EUR");
    } else if (type == "date") {
        field.setAttribute("Format", "CCYYMMDD");
    } else if (type == "vat") {
        Tag &base = requireSubtag(field, "VatBaseAmount");
        base.setValue("100,00");
        base.setAttribute("AmountCurrencyIdentifier", "EUR");
        setValue(field, "VatRatePercent", "24");
        setValue(field, "VatCode", "S");
        Tag &amount = requireSubtag(field, "VatRateAmount");
        amount.setValue("24,00");
        amount.setAttribute("AmountCurrencyIdentifier", "EUR");
    }
}

// Populate required siblings so a corrected target can be validated in a full
// invoice. Do not add or rename the field under test here.
void populateContext(Finvoice3 &invoice, const FieldCase &example)
{
    Tag &root = *invoice.root();
    const std::string path = example.parent;
    if (path.find("AnyPartyDetails") == 0) {
        Tag &party = requireSubtag(root, "AnyPartyDetails");
        Tag &text = requireSubtag(party, "AnyPartyText");
        text.setValue("Agent");
        text.setAttribute("AnyPartyCode", "AGENT");
        setValue(party, "AnyPartyOrganisationName", "Agent Oy");
    } else if (path.find("DeliveryPartyDetails") == 0) {
        Tag &party = requireSubtag(root, "DeliveryPartyDetails");
        setValue(party, "DeliveryOrganisationName", "Receiver Oy");
        Tag &address = requireSubtag(party, "DeliveryPostalAddressDetails");
        setValue(address, "DeliveryStreetName", "Mallikatu 1");
        setValue(address, "DeliveryTownName", "Helsinki");
        Tag *postcode = address.findSubtag("DeliveryPostCodeIdentifier");
        if (!postcode && std::string(example.name) != "DeliveryPostCodeIdentifier") {
            // Isolate the department/box regression from the separate postcode
            // spelling defect. The postcode test itself never uses this fallback.
            postcode = new SimpleTag("DeliveryPostCodeIdentifier", 2);
            address.addSubtag(postcode);
        }
        if (postcode) {
            postcode->setValue("00100");
        }
    } else if (path.find("FactoringAgreementDetails") == 0) {
        Tag &factoring = requireSubtag(root, "FactoringAgreementDetails");
        setValue(factoring, "FactoringAgreementIdentifier", "FACTOR-1");
        Tag &address = requireSubtag(factoring, "FactoringPartyPostalAddressDetails");
        setValue(address, "FactoringPartyStreetName", "Mallikatu 1");
        setValue(address, "FactoringPartyTownName", "Helsinki");
    } else if (path.find("InvoiceRecipientPartyDetails") == 0) {
        Tag &party = requireSubtag(root, "InvoiceRecipientPartyDetails");
        setValue(party, "InvoiceRecipientOrganisationName", "Recipient Oy");
        Tag &address = requireSubtag(party, "InvoiceRecipientPostalAddressDetails");
        setValue(address, "InvoiceRecipientStreetName", "Mallikatu 1");
        setValue(address, "InvoiceRecipientTownName", "Helsinki");
    } else if (path == "PartialPaymentDetails") {
        Tag &partial = requireSubtag(root, path);
        for (const char *name : {"PaidAmount", "UnPaidAmount", "PartialPaymentVatIncludedAmount",
                                 "PartialPaymentVatExcludedAmount"}) {
            Tag &amount = requireSubtag(partial, name);
            amount.setValue("1,00");
            amount.setAttribute("AmountCurrencyIdentifier", "EUR");
        }
        Tag &date = requireSubtag(partial, "PartialPaymentDueDate");
        date.setValue("20181217");
        date.setAttribute("Format", "CCYYMMDD");
        setValue(partial, "PartialPaymentReferenceIdentifier", "REFERENCE-1");
    } else if (path == "InvoiceRow/RowDefinitionDetails") {
        setValue(modelElement(root, path), "RowDefinitionHeaderText", "Quantity");
    } else if (path == "DeliveryDetails/ShipmentPartyDetails") {
        setValue(modelElement(root, path), "ShipmentOrganisationName", "Shipper Oy");
    }
}

void checkField(const FieldCase &example)
{
    const std::string path = example.parent;
    const bool subrow = path.find("InvoiceRow/SubInvoiceRow") == 0;
    const std::string xpath = path.empty() ? example.name : path + "/" + example.name;

    // Independent positive control: the raw API can express this exact field
    // in this context. An explicit schema-position weight avoids using the
    // constructor mapping under test as the oracle. Existing blank placeholders
    // are left unpopulated and omitted by compaction.
    auto reference = subrow ? TestSupport::subrowInvoice() : TestSupport::minimalInvoice();
    std::unique_ptr<Tag> referenceField;
    if (std::string(example.type) == "vat") {
        referenceField = std::make_unique<VatSpecificationDetails>();
    } else {
        referenceField = std::make_unique<SimpleTag>(example.name, example.weight);
    }
    setField(*referenceField, example);
    modelElement(*reference->root(), path).addSubtag(referenceField.release());
    populateContext(*reference, example);
    reference->build();
    INFO("Schema positive control for " << xpath);
    REQUIRE_NOTHROW(TestSupport::validateXml(reference->toString()));
    REQUIRE(reference->getDocument()->get_root_node()->find(xpath).size() == 1);

    auto invoice = subrow
            ? TestSupport::subrowInvoice() : TestSupport::minimalInvoice();
    Tag &parent = modelElement(*invoice->root(), path);
    INFO("Expected direct child " << example.name << " under " << parent.getName());
    Tag *field = parent.findSubtag(example.name);
    REQUIRE(field != nullptr);
    if (!std::string(example.oldName).empty()) {
        CHECK(parent.findSubtag(example.oldName) == nullptr);
    }

    setField(*field, example);
    populateContext(*invoice, example);
    invoice->build();

    CHECK_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &root = *invoice->getDocument()->get_root_node();
    REQUIRE(root.find(xpath).size() == 1);
    if (std::string(example.type) == "vat") {
        CHECK(TestSupport::elementText(root, xpath + "/VatBaseAmount") == "100,00");
        CHECK(TestSupport::elementText(root, xpath + "/VatRateAmount") == "24,00");
    } else {
        CHECK(TestSupport::elementText(root, xpath) == example.value);
    }
}

} // namespace

TEST_CASE("Built in placeholders use the exact contextual schema names",
          "[schema][mapping][regression]")
{
    const FieldCase examples[] = {
        {"", "SellerOrganisationUnitNumber", "SellerOrganisationNumber", "UNIT-1", "text", 2},
        {"AnyPartyDetails/AnyPartyCommunicationDetails", "AnyPartyEmailAddressIdentifier",
         "AnyPartyEmailaddressIdentifier", "agent@example.com", "text", 1},
        {"DeliveryPartyDetails", "DeliveryOrganisationDepartment", "DeliveryDepartment", "Dispatch", "text", 2},
        {"DeliveryPartyDetails/DeliveryPostalAddressDetails", "DeliveryPostCodeIdentifier",
         "DeliveryPostCostIdentifier", "00100", "text", 2},
        {"DeliveryPartyDetails/DeliveryPostalAddressDetails", "DeliveryPostofficeBoxIdentifier",
         "DeliveryPostOfficeBoxIdentifier", "BOX-1", "text", 6},
        {"FactoringAgreementDetails/FactoringPartyPostalAddressDetails", "FactoringPartyPostCodeIdentifier",
         "FactoringPartyPostCostIdentifier", "00100", "text", 2},
        {"InvoiceRecipientPartyDetails/InvoiceRecipientPostalAddressDetails", "InvoiceRecipientPostCodeIdentifier",
         "InvoiceRecipientPostCostIdentifier", "00100", "text", 2},
        {"PartialPaymentDetails", "ProsessingCostsAmount", "ProcessingCostAmount", "1,00", "amount", 5},
        {"InvoiceRow/RowOverDuePaymentDetails", "RowCollectionQuantity", "RowCollectionuQuantity", "1", "text", 11},
        {"InvoiceRow/SubInvoiceRow", "SubRowDeliveryIdentifier", "SubRowDeliveryIdentifer", "DELIVERY-1", "text", 39},
        {"InvoiceRow/SubInvoiceRow", "SubRowBuyerReferenceIdentifier", "SubRowBuyerReferenceIdentifer", "BUYER-1", "text", 50},
        {"InvoiceRow/SubInvoiceRow", "SubRowLatestMeterReadingDate", "SubRowLatestMeterReadingText", "20181203", "date", 63}
    };

    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.parent << "/" << example.name) {
            checkField(example);
        }
    }
}

TEST_CASE("Default trees expose the documented missing schema fields",
          "[schema][mapping][regression]")
{
    const FieldCase examples[] = {
        {"InvoiceDetails", "VatSpecificationDetails", "", "", "vat", 61},
        {"InvoiceDetails/ChargeDetails", "BaseAmount", "", "100,00", "amount", 4},
        {"InvoiceRow/RowDefinitionDetails", "RowDefinitionValue", "", "1", "text", 1},
        {"DeliveryDetails/PackageDetails", "PackageNetWeight", "", "1", "text", 4},
        {"DeliveryDetails/ShipmentPartyDetails", "ShipmentSiteCode", "", "SITE-1", "text", 6},
        {"InvoiceRow/SubInvoiceRow/SubRowDeliveryDetails", "SubRowDelivererIdentifier", "", "DELIVERER-1", "text", 5},
        {"InvoiceRow/SubInvoiceRow", "SubRowDiscountAmount", "", "1,00", "amount", 67}
    };

    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.parent << "/" << example.name) {
            checkField(example);
        }
    }
}

TEST_CASE("Subrow regression baseline independently validates", "[schema][fixtures][regression]")
{
    auto invoice = TestSupport::subrowInvoice();
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const auto &root = *invoice->getDocument()->get_root_node();
    CHECK(root.find("InvoiceRow/SubInvoiceRow").size() == 1);
    CHECK(root.find("InvoiceRow/ArticleName").empty());
}
