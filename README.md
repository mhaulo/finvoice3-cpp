# libfinvoice3-cpp

C++ library for generating Finvoice 3.0 invoices.

## Introduction

This library provides tools for generating electronic invoices in the Finvoice 3.0 standard. The output is XML data.

Finvoice is a fairly large standard. Currently the focus of this library is on features needed for typical B2B invoices between two Finnish companies and service (or consulting) products.

## Requirements

- C++ compiler supporting C++17
- qmake (comes with Qt)
- Make tool:
  - Linux/macOS: `make`
  - Windows (MinGW): `mingw32-make`
  - Windows (MSVC): `nmake`
- (optional) Qt Creator IDE


## Project structure

finvoice3-cpp/
│
├── lib/ # library source
│ ├── (source files)
│ └── lib.pro
│
├── test/ # test application
│ ├── main.cpp
│ ├── (other test files)
│ └── test.pro
│
└── finvoice3-cpp.pro # subdirs project file


## How to use this library

```
// Include the main header file
#include "finvoice3.h"

// Check which version of the library you are using.
std::string version = Finvoice3::version();

// Get the root element.
Finvoice3 finvoice;
Tag *root = finvoice.root();

// Use findSubtag to fetch a pointer to the element you want to modify.
// When the second argument is true, search will be done recursively through
// child elements.
Tag *messageSenderDetails = root->findSubtag("FromIdentifier", true);

// Write value to the element.
fromIdentifier->setValue("00371234567890");

// Set attribute value.
fromIdentifier->setAttribute("SchemeID", "0037");

// Add new child elements. For simplicity, populating invoice row data
// has been omitted here.
Tag *invoiceRow = new InvoiceRow;
root->addSubtag(invoiceRow);

// Build the invoice structure.
finvoice.build();

// Validate the structure.
finvoice.validate();

// Write the generated XML to a string.
std::string output = finvoice.toString();
```

## Building from source


On Linux command line:

```
qmake lib.pro
make
```

You may also add configuration flags:

```
qmake CONFIG+=release
```

or

```
qmake CONFIG+=debug
```

To clean the build, run

```
make clean
```



The output should be a static library file (.a), located in build/ directory.


In Qt Creator:

1. Open Qt Creator
2. Select File → Open File or Project
3. Open finvoice3-cpp.pro (the subdirs project)
4. Select the appropriate Kit
5. Click Build

Qt Creator will automatically build the library and then the test project.

### Building and running tests

The tests support Catch2 v2 (header-only) and v3 (compiled library). Install
either version and make its `catch2` pkg-config package available, or pass its
installation prefix to qmake using `CATCH2_INSTALL_DIR` (also accepted as an
environment variable). For example, from a separate build directory:

```
qmake /path/to/finvoice3-cpp/finvoice3-cpp.pro
make
./test/test
```

For a custom installation, add `CATCH2_INSTALL_DIR=/path/to/catch2` to the
qmake command. This prefix should contain `include/catch2` and, for v3,
`lib/libCatch2`. The tests provide their own main function, so `Catch2Main`
is not linked.

See [test/README.md](test/README.md) for suite filters, fixture contracts and
schema-path configuration. Tests use `lib/Finvoice3.0.xsd`, independently of
their working directory.

## Using the library in another project

1. Copy the generated library file (.a or .lib) to your project.
2. Copy header files to your project.

Add these files to you project following the instruction of the build tool of your project.


## Contributing

1. Fork it!
2. Create your feature branch: `git checkout -b my-new-feature`
3. Commit your changes: `git commit -am 'Add some feature'`
4. Push to the branch: `git push origin my-new-feature`
5. Submit a pull request

## License

This library is licensed under LGPL 2.1; see COPYING for more information.

## Finvoice schema review findings

### Scope and verification

Reviewed the library's element constructors, parent/child relationships, ordering
weights, attributes, compaction, serialization and validation against
`lib/Finvoice3.0.xsd`. This is a review of the bundled schema, not a certification
against current Finvoice business rules, EN16931 rules or an operator's rules.
No library implementation or existing tests were changed for this review.

The library intentionally exposes a raw API. Allowing callers to construct an
invalid document is therefore not, on its own, a bug. Incorrect built-in names,
incorrect built-in ordering, and destruction of schema-valid content are bugs;
missing conveniences and unchecked constraints are distinguished below.

