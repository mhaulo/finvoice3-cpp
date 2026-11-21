#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

#include <iostream>
#include <string>

namespace {

using TestSupport::requireElement;
using TestSupport::requireSubtag;

struct ValueCase {
    std::string value;
    bool valid;
};

// A complete valid baseline for every mutation. Extra optional fields expose
// shared types without introducing unrelated constructor/compaction failures.
std::unique_ptr<Finvoice3> boundaryInvoice()
{
    auto invoice = TestSupport::finnishB2bInvoice();
    Tag &details = requireSubtag(*invoice->root(), "InvoiceDetails");
    requireSubtag(details, "InvoiceFreeText").setValue("Notes");
    requireSubtag(details, "InvoiceVatFreeText").setValue("VAT note");
    requireSubtag(details, "ExchangeRate").setValue("1,000000");
    Tag &seller = requireSubtag(*invoice->root(), "SellerPartyDetails");
    requireSubtag(seller, "SellerOrganisationDepartment").setValue("Sales");
    requireSubtag(requireSubtag(*invoice->root(), "AttachmentMessageDetails"),
                  "AttachmentMessageIdentifier").setValue("AB::attachments");
    Tag &party = requireSubtag(*invoice->root(), "AnyPartyDetails");
    Tag &partyText = requireSubtag(party, "AnyPartyText");
    partyText.setValue("Agent");
    partyText.setAttribute("AnyPartyCode", "AGENT");
    requireSubtag(party, "AnyPartyOrganisationName").setValue("Agent Oy");
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    return invoice;
}

void checkValidity(const Finvoice3 &invoice, bool expected, const std::string &errorToken)
{
    if (expected) {
        CHECK_NOTHROW(TestSupport::validateXml(invoice.toString()));
    } else {
        std::string diagnostic;
        try {
            TestSupport::validateXml(invoice.toString());
        } catch (const xmlpp::validity_error &exception) {
            diagnostic = exception.what();
        }
        INFO("Schema diagnostic: " << diagnostic);
        REQUIRE_FALSE(diagnostic.empty());
        CHECK(diagnostic.find(errorToken) != std::string::npos);
    }

    const auto result = TestSupport::validateInvoice(invoice);
    CHECK(result.valid == expected);
    if (expected) {
        CHECK(result.diagnostics.empty());
    } else {
        CHECK(result.diagnostics.find(errorToken) != std::string::npos);
    }
}

void checkText(const std::string &path, const ValueCase &example)
{
    auto invoice = boundaryInvoice();
    auto &root = *invoice->getDocument()->get_root_node();
    auto &field = requireElement(root, path);
    const std::string name = field.get_name().raw();
    field.set_child_text(example.value);
    CHECK(TestSupport::elementText(root, path) == example.value);
    checkValidity(*invoice, example.valid, name);
}

// Only used for ordinary, unqualified invoice elements in occurrence tests.
void copyContent(const xmlpp::Element &source, xmlpp::Element &destination)
{
    for (const auto *attribute : source.get_attributes()) {
        destination.set_attribute(attribute->get_name(), attribute->get_value());
    }
    for (const auto *child : source.get_children()) {
        if (const auto *element = dynamic_cast<const xmlpp::Element*>(child)) {
            copyContent(*element, *destination.add_child(element->get_name()));
        } else if (const auto *text = dynamic_cast<const xmlpp::TextNode*>(child)) {
            destination.add_child_text(text->get_content());
        }
    }
}

void setOccurrences(xmlpp::Node &root, const std::string &path, std::size_t count)
{
    const auto nodes = root.find(path);
    REQUIRE_FALSE(nodes.empty());
    auto *first = dynamic_cast<xmlpp::Element*>(nodes.front());
    REQUIRE(first != nullptr);
    xmlpp::Node &parent = *first->get_parent();
    for (std::size_t index = count; index < nodes.size(); ++index) {
        parent.remove_child(nodes[index]);
    }
    for (std::size_t index = nodes.size(); index < count; ++index) {
        auto *copy = parent.add_child_before(first, first->get_name());
        copyContent(*first, *copy);
    }
}

} // namespace

