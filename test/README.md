# Tests

The test application uses Catch2 v2 or v3 and the authoritative schema at
`lib/Finvoice3.0.xsd`. The existing `test/Finvoice3.0.xsd` copy is not used by
these tests.

## Building and running

From an empty build directory outside the source tree:

```sh
qmake6 /path/to/finvoice3-cpp/finvoice3-cpp.pro
make -j2
./test/test
```

Use `qmake` instead of `qmake6` if that is the installed executable. The tests
require C++17 and the project's usual libxml++ dependencies.

Catch2 is discovered using its `catch2` pkg-config package. Alternatively:

```sh
qmake6 /path/to/finvoice3-cpp/finvoice3-cpp.pro CATCH2_INSTALL_DIR=/path/to/catch2
```

Use a separate build directory for each Catch2 installation/version. The custom
runner in `main.cpp` provides the only main function; do not link `Catch2Main`.

qmake generates `test_config.h` in the test build directory with the absolute
source path to the schema. The executable can run from any working directory,
but the source schema must remain available. Re-run qmake if the source tree
moves. No test writes an invoice or other output file into the working directory.

Useful filters, supported by both Catch2 versions:

```sh
./test/test '[foundation]'
./test/test '[unit]'
./test/test '[schema]'
./test/test '[serialization]'
./test/test '[regression]'
./test/test '[boundaries]'
./test/test '[raw-api]'
```

Expected validation failures are checked explicitly. The test helper captures
the boolean validation wrapper's stdout diagnostic and restores the stream, so
successful negative tests do not print misleading error messages. Actual failing
assertions still report their diagnostics through Catch2.

## Foundation suites

| File | Coverage |
| --- | --- |
| `tst_schema_validation.cpp` | Valid minimal and Finnish B2B invoices, XML content, missing required number, fixture isolation |
| `tst_serialization.cpp` | Well-formed XML and deterministic fixture serialization |
| `tst_tags.cpp` | Direct, recursive and missing lookup; safe fixture lookup failure |
| `tst_version.cpp` | Agreement between string, numeric and compile-time versions |

## Schema-defect regressions

These tests assert schema-correct behavior, not the current defective behavior.
They run by default, have no hidden/expected-failure annotations, and intentionally
make the overall suite fail until the corresponding library defects are fixed.
`[foundation]` remains available as an independent build/fixture smoke check.

| File / filter | Coverage |
| --- | --- |
| `tst_schema_mapping.cpp` / `[mapping]` | All 12 documented incorrect contextual names and all 7 missing default-tree fields |
| `tst_schema_regressions.cpp` / `[content]` | Definition-header text, optional code attribute and absence of nested code elements |
| `tst_schema_regressions.cpp` / `[ordering]` | Multiple rows before specification; deliverer/manufacturer field order; shipment subdivision/country ordering |
| `tst_schema_regressions.cpp` / `[compaction]` | Required empty BFI container, row/subrow headers, factoring identifier, invoice row and empty-valued AnyPartyCode attribute |

Mapping cases validate a positive-control invoice using an explicitly named raw
tag at the correct schema position **before** checking the built-in constructor.
They then require a direct lookup of the correct placeholder, populate it, check
serialized content and validate the full invoice. Each table entry has a named
Catch2 section, so a failure does not prevent the remaining entries from running.

For empty-content cases, a reference XML copy restores only the expected element
or attribute. The repaired copy must validate first; the actual library output
must then preserve the same form without repair. Definition-header content uses
the same reference-copy approach. These reference controls are not changes to the
library or to the output under test.

Two narrowly scoped workarounds isolate neighboring defects: department/box
mapping controls supply a raw delivery postcode, and empty-row-header checks
supply the missing row-definition value. The postcode and missing-value cases
are tested separately without those workarounds.

The shared `subrowInvoice()` fixture selects only the subrow branch of the
schema's row choice and has its own passing schema-validation control.

## Schema boundaries and negative validation

`tst_schema_boundaries.cpp` uses named, table-driven sections, available through
`[boundaries]` and more specific tags:

| Filter | Coverage |
| --- | --- |
| `[lengths]` | Minimum, maximum and adjacent invalid lengths for names, identifiers, free text, quantities and BFI/account fields |
| `[amounts]` | Ordinary/unit amounts versus EPI precision, signs, decimal separators and integer/fractional limits |
| `[numbers]` | Percentage and exchange-rate patterns |
| `[dates]` | Eight-digit Finvoice dates versus XML Schema dateTime timestamps |
| `[codes]` | Origin/type codes, country/VAT patterns, remittance references and attachment identifiers |
| `[attributes]` | Required, optional, missing, empty, enumerated, length-limited and unexpected attributes |
| `[occurrences]` | Required root/leaf elements, optional containers, finite maxima and repeated unbounded elements |
| `[choices]` | Each VAT-point branch, both/neither branch, absent optional choice, ordinary rows, repeated subrows and illegal mixed rows |
| `[raw-api]` | Invalid values/attributes accepted unchanged by setters but rejected by explicit validation after rebuilding |

Every mutation starts with a complete invoice that first passes authoritative
schema validation. Most boundary cases then edit exactly one aspect of its XML
snapshot through the public `getDocument()` API. This deliberately separates
schema/validator behavior from the constructor and compaction defects exercised
by `[regression]`. The `[raw-api]` cases instead modify the tag model through
setters and rebuild, providing end-to-end coverage of that path too.

Both the independent schema helper and `Finvoice3::validate()` check each mutated
document. Negative cases must produce a schema-validity exception, not merely a
parse failure, and both diagnostics must name the relevant element or attribute.
The unchanged baseline validates first, preventing missing schemas or broken
fixtures from passing as expected negative results.

Expectations follow this bundled XSD, not stricter business assumptions. For
example, quantities are length-limited strings; country/currency and many code
fields have patterns rather than complete enumerated code lists; percentages
are not capped at 100; an eight-digit Finvoice date does not guarantee a real
calendar date. Totals, IBAN/reference checksums and external operator rules are
not validated by these tests. The accepted cases explicitly exercise some of
these distinctions.

Shared helpers live in `support/`. `catch.h` selects the available Catch2 macro
header. `xmlhelpers` validates serialized XML independently of the library's
boolean validation wrapper, retaining exception diagnostics. XML assertions use
XPath and parsed content instead of depending on indentation or attribute order.

## Fixture contracts and known workarounds

- Each factory returns a fresh, exclusively owned, **unbuilt** invoice. Tests can
  change the model before explicitly calling `build()`.
- The minimal fixture populates required invoice/payment structures and one row.
  It also fills an optional BFI name and article name to prevent current
  compaction from deleting required empty containers. It is a small working
  baseline, not a test that schema-valid empty forms are preserved.
- The B2B fixture independently populates parties, postal addresses, transmission
  details, VAT, distinct invoice/due dates, payment instructions and two rows.
  Dates, timestamps and amounts are fixed rather than dependent on the clock.
- `InvoiceDetails` currently omits `VatSpecificationDetails`. The B2B factory
  explicitly adds the existing class if necessary so unrelated integration tests
  can reach validation. This does not repair or assert the missing placeholder.
- Fixture helpers throw descriptive exceptions when an expected tag is missing;
  they do not silently ignore failed lookups.
- The factories express known-valid data. They do not calculate totals, enforce
  setter constraints or implement business-rule validation on the library's behalf.

Defect-specific regressions must exercise the original constructors and empty
forms directly rather than inheriting a workaround that hides the target defect.