Verification included a constructor-to-schema comparison and standalone C++
probes linked against the built library. A populated minimal invoice validated
successfully against `lib/Finvoice3.0.xsd`, establishing a working baseline.
The probes then reproduced the ordering, definition-header, compaction and
validation-snapshot issues described below. Separate schema checks confirmed
that the empty forms discussed in finding 4 are actually permitted by the XSD.

### Confirmed defects

#### 1. High: built-in elements have names not declared by the schema

XML names are case-sensitive. Populating any of these built-in placeholders
emits an element the schema rejects in that location; looking up the correct
schema name instead returns `nullptr`.

| Source | Built-in name | Required schema name | XSD reference |
| --- | --- | --- | --- |
| `lib/finvoice.cpp:54` | `SellerOrganisationNumber` | `SellerOrganisationUnitNumber` | line 10 |
| `lib/anypartycommunicationdetails.cpp:26` | `AnyPartyEmailaddressIdentifier` | `AnyPartyEmailAddressIdentifier` | line 1147 |
| `lib/deliverypartydetails.cpp:31` | `DeliveryDepartment` | `DeliveryOrganisationDepartment` | line 271 |
| `lib/deliverypostaladdressdetails.cpp:29` | `DeliveryPostCostIdentifier` | `DeliveryPostCodeIdentifier` | line 287 |
| `lib/deliverypostaladdressdetails.cpp:33` | `DeliveryPostOfficeBoxIdentifier` | `DeliveryPostofficeBoxIdentifier` | line 291 |
| `lib/factoringpartypostaladdressdetails.cpp:29` | `FactoringPartyPostCostIdentifier` | `FactoringPartyPostCodeIdentifier` | line 150 |
| `lib/invoicerecipientpostaladdressdetails.cpp:29` | `InvoiceRecipientPostCostIdentifier` | `InvoiceRecipientPostCodeIdentifier` | line 536 |
| `lib/partialpaymentdetails.cpp:31` | `ProcessingCostAmount` | `ProsessingCostsAmount` | line 952 |
| `lib/rowoverduepaymentdetails.cpp:37` | `RowCollectionuQuantity` | `RowCollectionQuantity` | line 861 |
| `lib/subinvoicerow.cpp:76` | `SubRowDeliveryIdentifer` | `SubRowDeliveryIdentifier` | line 683 |
| `lib/subinvoicerow.cpp:87` | `SubRowBuyerReferenceIdentifer` | `SubRowBuyerReferenceIdentifier` | line 694 |
| `lib/subinvoicerow.cpp:100` | `SubRowLatestMeterReadingText` | `SubRowLatestMeterReadingDate` | line 758 |

The unusual spelling `ProsessingCostsAmount` and lowercase `office` in
`DeliveryPostofficeBoxIdentifier` are in the supplied schema and must be matched
exactly. In particular, the delivery postcode error prevents a fully populated
`DeliveryPostalAddressDetails` from validating without a manual replacement.

**Recommendation:** correct the constructor literals and test each affected
element in its actual parent context, not just against a global name list.

#### 2. High: DefinitionHeaderText has the wrong content model

`lib/definitionheadertext.cpp:24-27` derives from `ComplexTag` and adds a child
`DefinitionCode`. The XSD, lines 447-454, specifies text content with an optional
`DefinitionCode` **attribute**. There is no `DefinitionCode` child element.

Calling `setValue("Header")` silently does nothing because
`ComplexTag::setValue()` is a no-op (`lib/complextag.cpp:132-135`). If a definition
value is populated, compaction removes the empty header and validation fails
because the required header is missing. Populating the nested code instead
produces an illegal child element. This was reproduced with a populated
`DefinitionValue`.

**Recommendation:** model this as simple content, like
`RowDefinitionHeaderText` and `SubRowDefinitionHeaderText`.

#### 3. High: built-in ordering can violate xs:sequence

- **Invoice rows versus specification:** `InvoiceRow` has weight 100
  (`lib/invoicerow.cpp:36`), as does `SpecificationDetails`
  (`lib/specificationdetails.cpp:25`). The latter is inserted by the root
  constructor before callers append rows. Equal weights compare equivalent
  (`lib/tag.cpp:46-49`, `lib/util.h:25-31`), so an appended row follows a populated
  specification. The XSD requires all `InvoiceRow` elements before
  `SpecificationDetails` (lines 49-50). A valid baseline became invalid simply
  by populating `SpecificationFreeText`; this was reproduced.