TEST_CASE("String lengths honor their contextual minimum and maximum",
          "[schema][boundaries][lengths]")
{
    struct StringCase {
        const char *path;
        std::size_t minimum;
        std::size_t maximum;
    };
    const StringCase fields[] = {
        {"InvoiceDetails/InvoiceNumber", 1, 20},
        {"SellerPartyDetails/SellerOrganisationName", 2, 70},
        {"SellerPartyDetails/SellerPostalAddressDetails/SellerStreetName", 2, 35},
        {"InvoiceRow[1]/ArticleName", 0, 100},
        {"InvoiceDetails/InvoiceFreeText", 0, 512},
        {"InvoiceRow[1]/InvoicedQuantity", 0, 14},
        {"AnyPartyDetails/AnyPartyText", 0, 35},
        {"EpiDetails/EpiPartyDetails/EpiBeneficiaryPartyDetails/EpiAccountID", 1, 34},
        {"EpiDetails/EpiPartyDetails/EpiBfiPartyDetails/EpiBfiIdentifier", 8, 11}
    };
    for (const auto &field : fields) {
        const std::size_t lengths[] = {0, field.minimum, field.maximum, field.maximum + 1};
        for (std::size_t index = 0; index < 4; ++index) {
            const std::size_t length = lengths[index];
            DYNAMIC_SECTION(field.path << " length " << length << " example " << index) {
                checkText(field.path, {std::string(length, 'A'),
                                       length >= field.minimum && length <= field.maximum});
            }
        }
        if (field.minimum > 1) {
            DYNAMIC_SECTION(field.path << " just below minimum") {
                checkText(field.path, {std::string(field.minimum - 1, 'A'), false});
            }
        }
    }
}

TEST_CASE("Amounts and unit prices obey monetary precision limits",
          "[schema][boundaries][amounts]")
{
    const ValueCase examples[] = {
        {"0", true}, {"-1", true}, {"1,00", true}, {"-1,00000", true},
        {std::string(15, '9') + ",99999", true},
        {"", false}, {"1,0", false}, {"1.00", false}, {"1,000000", false},
        {std::string(16, '9') + ",00", false}
    };
    for (const std::string path : {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "InvoiceRow[1]/UnitPriceAmount"}) {
        for (const auto &example : examples) {
            DYNAMIC_SECTION(path << " value '" << example.value << "'") {
                checkText(path, example);
            }
        }
    }
}

TEST_CASE("EPI amounts require exactly two decimal places",
          "[schema][boundaries][amounts]")
{
    const ValueCase examples[] = {
        {"0,00", true}, {"-1,00", true}, {std::string(15, '9') + ",99", true},
        {"", false}, {"1", false}, {"1,0", false}, {"1,000", false}, {"1.00", false},
        {std::string(16, '9') + ",00", false}
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION("EPI value '" << example.value << "'") {
            checkText("EpiDetails/EpiPaymentInstructionDetails/EpiInstructedAmount", example);
        }
    }
}

TEST_CASE("Percentages and exchange rates use their own schema patterns",
          "[schema][boundaries][numbers]")
{
    SECTION("Percentages are not restricted to a business maximum of one hundred") {
        const ValueCase examples[] = {
            {"0", true}, {"100", true}, {"999,999", true},
            {"", false}, {"-1", false}, {"1000", false}, {"24.0", false}, {"24,0000", false}
        };
        for (const auto &example : examples) {
            DYNAMIC_SECTION("Percentage '" << example.value << "'") {
                checkText("InvoiceRow[1]/RowVatRatePercent", example);
            }
        }
    }
    SECTION("Exchange rates allow six fractional places but no negative sign") {
        const ValueCase examples[] = {
            {"0", true}, {"1,000000", true}, {std::string(15, '9'), true},
            {"", false}, {"-1", false}, {"1.5", false}, {"1,0000000", false},
            {std::string(16, '9'), false}
        };
        for (const auto &example : examples) {
            DYNAMIC_SECTION("Exchange rate '" << example.value << "'") {
                checkText("InvoiceDetails/ExchangeRate", example);
            }
        }
    }
}

