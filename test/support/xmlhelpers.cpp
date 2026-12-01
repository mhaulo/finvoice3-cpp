#include "xmlhelpers.h"
#include "test_config.h"

#include <finvoice3/finvoice3.h>

#include <iostream>
#include <sstream>
#include <stdexcept>

namespace TestSupport {

namespace {

class CoutCapture {
public:
    CoutCapture() : original(std::cout.rdbuf(output.rdbuf())) {}
    ~CoutCapture() { std::cout.rdbuf(original); }
    CoutCapture(const CoutCapture&) = delete;
    CoutCapture& operator=(const CoutCapture&) = delete;

    std::string str() const { return output.str(); }

private:
    std::ostringstream output;
    std::streambuf *original;
};

template<typename Element, typename Node>
Element& elementAt(Node &root, const std::string &xpath)
{
    const auto nodes = root.find(xpath);
    if (nodes.size() != 1) {
        throw std::runtime_error("Expected exactly one XML element at " + xpath
                                 + ", found " + std::to_string(nodes.size()));
    }
    auto *element = dynamic_cast<Element*>(nodes.front());
    if (!element) {
        throw std::runtime_error("XPath did not select an XML element: " + xpath);
    }
    return *element;
}

} // namespace

const std::string& schemaPath()
{
    static const std::string path = FINVOICE_TEST_SCHEMA_PATH;
    return path;
}

void validateXml(const std::string &xml)
{
    xmlpp::DomParser parser;
    parser.set_throw_messages(true);
    parser.parse_memory(xml);
    xmlpp::SchemaValidator validator(schemaPath());
    validator.validate(parser.get_document());
}

ValidationResult validateInvoice(const Finvoice3 &invoice)
{
    CoutCapture capture;
    const bool valid = invoice.validate(schemaPath());
    return {valid, capture.str()};
}

xmlpp::Element& requireElement(xmlpp::Node &root, const std::string &xpath)
{
    return elementAt<xmlpp::Element>(root, xpath);
}

const xmlpp::Element& requireElement(const xmlpp::Node &root, const std::string &xpath)
{
    return elementAt<const xmlpp::Element>(root, xpath);
}

std::string elementText(const xmlpp::Node &root, const std::string &xpath)
{
    const xmlpp::TextNode *text = requireElement(root, xpath).get_child_text();
    return text ? text->get_content().raw() : std::string();
}

xmlpp::Element& removeXmlAttribute(xmlpp::Element &element, const std::string &name)
{
    auto *parent = dynamic_cast<xmlpp::Element*>(element.get_parent());
    if (!parent || !element.get_namespace_uri().empty() || !element.get_namespace_prefix().empty()) {
        throw std::invalid_argument("removeXmlAttribute requires an unqualified non-root element");
    }
    const auto attributes = element.get_attributes();
    for (const auto *attribute : attributes) {
        if (!attribute->get_namespace_uri().empty() || !attribute->get_namespace_prefix().empty()) {
            throw std::invalid_argument("removeXmlAttribute requires unqualified attributes");
        }
    }
    if (!element.get_attribute(name)) {
        return element;
    }

    // Public node APIs let the document destroy the old element and all its
    // wrappers together. Do not manually delete document-owned Attribute nodes
    // or suppress LeakSanitizer diagnostics from remove_attribute().
    auto *replacement = parent->add_child_before(&element, element.get_name());
    try {
        for (const auto *attribute : attributes) {
            if (attribute->get_name() != name) {
                replacement->set_attribute(attribute->get_name(), attribute->get_value());
            }
        }
        for (const auto *child : element.get_children()) {
            replacement->import_node(child, true);
        }
    } catch (...) {
        parent->remove_child(replacement);
        throw;
    }
    parent->remove_child(&element);
    return *replacement;
}

} // namespace TestSupport