- **Delivery country fields:** `lib/deliverydetails.cpp:43-45` assigns
  `DelivererCountryCode` an earlier weight than `DelivererName` and
  `DelivererCountrySubdivision`. The schema requires the opposite order
  (lines 232-234). The same error occurs for `ManufacturerCountryCode` versus
  `ManufacturerName` and `ManufacturerCountrySubdivision` (source lines 58-60;
  XSD lines 247-249). These fail when the conflicting fields are populated.
- **Latent collision:** `ShipmentCountrySubdivision` and `CountryCode` both
  have weight 4 (`lib/shipmentpostaladdressdetails.cpp:30-31`), although they
  occupy different sequence positions (XSD lines 212-213). Their current
  constructor insertion order is correct, so this collision alone is not a
  demonstrated invalid-output case.

**Recommendation:** assign distinct ordering keys to distinct schema positions;
only repeated occurrences of the same sequence element should share a key.

#### 4. High: compaction removes content that the schema requires or permits

`Finvoice3::build()` always calls `compact()` (`lib/finvoice3.cpp:70-72`).
`ComplexTag::compact()` deletes every child considered blank
(`lib/complextag.cpp:103-119`), without considering required occurrences.
`Tag::compact()` also removes all attributes with empty values
(`lib/tag.cpp:81-90`). Empty, absent and optional are not interchangeable in XSD.

Concrete examples:

- `EpiBfiPartyDetails` is required inside `EpiPartyDetails`, but its own children
  are optional (XSD lines 337-347). An empty `<EpiBfiPartyDetails/>` is valid;
  the library removes it. A populated otherwise-valid invoice with no BFI name
  or identifier failed validation for this reason in the probe.
- `RowDefinitionHeaderText` and `SubRowDefinitionHeaderText` are required but
  allow empty text with no attributes (XSD lines 645-654 and 836-845).
  A nonempty definition value with an intentionally empty header loses the
  header. The subrow case was reproduced.
- `FactoringAgreementIdentifier` is required but permits empty text
  (XSD line 138). It is removed even when other factoring fields retain the
  containing element.
- `InvoiceRow` is required at least once, but its group contains only optional
  fields and the other choice also permits zero subrows (XSD lines 49,
  543-625 and 823-827). A schema-permitted empty row is pruned.
- `AnyPartyText/@AnyPartyCode` is required but permits an empty value
  (XSD lines 1288-1300 and 1327-1332). Setting it to `""` on a populated
  `AnyPartyText` loses the attribute and fails validation; this was reproduced.

`EpiReference::isBlank()` explicitly returns false (`lib/epireference.cpp:27-30`),
which preserves one required empty-capable element, but the treatment is not
applied consistently elsewhere.

**Recommendation:** separate omission of unused placeholders from serialization
of explicitly present empty elements/attributes. Preserve required empty forms;
do not infer schema optionality solely from a blank value.

#### 5. High: building permanently deletes parts of the editable model

Beyond the schema error above, compaction actually deletes objects rather than
just omitting them from XML (`lib/complextag.cpp:111-114`). After a build, unused
placeholders cannot be found, and pointers previously returned for those tags
are dangling. For example, `OrderIdentifier` exists before building the valid
baseline and is absent afterwards. Callers retaining such pointers risk
use-after-free when continuing invoice construction.

Repeated `build()` itself succeeded in the probe; the problem is loss of model
elements and pointer lifetime, not an unconditional failure on the second build.

**Recommendation:** make building non-destructive, or explicitly document and
separate a destructive finalization step from ordinary serialization.

### Incomplete schema coverage and API shortcomings

#### 6. Medium: schema fields are missing from the default object tree

These are missing placeholders, not claims that raw construction is impossible:
callers can add a suitable `SimpleTag` or the existing complex class with the
correct parent and ordering weight.