TEST_CASE("Finvoice dates and message timestamps have different lexical rules",
          "[schema][boundaries][dates]")
{
    SECTION("Finvoice date checks eight digits rather than calendar correctness") {
        const ValueCase examples[] = {
            {"20181203", true}, {"20180231", true},
            {"2018123", false}, {"201812030", false}, {"2018-12-03", false}, {"abcdefgh", false}
        };
        for (const auto &example : examples) {
            DYNAMIC_SECTION("Invoice date '" << example.value << "'") {
                checkText("InvoiceDetails/InvoiceDate", example);
            }
        }
    }
    SECTION("Message timestamp is an XML Schema dateTime") {
        const ValueCase examples[] = {
            {"2018-12-03T12:00:00Z", true}, {"2018-12-03T14:00:00+02:00", true},
            {"20181203", false}, {"2018-02-31T12:00:00Z", false}
        };
        for (const auto &example : examples) {
            DYNAMIC_SECTION("Timestamp '" << example.value << "'") {
                checkText("MessageTransmissionDetails/MessageDetails/MessageTimeStamp", example);
            }
        }
    }
}

TEST_CASE("Enumerations and identifier patterns match the supplied schema",
          "[schema][boundaries][codes]")
{
    struct CodeCase {
        const char *path;
        const char *value;
        bool valid;
    };
    const CodeCase examples[] = {
        {"InvoiceDetails/OriginCode", "Original", true},
        {"InvoiceDetails/OriginCode", "Copy", true},
        {"InvoiceDetails/OriginCode", "Cancel", true},
        {"InvoiceDetails/OriginCode", "original", false},
        {"InvoiceDetails/OriginCode", "Cancelled", false},
        {"InvoiceDetails/InvoiceTypeCode", "INV01", true},
        {"InvoiceDetails/InvoiceTypeCode", "REQ01", true},
        {"InvoiceDetails/InvoiceTypeCode", "INV1", false},
        {"InvoiceDetails/InvoiceTypeCode", "INV001", false},
        {"InvoiceDetails/InvoiceTypeCode", "BAD01", false},
        {"SellerPartyDetails/SellerPostalAddressDetails/CountryCode", "FI", true},
        {"SellerPartyDetails/SellerPostalAddressDetails/CountryCode", "ZZ", true},
        {"SellerPartyDetails/SellerPostalAddressDetails/CountryCode", "F", false},
        {"SellerPartyDetails/SellerPostalAddressDetails/CountryCode", "FIN", false},
        {"InvoiceRow[1]/RowVatCode", "S", true},
        {"InvoiceRow[1]/RowVatCode", "XYZ", true},
        {"InvoiceRow[1]/RowVatCode", "s", false},
        {"InvoiceRow[1]/RowVatCode", "ABCD", false},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiRemittanceInfoIdentifier", "12", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiRemittanceInfoIdentifier", "RF12A", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiRemittanceInfoIdentifier", "1", false},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiRemittanceInfoIdentifier", "NOT-A-REFERENCE", false},
        {"AttachmentMessageDetails/AttachmentMessageIdentifier", "AB::attachments", true},
        {"AttachmentMessageDetails/AttachmentMessageIdentifier", "A::attachments", false},
        {"AttachmentMessageDetails/AttachmentMessageIdentifier", "AB::attachment", false}
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.path << " code '" << example.value << "'") {
            checkText(example.path, {example.value, example.valid});
        }
    }
    SECTION("Attachment identifier upper bound") {
        checkText("AttachmentMessageDetails/AttachmentMessageIdentifier", {std::string(48, 'A') + "::attachments", true});
        checkText("AttachmentMessageDetails/AttachmentMessageIdentifier", {std::string(49, 'A') + "::attachments", false});
    }
}

