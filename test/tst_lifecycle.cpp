#include "support/catch.h"
#include "support/invoicefixtures.h"
#include "support/xmlhelpers.h"

#include <finvoice3/invoice.h>

#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {

class TrackedTag final : public SimpleTag {
public:
    TrackedTag(const std::string &name, short weight, int &destroyed)
        : SimpleTag(name, weight), destroyed(destroyed) {}
    ~TrackedTag() override { ++destroyed; }

private:
    int &destroyed;
};

class TrackedParent final : public ComplexTag {
public:
    explicit TrackedParent(int &destroyed) : ComplexTag("Branch", 0), destroyed(destroyed) {}
    ~TrackedParent() override { ++destroyed; }

private:
    int &destroyed;
};

} // namespace

TEST_CASE("Exclusively owned nested tags are destroyed exactly once with their parent",
          "[unit][lifecycle][ownership]")
{
    int branchDestroyed = 0;
    int firstDestroyed = 0;
    int secondDestroyed = 0;
    {
        ComplexTag root("Root", 0);
        auto branch = std::make_unique<TrackedParent>(branchDestroyed);
        branch->addSubtag(new TrackedTag("First", 0, firstDestroyed));
        branch->addSubtag(new TrackedTag("Second", 1, secondDestroyed));
        root.addSubtag(branch.release());
        CHECK(branchDestroyed == 0);
        CHECK(firstDestroyed == 0);
        CHECK(secondDestroyed == 0);
    }
    CHECK(branchDestroyed == 1);
    CHECK(firstDestroyed == 1);
    CHECK(secondDestroyed == 1);
}

TEST_CASE("Owned tags are destroyed during exception unwinding",
          "[unit][lifecycle][ownership]")
{
    int destroyed = 0;
    const auto operation = [&]() {
        auto parent = std::make_unique<ComplexTag>("Parent", 0);
        parent->addSubtag(new TrackedTag("Child", 0, destroyed));
        throw std::runtime_error("Abort invoice construction");
    };
    REQUIRE_THROWS_AS(operation(), std::runtime_error);
    CHECK(destroyed == 1);
}

TEST_CASE("Moving an owning unique_ptr transfers an invoice without copying it",
          "[integration][lifecycle][ownership]")
{
    auto source = TestSupport::minimalInvoice();
    Finvoice3 *original = source.get();
    auto destination = std::move(source);
    CHECK(source == nullptr);
    REQUIRE(destination.get() == original);
    destination->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(destination->toString()));
    CHECK(TestSupport::elementText(*destination->getDocument()->get_root_node(),
                                  "InvoiceDetails/InvoiceNumber") == "MINIMAL-1");
    // This moves the unique_ptr, not the unsafe implicitly-copyable Finvoice3.
}

TEST_CASE("Built and unbuilt fixtures can be repeatedly created and destroyed",
          "[integration][lifecycle][ownership]")
{
    for (const bool build : {false, true}) {
        DYNAMIC_SECTION((build ? "Built" : "Unbuilt")) {
            for (int iteration = 0; iteration < 5; ++iteration) {
                CAPTURE(iteration);
                auto minimal = TestSupport::minimalInvoice();
                auto b2b = TestSupport::finnishB2bInvoice();
                auto subrows = TestSupport::subrowInvoice();
                REQUIRE(minimal->root() != nullptr);
                REQUIRE(b2b->root() != nullptr);
                REQUIRE(subrows->root() != nullptr);
                if (build) {
                    minimal->build();
                    b2b->build();
                    subrows->build();
                    REQUIRE_NOTHROW(TestSupport::validateXml(minimal->toString()));
                    REQUIRE_NOTHROW(TestSupport::validateXml(b2b->toString()));
                    REQUIRE_NOTHROW(TestSupport::validateXml(subrows->toString()));
                }
            }
        }
    }
}