| Parent / missing child | Source | XSD reference |
| --- | --- | --- |
| `InvoiceDetails/VatSpecificationDetails` | `lib/invoicedetails.cpp:97-102`; class exists in `lib/vatspecificationdetails.cpp` but is never added | line 482 |
| `ChargeDetails/BaseAmount` | `lib/invoicechargedetails.cpp:25-33` | line 1228 |
| `RowDefinitionDetails/RowDefinitionValue` | `lib/rowdefinitiondetails.cpp:24-27` | line 845 |
| `PackageDetails/PackageNetWeight` | `lib/packagedetails.cpp:24-31` | line 259 |
| `ShipmentPartyDetails/ShipmentSiteCode` | `lib/shipmentpartydetails.cpp:27-35` | line 219 |
| `SubRowDeliveryDetails/SubRowDelivererIdentifier` | `lib/subrowdeliverydetails.cpp:27-48` | line 793 |
| `SubInvoiceRow/SubRowDiscountAmount` | `lib/subinvoicerow.cpp:103-107` | line 762 |

The missing VAT specification is the immediate cause of the existing B2B test's
failed lookup (`test/tst_finvoice3.cpp:139-140`). Adding a charge base amount
requires fixing the following fields' weights too: the existing
`VatCategoryCode` already occupies weight 4.

#### 7. Medium: schema choices are exposed without guidance

- `VatPoint` creates both `VatPointDate` and `VatPointDateCode`
  (`lib/vatpoint.cpp:24-28`), but the XSD permits exactly one when `VatPoint` is
  present (lines 1176-1191). Populating both was reproduced as invalid.
- `InvoiceRowType` chooses between `InvoiceRowGroup` and a sequence of
  `SubInvoiceRow` elements (XSD lines 823-827). Ordinary row fields and subrows
  cannot be mixed within the same row under this schema. The commented-out
  subrow insertion in `lib/invoicerow.cpp:118` does not explain this restriction.

These are raw-API responsibilities, not a request to add mandatory setter
validation. Document the alternatives and provide schema-valid examples of each.

#### 8. Medium: required attributes and lexical formats are caller-only knowledge

Most schema types are represented by untyped `SimpleTag` strings. For example:

| Schema requirement | Current exposure |
| --- | --- |
| `date`: eight digits and `Format="CCYYMMDD"` (XSD lines 1524-1540) | Date placeholders do not supply the attribute or formatting. `MessageTimeStamp` is a different type, `xs:dateTime`. |
| `amount`, `epiAmount`, `unitAmount`: required currency attribute and specific comma-decimal formats (lines 1542-1602) | Setters accept arbitrary strings; EPI amounts specifically require two decimal places. |
| `EpiAccountID`, `DebitedAccountID`: required identification scheme (lines 294-306) | `EpiAccountId` does not initialize it. |
| `EpiBfiIdentifier`: required scheme `BIC` (lines 308-319) | The default constructor used by `EpiBfiPartyDetails` supplies no scheme. |
| `SellerAccountID`, `SellerBic`, `EpiCharge`: required scheme/charge attributes | Convenience constructors default these attributes to empty strings, which compaction removes. |
| `AnyPartyText`, `RowAnyPartyText`, `SubRowAnyPartyText`: required `AnyPartyCode` attribute (lines 1288-1300) | Generic text placeholders provide no indication that the attribute is required. |

Code lists, lengths and patterns are likewise not enforced by setters. This is
consistent with the raw API, but it needs documentation or optional helpers;
`build()` success only means serialization succeeded. XSD validation must be an
explicit final check. Arithmetic consistency, valid real-world calendar dates,
checksums and business rules need checks beyond what this XSD expresses.

#### 9. Medium: repeated elements require manual weights and traversal

Repeated elements are supported by the `multiset`, but constructors generally
create only one placeholder. Examples include organisation names, street lines,
VAT specifications, payment terms and partial-payment fields. `findSubtag()`
returns only the first match (`lib/complextag.cpp:81-100`); callers must traverse
`getSubtags()` to obtain the others.

There is no append-by-schema-name helper, occurrence metadata or removal method.
Adding a repeated `SimpleTag` without an explicit weight defaults it to zero
(`lib/tag.h:34`), which can move it ahead of the required sequence position.
This is an ergonomics/documentation gap, not an inherent limit of one occurrence.
The lack of a removal method also makes replacing incorrect placeholders and
switching choice branches awkward.

#### 10. Medium: mutable ordering keys can invalidate the container ordering

`Tag::setWeight()` changes the key used by `TagComparator` without removing and
reinserting the tag (`lib/tag.cpp:100-103`, `lib/util.h:25-31`). Once inserted
into a `ComplexTag`'s `multiset`, changing a tag's weight violates the ordering
assumption of the associative container. Serialization may retain the old order
instead of the newly requested schema position.

