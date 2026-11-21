#ifndef FINVOICE_TEST_XMLHELPERS_H
#define FINVOICE_TEST_XMLHELPERS_H

#include <libxml++/libxml++.h>

#include <string>

class Finvoice3;

namespace TestSupport {

struct ValidationResult {
    bool valid;
    std::string diagnostics;
};

const std::string& schemaPath();
// Throws on parsing/schema errors so Catch2 can report the original diagnostic.
void validateXml(const std::string &xml);
// Validate the built XML snapshot without rebuilding; capture the library's
// stdout diagnostic and restore the stream even if validation throws.
ValidationResult validateInvoice(const Finvoice3 &invoice);
xmlpp::Element& requireElement(xmlpp::Node &root, const std::string &xpath);
const xmlpp::Element& requireElement(const xmlpp::Node &root, const std::string &xpath);
std::string elementText(const xmlpp::Node &root, const std::string &xpath);

} // namespace TestSupport

#endif // FINVOICE_TEST_XMLHELPERS_H
