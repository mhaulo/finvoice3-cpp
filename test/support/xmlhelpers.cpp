#include "xmlhelpers.h"
#include "test_config.h"

#include <stdexcept>

namespace TestSupport {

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

const xmlpp::Element& requireElement(const xmlpp::Node &root, const std::string &xpath)
{
    const auto nodes = root.find(xpath);
    if (nodes.size() != 1) {
        throw std::runtime_error("Expected exactly one XML element at " + xpath
                                 + ", found " + std::to_string(nodes.size()));
    }
    const auto *element = dynamic_cast<const xmlpp::Element*>(nodes.front());
    if (!element) {
        throw std::runtime_error("XPath did not select an XML element: " + xpath);
    }
    return *element;
}

std::string elementText(const xmlpp::Node &root, const std::string &xpath)
{
    const xmlpp::TextNode *text = requireElement(root, xpath).get_child_text();
    return text ? text->get_content().raw() : std::string();
}

} // namespace TestSupport