**Recommendation:** configure weights before insertion, or expose a parent-owned
reordering operation that removes and reinserts the entry.

#### 11. Medium: validation checks a possibly stale XML snapshot

`Finvoice3::validate()` parses `toString()` rather than the current tag tree
(`lib/finvoice3.cpp:100-108`). After building a valid invoice, clearing its model's
required `InvoiceNumber` and calling `validate()` without rebuilding still
returned true in the probe. This does not validate the edited model; it validates
the previous document. `getDocument()` also exposes a mutable document separately
from the model (`lib/finvoice3.cpp:85-87`).

The catch block prints diagnostics to standard output and returns only a boolean
(`lib/finvoice3.cpp:111-115`), making schema errors, schema-loading problems and
parse errors difficult to handle separately in applications.

**Recommendation:** document the snapshot lifecycle clearly, or track dirty
state/provide an explicit build-and-validate operation. Return structured error
details or allow the caller to handle validation exceptions.

#### 12. Low: standalone helper defaults are not valid contextual element names

The default constructors of `PartyIdentifier`, `PartyLegalRegId`, `DestinationName`,
`EpiAccountId` and `EpiAmount` use names not declared as elements by this schema
(see their respective `.cpp` files, line 22). Existing parent constructors
usually pass appropriate contextual names, so this does not make those normal
paths invalid. Direct use of the defaults can nevertheless emit undeclared names;
`EpiAccountId` additionally differs from `EpiAccountID` in capitalization.

Require a contextual name, or explain that these classes represent reusable XSD
types rather than standalone schema elements.

### Additional library safety issue

#### 13. High: owning objects are implicitly shallow-copyable

`Finvoice3` owns and deletes `document` and `finvoice`
(`lib/finvoice3.h:49-51`, `lib/finvoice3.cpp:30-34`), and `ComplexTag` deletes its
child pointers (`lib/complextag.cpp:34-40`). Neither class declares a safe copy
policy. Compiler-generated copying therefore shares owning pointers and can
cause double deletion or use-after-free. The older `Invoice` class has the same
problem with its document (`lib/invoice.h:25-35`, `lib/invoice.cpp:22-33`).

This is a C++ ownership defect rather than an XSD mismatch. Disable copying or
implement deep copying and appropriate move semantics. Also document ownership
transfer in `addSubtag()`; adding the same pointer twice or sharing it between
parents is currently accepted and leads to multiple deletion.

### Regression-test and documentation gaps

The test-file references in this review describe the original test layout.
The foundation test refactor subsequently replaced `test/tst_finvoice3.cpp`
with focused suites and shared fixtures; the former fixture/path/version issues
are addressed there without changing the library defects described above.

- The trivial build test checks XML parsing, not XSD validity
  (`test/tst_finvoice3.cpp:14-23`). A freshly built empty invoice is not a valid
  invoice, which is acceptable for a raw API but should not imply compliance.
- The B2B test stops at the missing VAT-specification lookup, so later validation
  is never reached. It also assigns the intended due date to `invoiceDate`
  instead of `invoiceDueDate` (lines 155-158), overwriting the invoice date and
  leaving the due-date placeholder empty.
- Its schema path, `../../../test/Finvoice3.0.xsd` (line 230), depends on the build
  directory layout. Tests should use a configured absolute path or a reliably
  deployed schema.
- `test/Finvoice3.0.xsd` duplicates the library schema. Their current differences
  are comments, not effective schema rules; use one authoritative copy to avoid
  future drift.
- The introductory example declares `messageSenderDetails` but dereferences
  undeclared `fromIdentifier`, omits the `InvoiceRow` header and calls
  `validate()` without its required schema-path argument. It should not be used
  as a compilable, schema-valid invoice example in its present form.

### Suggested repair order

1. Correct built-in element names, definition-header modeling and sequence weights.
2. Preserve schema-valid empty content and separate serialization from destructive
   model compaction; establish safe ownership/copy behavior.
3. Fill the missing schema placeholders and document choices, repetitions,
   required attributes and the validation lifecycle.
4. Add focused schema-validation regressions for each defect, plus a complete
   valid invoice fixture that reaches validation regardless of unrelated tests.
