#ifndef FINVOICE_TEST_XMLHELPERS_H
#define FINVOICE_TEST_XMLHELPERS_H

#include <libxml++/libxml++.h>

#include <string>

namespace TestSupport {

const std::string& schemaPath();
// Throws on parsing/schema errors so Catch2 can report the original diagnostic.
void validateXml(const std::string &xml);
const xmlpp::Element& requireElement(const xmlpp::Node &root, const std::string &xpath);
std::string elementText(const xmlpp::Node &root, const std::string &xpath);

} // namespace TestSupport

#endif // FINVOICE_TEST_XMLHELPERS_H