TEST_CASE("Compaction currently deletes blank children and preserves populated or attribute-only leaves",
          "[unit][lifecycle][ownership][characterization]")
{
    int blankDestroyed = 0;
    int valueDestroyed = 0;
    int attributeDestroyed = 0;
    {
        ComplexTag parent("Parent", 0);
        parent.addSubtag(new TrackedTag("Blank", 0, blankDestroyed));
        auto value = std::make_unique<TrackedTag>("Value", 1, valueDestroyed);
        value->setValue("Kept");
        parent.addSubtag(value.release());
        auto attribute = std::make_unique<TrackedTag>("Attribute", 2, attributeDestroyed);
        attribute->setAttribute("Code", "Kept");
        parent.addSubtag(attribute.release());

        parent.compact();
        CHECK(blankDestroyed == 1);
        CHECK(valueDestroyed == 0);
        CHECK(attributeDestroyed == 0);
        CHECK(parent.findSubtag("Blank") == nullptr);
        CHECK(parent.getSubtags().size() == 2);
        CHECK(TestSupport::requireSubtag(parent, "Value").getName() == "Value");
        CHECK(TestSupport::requireSubtag(parent, "Attribute").getAttribute("Code") == "Kept");
        parent.compact();
        CHECK(blankDestroyed == 1);
        CHECK(parent.getSubtags().size() == 2);
    }
    CHECK(blankDestroyed == 1);
    CHECK(valueDestroyed == 1);
    CHECK(attributeDestroyed == 1);
}

TEST_CASE("Build currently prunes unused model objects before serializing the survivors",
          "[integration][lifecycle][ownership][characterization]")
{
    int blankDestroyed = 0;
    int keptDestroyed = 0;
    auto invoice = TestSupport::minimalInvoice();
    Tag &details = TestSupport::requireSubtag(*invoice->root(), "InvoiceDetails");
    details.addSubtag(new TrackedTag("InvoiceFreeText", 62, blankDestroyed));
    auto kept = std::make_unique<TrackedTag>("InvoiceFreeText", 62, keptDestroyed);
    kept->setValue("Kept note");
    details.addSubtag(kept.release());
    REQUIRE(details.findSubtag("OrderIdentifier") != nullptr);
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    CHECK(blankDestroyed == 1);
    CHECK(keptDestroyed == 0);
    CHECK(details.findSubtag("OrderIdentifier") == nullptr);
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(),
                                  "InvoiceDetails/InvoiceFreeText") == "Kept note");
    invoice.reset();
    CHECK(blankDestroyed == 1);
    CHECK(keptDestroyed == 1);
    // No pointer/reference to a pruned tag or the destroyed invoice is used.
}

TEST_CASE("Compaction currently ignores a complex container's own attributes when testing blankness",
          "[unit][lifecycle][characterization]")
{
    int branchDestroyed = 0;
    int childDestroyed = 0;
    {
        ComplexTag root("Root", 0);
        auto branch = std::make_unique<TrackedParent>(branchDestroyed);
        branch->setAttribute("Code", "Populated attribute");
        branch->addSubtag(new TrackedTag("Blank", 0, childDestroyed));
        CHECK(branch->isBlank());
        root.addSubtag(branch.release());
        root.compact();
        CHECK(root.getSubtags().empty());
        CHECK(branchDestroyed == 1);
        CHECK(childDestroyed == 1);
    }
    CHECK(branchDestroyed == 1);
    CHECK(childDestroyed == 1);
}

TEST_CASE("Validation currently checks the previous XML snapshot until model edits are rebuilt",
          "[integration][lifecycle][characterization]")
{
    auto invoice = TestSupport::minimalInvoice();
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const std::string original = invoice->toString();
    const std::string invalidNumber(21, 'X');
    TestSupport::requireSubtag(*invoice->root(), "InvoiceNumber", true).setValue(invalidNumber);

    CHECK(invoice->toString() == original);
    const auto beforeRebuild = TestSupport::validateInvoice(*invoice);
    CHECK(beforeRebuild.valid);
    CHECK(beforeRebuild.diagnostics.empty());
    invoice->build();
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(),
                                  "InvoiceDetails/InvoiceNumber") == invalidNumber);
    const auto afterRebuild = TestSupport::validateInvoice(*invoice);
    CHECK_FALSE(afterRebuild.valid);
    CHECK(afterRebuild.diagnostics.find("InvoiceNumber") != std::string::npos);
}

TEST_CASE("Direct XML edits currently do not update the model and are replaced by a rebuild",
          "[integration][lifecycle][characterization]")
{
    auto invoice = TestSupport::minimalInvoice();
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    const std::string invalidNumber(21, 'X');
    TestSupport::requireElement(*invoice->getDocument()->get_root_node(), "InvoiceDetails/InvoiceNumber")
            .set_child_text(invalidNumber);
    const auto *modelNumber = dynamic_cast<const SimpleTag*>(invoice->root()->findSubtag("InvoiceNumber", true));
    REQUIRE(modelNumber != nullptr);
    CHECK(modelNumber->getValue() == "MINIMAL-1");
    CHECK_FALSE(TestSupport::validateInvoice(*invoice).valid);

    invoice->build();
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(),
                                  "InvoiceDetails/InvoiceNumber") == "MINIMAL-1");
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    CHECK(TestSupport::validateInvoice(*invoice).valid);
}