TEST_CASE("Required optional and enumerated attributes validate independently",
          "[schema][boundaries][attributes]")
{
    struct AttributeCase {
        const char *path;
        const char *name;
        const char *value; // nullptr means absent, not an empty value.
        bool valid;
    };
    const AttributeCase examples[] = {
        {"InvoiceDetails/InvoiceDate", "Format", nullptr, false},
        {"InvoiceDetails/InvoiceDate", "Format", "", false},
        {"InvoiceDetails/InvoiceDate", "Format", "YYYYMMDD", false},
        {"InvoiceDetails/InvoiceDate", "Format", "CCYYMMDD", true},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", nullptr, false},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "", false},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "EU", false},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "EURO", false},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "EUR", true},
        {"InvoiceDetails/InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "ZZZ", true},
        {"InvoiceRow[1]/UnitPriceAmount", "AmountCurrencyIdentifier", nullptr, false},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiInstructedAmount", "AmountCurrencyIdentifier", nullptr, false},
        {"EpiDetails/EpiPartyDetails/EpiBeneficiaryPartyDetails/EpiAccountID", "IdentificationSchemeName", nullptr, false},
        {"EpiDetails/EpiPartyDetails/EpiBeneficiaryPartyDetails/EpiAccountID", "IdentificationSchemeName", "IBAN", true},
        {"EpiDetails/EpiPartyDetails/EpiBeneficiaryPartyDetails/EpiAccountID", "IdentificationSchemeName", "BBAN", true},
        {"EpiDetails/EpiPartyDetails/EpiBeneficiaryPartyDetails/EpiAccountID", "IdentificationSchemeName", "BIC", false},
        {"EpiDetails/EpiPartyDetails/EpiBfiPartyDetails/EpiBfiIdentifier", "IdentificationSchemeName", nullptr, false},
        {"EpiDetails/EpiPartyDetails/EpiBfiPartyDetails/EpiBfiIdentifier", "IdentificationSchemeName", "BIC", true},
        {"EpiDetails/EpiPartyDetails/EpiBfiPartyDetails/EpiBfiIdentifier", "IdentificationSchemeName", "IBAN", false},
        {"SellerInformationDetails/SellerAccountDetails/SellerAccountID", "IdentificationSchemeName", nullptr, false},
        {"SellerInformationDetails/SellerAccountDetails/SellerBic", "IdentificationSchemeName", nullptr, false},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", nullptr, false},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", "SHA", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", "OUR", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", "BEN", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", "SLEV", true},
        {"EpiDetails/EpiPaymentInstructionDetails/EpiCharge", "ChargeOption", "sha", false},
        {"InvoiceDetails/InvoiceTypeCode", "CodeListAgencyIdentifier", nullptr, true},
        {"InvoiceDetails/InvoiceTypeCode", "CodeListAgencyIdentifier", "SPY", true},
        {"InvoiceDetails/InvoiceTypeCode", "CodeListAgencyIdentifier", "ISO", false},
        {"SellerPartyDetails/SellerPartyIdentifier", "SchemeID", nullptr, true},
        {"SellerPartyDetails/SellerPartyIdentifier", "SchemeID", "0037", true},
        {"SellerPartyDetails/SellerPartyIdentifier", "SchemeID", "037", false},
        {"SellerPartyDetails/SellerPartyIdentifier", "SchemeID", "ABCD", false},
        {"MessageTransmissionDetails/MessageSenderDetails/FromIdentifier", "SchemeID", nullptr, true},
        {"MessageTransmissionDetails/MessageSenderDetails/FromIdentifier", "SchemeID", "", false},
        {"MessageTransmissionDetails/MessageSenderDetails/FromIdentifier", "SchemeID", "X", true},
        {"MessageTransmissionDetails/MessageSenderDetails/FromIdentifier", "SchemeID", "ABCDEFGHIJ", true},
        {"MessageTransmissionDetails/MessageSenderDetails/FromIdentifier", "SchemeID", "ABCDEFGHIJK", false},
        {"AnyPartyDetails/AnyPartyText", "AnyPartyCode", nullptr, false},
        {"AnyPartyDetails/AnyPartyText", "AnyPartyCode", "", true},
        {"AnyPartyDetails/AnyPartyText", "AnyPartyCode", "AGENT", true},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", nullptr, true},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", "M1", true},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", "C62", true},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", "c62", false},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", "C", false},
        {"InvoiceRow[1]/InvoicedQuantity", "QuantityUnitCodeUN", "C620", false},
        {"InvoiceDetails/InvoiceNumber", "UnexpectedAttribute", "value", false}
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.path << "/@" << example.name << " = "
                        << (example.value ? std::string("'") + example.value + "'" : "absent")) {
            auto invoice = boundaryInvoice();
            auto *field = &requireElement(*invoice->getDocument()->get_root_node(), example.path);
            if (example.value) {
                field->set_attribute(example.name, example.value);
                REQUIRE(field->get_attribute(example.name) != nullptr);
                CHECK(field->get_attribute_value(example.name) == example.value);
            } else {
                field = &TestSupport::removeXmlAttribute(*field, example.name);
                CHECK(field->get_attribute(example.name) == nullptr);
            }
            checkValidity(*invoice, example.valid, example.name);
        }
    }
}

