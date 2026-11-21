#include "support/catch.h"
#include "support/invoicefixtures.h"

#include <stdexcept>
#include <vector>

TEST_CASE("Tag lookup distinguishes direct recursive and missing children",
          "[unit][tags][foundation]")
{
    Finvoice3 invoice;
    Tag &root = *invoice.root();

    REQUIRE(root.findSubtag("MessageTransmissionDetails") != nullptr);
    REQUIRE(root.findSubtag("MessageSenderDetails") == nullptr);
    REQUIRE(root.findSubtag("MessageSenderDetails", true) != nullptr);
    REQUIRE(root.findSubtag("NotAFinvoiceElement", true) == nullptr);
}

TEST_CASE("Fixture lookup reports missing tags without dereferencing null",
          "[unit][fixtures][foundation]")
{
    Finvoice3 invoice;
    REQUIRE_THROWS_AS(TestSupport::requireSubtag(*invoice.root(), "NotAFinvoiceElement"),
                      std::runtime_error);
}

TEST_CASE("Simple tag values are stored unchanged and replaced rather than appended",
          "[unit][tags]")
{
    SimpleTag tag("Value", 0);
    CHECK(tag.getValue().empty());
    CHECK(tag.isBlank());
    tag.setValue(u8"Ää & <value>");
    CHECK(tag.getValue() == u8"Ää & <value>");
    CHECK_FALSE(tag.isBlank());
    tag.setValue("Replacement");
    CHECK(tag.getValue() == "Replacement");
    tag.setValue("");
    CHECK(tag.getValue().empty());
    CHECK(tag.isBlank());
}

TEST_CASE("Attribute maps are snapshots and missing attribute lookup currently throws",
          "[unit][tags][characterization]")
{
    SimpleTag tag("Value", 0);
    tag.setAttribute("Code", "First & value");
    CHECK(tag.getAttribute("Code") == "First & value");
    tag.setAttribute("Code", "Replacement");
    CHECK(tag.getAttribute("Code") == "Replacement");
    REQUIRE(tag.getAttributes().size() == 1);

    auto attributes = tag.getAttributes();
    attributes["Code"] = "Snapshot only";
    attributes["Extra"] = "Not in model";
    CHECK(tag.getAttribute("Code") == "Replacement");
    CHECK(tag.getAttributes().size() == 1);
    tag.removeAttribute("Code");
    CHECK(tag.getAttributes().empty());
    REQUIRE_NOTHROW(tag.removeAttribute("Code"));
    REQUIRE_THROWS_AS(tag.getAttribute("Code"), std::out_of_range);
}

TEST_CASE("Weights set before insertion order children and equal weights preserve repeated order",
          "[unit][tags][ordering]")
{
    ComplexTag parent("Parent", 0);
    auto first = std::make_unique<SimpleTag>("Item", 10);
    auto second = std::make_unique<SimpleTag>("Item", 10);
    auto early = std::make_unique<SimpleTag>("Early", 30);
    early->setWeight(5); // Safe: not yet a key in a parent's multiset.
    auto late = std::make_unique<SimpleTag>("Late", 20);
    Tag *firstPointer = first.get();
    Tag *secondPointer = second.get();
    parent.addSubtag(first.release());
    parent.addSubtag(late.release());
    parent.addSubtag(second.release());
    parent.addSubtag(early.release());

    const auto subtags = parent.getSubtags();
    const std::vector<Tag*> ordered(subtags.begin(), subtags.end());
    REQUIRE(ordered.size() == 4);
    CHECK(ordered[0]->getName() == "Early");
    CHECK(ordered[1] == firstPointer);
    CHECK(ordered[2] == secondPointer);
    CHECK(ordered[3]->getName() == "Late");
    CHECK(parent.findSubtag("Item") == firstPointer);
}

TEST_CASE("Clearing a child-container snapshot does not remove the parent's children",
          "[unit][tags]")
{
    ComplexTag parent("Parent", 0);
    parent.addSubtag(new SimpleTag("First", 0));
    parent.addSubtag(new SimpleTag("Second", 1));
    auto snapshot = parent.getSubtags();
    REQUIRE(snapshot.size() == 2);
    snapshot.clear();
    CHECK(snapshot.empty());
    CHECK(parent.getSubtags().size() == 2);
    CHECK(parent.hasSubtag("First"));
    CHECK(parent.hasSubtag("Second"));
}

TEST_CASE("Recursive lookup prefers a direct match over an earlier nested match",
          "[unit][tags][characterization]")
{
    ComplexTag parent("Parent", 0);
    auto branch = std::make_unique<ComplexTag>("Branch", 0);
    auto nested = std::make_unique<SimpleTag>("Target", 0);
    Tag *nestedPointer = nested.get();
    branch->addSubtag(nested.release());
    parent.addSubtag(branch.release());
    auto direct = std::make_unique<SimpleTag>("Target", 10);
    Tag *directPointer = direct.get();
    parent.addSubtag(direct.release());

    CHECK(parent.findSubtag("Target") == directPointer);
    CHECK(parent.findSubtag("Target", true) == directPointer);
    CHECK(TestSupport::requireSubtag(parent, "Branch").findSubtag("Target", true) == nestedPointer);
}