TEST_CASE("Explicit compaction currently updates the model without refreshing the built XML",
          "[integration][lifecycle][characterization]")
{
    auto invoice = TestSupport::minimalInvoice();
    TestSupport::requireSubtag(*invoice->root(), "OrderIdentifier", true).setValue("ORDER-1");
    invoice->build();
    const std::string original = invoice->toString();
    REQUIRE_NOTHROW(TestSupport::validateXml(original));
    TestSupport::requireSubtag(*invoice->root(), "OrderIdentifier", true).setValue("");
    invoice->compact();
    CHECK(invoice->root()->findSubtag("OrderIdentifier", true) == nullptr);
    CHECK(invoice->toString() == original);
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(),
                                  "InvoiceDetails/OrderIdentifier") == "ORDER-1");
    invoice->build();
    CHECK(invoice->getDocument()->get_root_node()->find("InvoiceDetails/OrderIdentifier").empty());
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
}

TEST_CASE("Failed validation leaves the model and XML intact so a populated field can be corrected",
          "[integration][lifecycle]")
{
    auto invoice = TestSupport::minimalInvoice();
    const std::string invalidNumber(21, 'X');
    TestSupport::requireSubtag(*invoice->root(), "InvoiceNumber", true).setValue(invalidNumber);
    invoice->build();
    const std::string invalidXml = invoice->toString();
    const auto invalid = TestSupport::validateInvoice(*invoice);
    REQUIRE_FALSE(invalid.valid);
    CHECK(invalid.diagnostics.find("InvoiceNumber") != std::string::npos);
    CHECK(invoice->toString() == invalidXml);
    const auto *modelNumber = dynamic_cast<const SimpleTag*>(invoice->root()->findSubtag("InvoiceNumber", true));
    REQUIRE(modelNumber != nullptr);
    CHECK(modelNumber->getValue() == invalidNumber);

    TestSupport::requireSubtag(*invoice->root(), "InvoiceNumber", true).setValue("CORRECTED-1");
    invoice->build();
    REQUIRE_NOTHROW(TestSupport::validateXml(invoice->toString()));
    CHECK(TestSupport::validateInvoice(*invoice).valid);
    CHECK(TestSupport::elementText(*invoice->getDocument()->get_root_node(),
                                  "InvoiceDetails/InvoiceNumber") == "CORRECTED-1");
}

TEST_CASE("Uncompacted complex tag serialization currently differs between build and toXml",
          "[unit][serialization][lifecycle][characterization]")
{
    ComplexTag parent("Details", 0);
    auto populated = std::make_unique<SimpleTag>("Value", 0);
    populated->setValue("Kept");
    parent.addSubtag(populated.release());
    parent.addSubtag(new SimpleTag("Blank", 1));

    xmlpp::Document direct;
    parent.toXml(direct.create_root_node("Wrapper"));
    xmlpp::Document built;
    parent.build(built.create_root_node("Wrapper")->add_child("Details"));
    CHECK(direct.get_root_node()->find("Details/Blank").empty());
    CHECK(built.get_root_node()->find("Details/Blank").size() == 1);
    CHECK(TestSupport::elementText(*direct.get_root_node(), "Details/Value") == "Kept");
    CHECK(TestSupport::elementText(*built.get_root_node(), "Details/Value") == "Kept");
    CHECK(parent.getSubtags().size() == 2);
    // These generic fragments are not claimed to be schema-valid invoices.
}

TEST_CASE("Owning library types currently advertise copying without a defined safe copy policy",
          "[unit][lifecycle][ownership][characterization]")
{
    CHECK(std::is_copy_constructible<Finvoice3>::value);
    CHECK(std::is_copy_assignable<Finvoice3>::value);
    CHECK(std::is_copy_constructible<ComplexTag>::value);
    CHECK(std::is_copy_assignable<ComplexTag>::value);
    CHECK(std::is_copy_constructible<Invoice>::value);
    CHECK(std::is_copy_assignable<Invoice>::value);
    // Traits only: invoking the implicit shallow copies could double-delete
    // owning pointers. This does not assert that copying is safe or desirable.
}