TEST_CASE("Element occurrence limits distinguish optional required finite and unbounded fields",
          "[schema][boundaries][occurrences]")
{
    struct OccurrenceCase {
        const char *path;
        std::size_t count;
        bool valid;
    };
    const OccurrenceCase examples[] = {
        {"InvoiceDetails/InvoiceNumber", 0, false},
        {"InvoiceDetails/InvoiceNumber", 1, true},
        {"InvoiceDetails/InvoiceNumber", 2, false},
        {"InvoiceDetails/InvoiceVatFreeText", 0, true},
        {"InvoiceDetails/InvoiceVatFreeText", 1, true},
        {"InvoiceDetails/InvoiceVatFreeText", 2, false},
        {"SellerPartyDetails/SellerOrganisationDepartment", 0, true},
        {"SellerPartyDetails/SellerOrganisationDepartment", 1, true},
        {"SellerPartyDetails/SellerOrganisationDepartment", 2, true},
        {"SellerPartyDetails/SellerOrganisationDepartment", 3, false},
        {"SellerPartyDetails/SellerPostalAddressDetails/SellerStreetName", 0, false},
        {"SellerPartyDetails/SellerPostalAddressDetails/SellerStreetName", 1, true},
        {"SellerPartyDetails/SellerPostalAddressDetails/SellerStreetName", 3, true},
        {"SellerPartyDetails/SellerPostalAddressDetails/SellerStreetName", 4, false},
        {"SellerPartyDetails/SellerOrganisationName", 0, false},
        {"SellerPartyDetails/SellerOrganisationName", 1, true},
        {"SellerPartyDetails/SellerOrganisationName", 4, true},
        {"InvoiceRow", 0, false},
        {"InvoiceRow", 1, true},
        {"InvoiceRow", 4, true},
        {"SellerPartyDetails", 0, false},
        {"BuyerPartyDetails", 0, false},
        {"InvoiceDetails", 0, false},
        {"EpiDetails", 0, false},
        {"MessageTransmissionDetails", 0, true},
        {"MessageTransmissionDetails", 2, false}
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.path << " count " << example.count) {
            auto invoice = boundaryInvoice();
            auto &root = *invoice->getDocument()->get_root_node();
            const std::string name = root.find(example.path).front()->get_name().raw();
            setOccurrences(root, example.path, example.count);
            CHECK(root.find(example.path).size() == example.count);
            checkValidity(*invoice, example.valid, name);
        }
    }
}

TEST_CASE("VAT point permits either branch but not both or an empty choice",
          "[schema][boundaries][choices]")
{
    enum class Choice { Date, Code, Both, Empty, Absent };
    const Choice choices[] = {Choice::Date, Choice::Code, Choice::Both, Choice::Empty, Choice::Absent};
    for (const Choice choice : choices) {
        DYNAMIC_SECTION("VAT point choice " << static_cast<int>(choice)) {
            auto invoice = TestSupport::minimalInvoice();
            Tag &point = requireSubtag(*invoice->root(), "VatPoint", true);
            requireSubtag(point, "VatPointDate").setValue("20181203");
            requireSubtag(point, "VatPointDate").setAttribute("Format", "CCYYMMDD");
            invoice->build();
            REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
            auto &xmlPoint = requireElement(*invoice->getDocument()->get_root_node(), "InvoiceDetails/VatPoint");
            if (choice == Choice::Code || choice == Choice::Empty) {
                xmlPoint.remove_child(&requireElement(xmlPoint, "VatPointDate"));
            }
            if (choice == Choice::Code || choice == Choice::Both) {
                xmlPoint.add_child("VatPointDateCode")->add_child_text("35");
            }
            if (choice == Choice::Absent) {
                xmlPoint.get_parent()->remove_child(&xmlPoint);
            }
            const bool valid = choice != Choice::Both && choice != Choice::Empty;
            checkValidity(*invoice, valid, choice == Choice::Both ? "VatPointDateCode" : "VatPoint");
        }
    }
}

