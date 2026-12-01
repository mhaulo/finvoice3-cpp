#include "invoicefixtures.h"

#include <finvoice3/invoicerow.h>
#include <finvoice3/subinvoicerow.h>
#include <finvoice3/vatspecificationdetails.h>

#include <stdexcept>

namespace TestSupport {

Tag& requireSubtag(Tag &parent, const std::string &name, bool recursive)
{
    Tag *tag = parent.findSubtag(name, recursive);
    if (!tag) {
        throw std::runtime_error("Missing fixture tag " + name + " under " + parent.getName());
    }
    return *tag;
}

namespace {

void setValue(Tag &parent, const std::string &name, const std::string &value)
{
    requireSubtag(parent, name).setValue(value);
}

void setDate(Tag &parent, const std::string &name, const std::string &value)
{
    Tag &date = requireSubtag(parent, name);
    date.setValue(value);
    date.setAttribute("Format", "CCYYMMDD");
}

void setAmount(Tag &parent, const std::string &name, const std::string &value)
{
    Tag &amount = requireSubtag(parent, name);
    amount.setValue(value);
    amount.setAttribute("AmountCurrencyIdentifier", "EUR");
}

void setIdentifier(Tag &parent, const std::string &name, const std::string &value,
                   const std::string &schemeAttribute, const std::string &scheme)
{
    Tag &identifier = requireSubtag(parent, name);
    identifier.setValue(value);
    identifier.setAttribute(schemeAttribute, scheme);
}

std::unique_ptr<InvoiceRow> invoiceRow(const std::string &position,
                                     const std::string &article,
                                     const std::string &quantity,
                                     const std::string &unitPrice,
                                     const std::string &netAmount,
                                     const std::string &vatAmount,
                                     const std::string &grossAmount)
{
    auto row = std::make_unique<InvoiceRow>();
    setValue(*row, "RowPositionIdentifier", position);
    setValue(*row, "ArticleIdentifier", "ARTICLE-" + position);
    setValue(*row, "ArticleName", article);
    for (const char *name : {"DeliveredQuantity", "InvoicedQuantity"}) {
        Tag &tag = requireSubtag(*row, name);
        tag.setValue(quantity);
        tag.setAttribute("QuantityUnitCode", "kpl");
        tag.setAttribute("QuantityUnitCodeUN", "C62");
    }
    setAmount(*row, "UnitPriceAmount", unitPrice);
    setAmount(*row, "UnitPriceNetAmount", unitPrice);
    setValue(*row, "RowVatRatePercent", "24");
    setValue(*row, "RowVatCode", "S");
    setAmount(*row, "RowVatAmount", vatAmount);
    setAmount(*row, "RowVatExcludedAmount", netAmount);
    setAmount(*row, "RowAmount", grossAmount);
    return row;
}

} // namespace

std::unique_ptr<Finvoice3> minimalInvoice()
{
    auto invoice = std::make_unique<Finvoice3>();
    Tag &root = *invoice->root();
    setValue(requireSubtag(root, "SellerPartyDetails"), "SellerOrganisationName", "Seller Oy");
    setValue(requireSubtag(root, "BuyerPartyDetails"), "BuyerOrganisationName", "Buyer Oy");

    Tag &details = requireSubtag(root, "InvoiceDetails");
    setValue(details, "InvoiceTypeCode", "INV01");
    setValue(details, "InvoiceTypeText", "Invoice");
    setValue(details, "OriginCode", "Original");
    setValue(details, "InvoiceNumber", "MINIMAL-1");
    setDate(details, "InvoiceDate", "20181203");
    setAmount(details, "InvoiceTotalVatIncludedAmount", "124,00");

    Tag &epi = requireSubtag(root, "EpiDetails");
    setDate(requireSubtag(epi, "EpiIdentificationDetails"), "EpiDate", "20181203");
    Tag &party = requireSubtag(epi, "EpiPartyDetails");
    // Workaround: compaction currently removes a required empty BFI container.
    // Keep one optional child populated; preservation of the empty form is a
    // separate regression, not a prerequisite for all schema tests.
    setValue(requireSubtag(party, "EpiBfiPartyDetails"), "EpiBfiName", "Example Bank");
    setIdentifier(requireSubtag(party, "EpiBeneficiaryPartyDetails"), "EpiAccountID",
                  "FI2757800750155447", "IdentificationSchemeName", "IBAN");
    Tag &payment = requireSubtag(epi, "EpiPaymentInstructionDetails");
    setAmount(payment, "EpiInstructedAmount", "124,00");
    requireSubtag(payment, "EpiCharge").setAttribute("ChargeOption", "SLEV");
    setDate(payment, "EpiDateOptionDate", "20181217");

    auto row = std::make_unique<InvoiceRow>();
    setValue(*row, "ArticleName", "Service");
    root.addSubtag(row.release());
    return invoice;
}

std::unique_ptr<Finvoice3> finnishB2bInvoice()
{
    auto invoice = std::make_unique<Finvoice3>();
    Tag &root = *invoice->root();
    Tag &transmission = requireSubtag(root, "MessageTransmissionDetails");
    Tag &sender = requireSubtag(transmission, "MessageSenderDetails");
    setIdentifier(sender, "FromIdentifier", "00371234567890", "SchemeID", "0037");
    setValue(sender, "FromIntermediator", "NDEAFIHH");
    Tag &receiver = requireSubtag(transmission, "MessageReceiverDetails");
    setIdentifier(receiver, "ToIdentifier", "00370987654321", "SchemeID", "0037");
    setValue(receiver, "ToIntermediator", "003710948874");
    Tag &message = requireSubtag(transmission, "MessageDetails");
    setValue(message, "MessageIdentifier", "MESSAGE-1");
    setValue(message, "MessageTimeStamp", "2018-12-03T12:00:00Z");
    setValue(message, "SpecificationIdentifier", "EN16931");

    Tag &seller = requireSubtag(root, "SellerPartyDetails");
    setValue(seller, "SellerPartyIdentifier", "6666666-5");
    setValue(seller, "SellerOrganisationName", "Pullin Musiikki Oy");
    setValue(seller, "SellerOrganisationTaxCode", "FI66666665");
    Tag &sellerAddress = requireSubtag(seller, "SellerPostalAddressDetails");
    setValue(sellerAddress, "SellerStreetName", "Esimerkkikatu 1");
    setValue(sellerAddress, "SellerTownName", "Helsinki");
    setValue(sellerAddress, "SellerPostCodeIdentifier", "00100");
    setValue(sellerAddress, "CountryCode", "FI");
    Tag &account = requireSubtag(requireSubtag(root, "SellerInformationDetails"),
                                 "SellerAccountDetails");
    setIdentifier(account, "SellerAccountID", "FI2757800750155447",
                  "IdentificationSchemeName", "IBAN");
    setIdentifier(account, "SellerBic", "OKOYFIHH", "IdentificationSchemeName", "BIC");

    Tag &buyer = requireSubtag(root, "BuyerPartyDetails");
    setValue(buyer, "BuyerPartyIdentifier", "1234567-1");
    setValue(buyer, "BuyerOrganisationName", "Sensorit Oy");
    setValue(buyer, "BuyerOrganisationTaxCode", "FI12345671");
    Tag &buyerAddress = requireSubtag(buyer, "BuyerPostalAddressDetails");
    setValue(buyerAddress, "BuyerStreetName", "Mallikatu 2");
    setValue(buyerAddress, "BuyerTownName", "Tampere");
    setValue(buyerAddress, "BuyerPostCodeIdentifier", "33100");
    setValue(buyerAddress, "CountryCode", "FI");

    Tag &details = requireSubtag(root, "InvoiceDetails");
    setValue(details, "InvoiceTypeCode", "INV01");
    setValue(details, "InvoiceTypeText", "Invoice");
    setValue(details, "OriginCode", "Original");
    setValue(details, "InvoiceNumber", "B2B-1");
    setDate(details, "InvoiceDate", "20181203");
    setAmount(details, "RowsTotalVatExcludedAmount", "125,00");
    setAmount(details, "InvoiceTotalVatExcludedAmount", "125,00");
    setAmount(details, "InvoiceTotalVatAmount", "30,00");
    setAmount(details, "InvoiceTotalVatIncludedAmount", "155,00");

    // Workaround: the class exists, but InvoiceDetails currently omits its
    // placeholder. A dedicated mapping regression will test that omission.
    Tag *vat = details.findSubtag("VatSpecificationDetails");
    if (!vat) {
        auto specification = std::make_unique<VatSpecificationDetails>();
        vat = specification.get();
        details.addSubtag(specification.release());
    }
    setAmount(*vat, "VatBaseAmount", "125,00");
    setValue(*vat, "VatRatePercent", "24");
    setValue(*vat, "VatCode", "S");
    setAmount(*vat, "VatRateAmount", "30,00");
    Tag &terms = requireSubtag(details, "PaymentTermsDetails");
    setValue(terms, "PaymentTermsFreeText", "14 päivää netto");
    setDate(terms, "InvoiceDueDate", "20181217");

    Tag &epi = requireSubtag(root, "EpiDetails");
    setDate(requireSubtag(epi, "EpiIdentificationDetails"), "EpiDate", "20181203");
    Tag &party = requireSubtag(epi, "EpiPartyDetails");
    setIdentifier(requireSubtag(party, "EpiBfiPartyDetails"), "EpiBfiIdentifier",
                  "NDEAFIHH", "IdentificationSchemeName", "BIC");
    Tag &beneficiary = requireSubtag(party, "EpiBeneficiaryPartyDetails");
    setValue(beneficiary, "EpiNameAddressDetails", "Pullin Musiikki Oy");
    setIdentifier(beneficiary, "EpiAccountID", "FI2757800750155447",
                  "IdentificationSchemeName", "IBAN");
    Tag &payment = requireSubtag(epi, "EpiPaymentInstructionDetails");
    setValue(payment, "EpiPaymentInstructionId", "PAYMENT-1");
    setIdentifier(payment, "EpiRemittanceInfoIdentifier", "RF911234567890120",
                  "IdentificationSchemeName", "ISO");
    setAmount(payment, "EpiInstructedAmount", "155,00");
    requireSubtag(payment, "EpiCharge").setAttribute("ChargeOption", "SLEV");
    setDate(payment, "EpiDateOptionDate", "20181217");
    setValue(payment, "EpiPaymentMeansCode", "58");

    root.addSubtag(invoiceRow("1", "Sisustustaulu", "2", "50,00", "100,00",
                              "24,00", "124,00").release());
    root.addSubtag(invoiceRow("2", "Asennus", "1", "25,00", "25,00",
                              "6,00", "31,00").release());
    return invoice;
}

std::unique_ptr<Finvoice3> subrowInvoice()
{
    auto invoice = minimalInvoice();
    Tag &row = requireSubtag(*invoice->root(), "InvoiceRow");
    // InvoiceRowType is a choice: ordinary fields and subrows cannot coexist.
    setValue(row, "ArticleName", "");
    auto subrow = std::make_unique<SubInvoiceRow>();
    setValue(*subrow, "SubArticleName", "Service");
    row.addSubtag(subrow.release());
    return invoice;
}

} // namespace TestSupport
