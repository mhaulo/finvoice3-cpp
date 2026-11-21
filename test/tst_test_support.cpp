#include "support/catch.h"
#include "support/xmlhelpers.h"

#include <clocale>
#include <stdexcept>
#include <string>

namespace {

class CTypeLocaleGuard {
public:
    CTypeLocaleGuard()
    {
        const char *locale = std::setlocale(LC_CTYPE, nullptr);
        if (!locale) {
            throw std::runtime_error("Cannot read C character locale");
        }
        original = locale;
        if (!std::setlocale(LC_CTYPE, "C")) {
            throw std::runtime_error("Cannot select the standard C locale");
        }
    }
    ~CTypeLocaleGuard() { std::setlocale(LC_CTYPE, original.c_str()); }
    CTypeLocaleGuard(const CTypeLocaleGuard&) = delete;
    CTypeLocaleGuard& operator=(const CTypeLocaleGuard&) = delete;

private:
    std::string original;
};

} // namespace

TEST_CASE("Unicode assertion diagnostics remain UTF-8 under the C locale",
          "[unit][test-support][reporting]")
{
    // The guard restores locale state even if a fatal assertion throws.
    CTypeLocaleGuard locale;
    const Glib::ustring text = u8"Ää & 漢字 😀";
    const std::string expected = Catch::StringMaker<std::string>::convert(text.raw());
    CHECK(Catch::StringMaker<Glib::ustring>::convert(text) == expected);
    CHECK(text == Glib::ustring(u8"Ää & 漢字 😀"));
    CHECK(text.raw() == u8"Ää & 漢字 😀");
}

TEST_CASE("Test attribute removal preserves content other attributes and sibling position",
          "[unit][test-support][attributes]")
{
    xmlpp::Document document;
    auto &root = *document.create_root_node("Root");
    root.add_child("Before");
    auto *field = root.add_child("Field");
    field->set_attribute("Remove", "X");
    field->set_attribute("Keep", u8"Ää & value");
    field->add_child_text(u8"Text & 漢字");
    field->add_child("Nested")->add_child_text("Nested value");
    root.add_child("After");

    auto &replacement = TestSupport::removeXmlAttribute(*field, "Remove");
    CHECK(replacement.get_attribute("Remove") == nullptr);
    CHECK(replacement.get_attribute_value("Keep") == u8"Ää & value");
    CHECK(TestSupport::elementText(root, "Field") == u8"Text & 漢字");
    CHECK(TestSupport::elementText(root, "Field/Nested") == "Nested value");
    CHECK(root.find("Field").size() == 1);
    CHECK(root.find("Before/following-sibling::*[1][self::Field]").size() == 1);
    CHECK(root.find("Field/following-sibling::*[1][self::After]").size() == 1);
    CHECK(&TestSupport::removeXmlAttribute(replacement, "Remove") == &replacement);
    // field points at the deleted original and is never dereferenced again.
}

TEST_CASE("Test attribute removal rejects unsupported namespace and root mutations without changes",
          "[unit][test-support][attributes]")
{
    xmlpp::Document document;
    auto &root = *document.create_root_node("Root");
    root.set_attribute("Keep", "X");
    REQUIRE_THROWS_AS(TestSupport::removeXmlAttribute(root, "Keep"), std::invalid_argument);
    CHECK(root.get_attribute_value("Keep") == "X");

    auto *namespaced = root.add_child_with_new_ns("Field", "urn:fixture", "fixture");
    namespaced->set_attribute("Keep", "X");
    REQUIRE_THROWS_AS(TestSupport::removeXmlAttribute(*namespaced, "Keep"), std::invalid_argument);
    CHECK(namespaced->get_attribute_value("Keep") == "X");

    root.set_namespace_declaration("urn:attribute", "attribute");
    auto *qualifiedAttribute = root.add_child("Field");
    qualifiedAttribute->set_attribute("Keep", "X", "attribute");
    REQUIRE_THROWS_AS(TestSupport::removeXmlAttribute(*qualifiedAttribute, "Keep"), std::invalid_argument);
    CHECK(qualifiedAttribute->get_attribute_value("Keep", "attribute") == "X");
}