TEST_CASE("Ordinary rows and repeated subrows are separate schema alternatives",
          "[schema][boundaries][choices]")
{
    SECTION("Ordinary row") {
        auto invoice = TestSupport::minimalInvoice();
        invoice->build();
        checkValidity(*invoice, true, "");
    }
    SECTION("Repeated subrows") {
        auto invoice = TestSupport::subrowInvoice();
        invoice->build();
        REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
        auto &root = *invoice->getDocument()->get_root_node();
        setOccurrences(root, "InvoiceRow/SubInvoiceRow", 2);
        CHECK(root.find("InvoiceRow/SubInvoiceRow").size() == 2);
        checkValidity(*invoice, true, "");
    }
    SECTION("Mixing both alternatives") {
        auto invoice = TestSupport::subrowInvoice();
        invoice->build();
        REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
        auto &row = requireElement(*invoice->getDocument()->get_root_node(), "InvoiceRow");
        row.add_child_before(&requireElement(row, "SubInvoiceRow"), "ArticleName")->add_child_text("Service");
        checkValidity(*invoice, false, "SubInvoiceRow");
    }
}

TEST_CASE("Raw setters accept invalid values which explicit validation rejects",
          "[schema][boundaries][raw-api]")
{
    struct SetterCase {
        const char *name;
        const char *attribute;
        const char *value;
    };
    const SetterCase examples[] = {
        {"OriginCode", nullptr, "NotAnOrigin"},
        {"InvoiceDate", nullptr, "not-a-date"},
        {"InvoiceTotalVatIncludedAmount", nullptr, "124.00"},
        {"InvoiceDate", "Format", "YYYYMMDD"},
        {"InvoiceTotalVatIncludedAmount", "AmountCurrencyIdentifier", "EURO"}
    };
    for (const auto &example : examples) {
        DYNAMIC_SECTION(example.name << (example.attribute ? std::string("/@") + example.attribute : "")) {
            auto invoice = TestSupport::minimalInvoice();
            invoice->build();
            REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
            Tag &tag = requireSubtag(*invoice->root(), example.name, true);
            if (example.attribute) {
                REQUIRE_NOTHROW(tag.setAttribute(example.attribute, example.value));
                CHECK(tag.getAttribute(example.attribute) == example.value);
            } else {
                REQUIRE_NOTHROW(tag.setValue(example.value));
                const auto *simple = dynamic_cast<const SimpleTag*>(&tag);
                REQUIRE(simple != nullptr);
                CHECK(simple->getValue() == example.value);
            }
            invoice->build();
            checkValidity(*invoice, false, example.attribute ? example.attribute : example.name);
        }
    }
}

TEST_CASE("Validation diagnostics are captured without changing the output stream",
          "[unit][boundaries][helpers]")
{
    auto invoice = TestSupport::minimalInvoice();
    invoice->build();
    std::streambuf *original = std::cout.rdbuf();
    const auto valid = TestSupport::validateInvoice(*invoice);
    CHECK(std::cout.rdbuf() == original);
    CHECK(valid.valid);
    CHECK(valid.diagnostics.empty());

    TestSupport::removeXmlAttribute(requireElement(*invoice->getDocument()->get_root_node(),
                                                  "InvoiceDetails/InvoiceDate"), "Format");
    const auto invalid = TestSupport::validateInvoice(*invoice);
    CHECK(std::cout.rdbuf() == original);
    CHECK_FALSE(invalid.valid);
    CHECK(invalid.diagnostics.find("Format") != std::string::npos);
}
