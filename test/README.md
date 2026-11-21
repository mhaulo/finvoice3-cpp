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
./test/test '[lifecycle]'
./test/test '[ownership]'
./test/test '[characterization]'
./test/test '[test-support]'
./test/test '[reporting]'
./test/test '~[regression]'
```

Expected validation failures are checked explicitly. The test helper captures
the boolean validation wrapper's stdout diagnostic and restores the stream, so
successful negative tests do not print misleading error messages. Actual failing
assertions still report their diagnostics through Catch2.

## Sanitizer builds

Sanitizers are opt-in; ordinary builds are unchanged. The shared
`config/sanitizers.pri` instruments **both** the static library and test executable
with AddressSanitizer and UndefinedBehaviorSanitizer, disables sanitizer recovery
and preserves frame pointers. A GCC-compatible or Clang qmake toolchain is
required. From a fresh build directory:

```sh
qmake6 /path/to/finvoice3-cpp/finvoice3-cpp.pro CONFIG+=debug CONFIG-=release CONFIG+=finvoice_sanitize
make -j2
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./test/test '~[regression]'
```

The explicit filter above checks the currently passing suites without confusing
known schema assertion failures with a sanitizer failure. Omit it to exercise
the full suite; known schema regressions still produce a nonzero exit. No leak
or sanitizer suppressions are shipped. Third-party dependency libraries may not
themselves be instrumented. Leak-check availability depends on the runtime/OS;
Linux GCC is the validation environment for this project setup.

## Repeatable compiler/Catch2 matrix

The optional `run_matrix.py` runner requires Python 3.8+ and a POSIX make/qmake
layout. It needs no additional Python packages and does not install compilers or
dependencies. With no compiler options it selects installed `g++`/`clang++`
executables; explicitly requesting a missing compiler is an error, not a passed
or silently skipped configuration. With no Catch2 options it uses system
pkg-config discovery.

For example, from the source root:

```sh
python3 test/run_matrix.py --build-root /tmp/opencode --qmake qmake6 --compiler g++ --catch2-prefix v2=/opt/catch2-v2 --catch2-prefix v3=/opt/catch2-v3 --sanitize
```

Repeat `--compiler clang++` to include Clang when installed. Each compiler/Catch2
combination gets separate debug and release builds; `--sanitize` adds a debug
ASan/UBSan build. Repeat `--catch2-pkgconfig LABEL=/path/to/pkgconfig` to test a
specific pkg-config discovery path instead of a prefix. Labels must be unique.
`--jobs` controls make parallelism (default 2).

Every invocation creates a fresh directory below `--build-root`; it never reuses,
cleans or deletes existing builds. Library and test projects are each explicitly
configured with the chosen compiler, mode and instrumentation. Each test process
runs away from the source/executable directory, in randomized order with a
recorded seed (`--seed`, default 12345).

Artifacts include configure/build logs, compiler/qmake version logs, per-row
JUnit XML, test-process logs and `summary.json`. A row fails on a configure/build
error, nonzero test exit, missing/malformed report, zero executed tests or reported
test failures/errors. Failed rows remain failed in the summary and make the
runner return nonzero; there is no whitelist for the known schema failures.
The runner continues through independent rows to collect their results.

By default **all tests run**, including the currently failing `[regression]`
tests, so the current full matrix is expected to report failures. To explicitly
check only the currently passing suites, append:

```sh
--test-filter '~[regression]'
```

The selected filter is recorded in the summary. A filtered green matrix must not
be presented as a passing full suite. Sanitizer rows additionally enforce leak
detection and halt-on-error settings; custom runtime options are preserved, but
these mandatory settings are appended last. No automatic retries are performed.

The runner is CI-provider-independent. A CI job can invoke the same command,
honor its exit status, and publish the run directory's logs/JUnit/JSON artifacts.
Windows/native MSVC layouts require a separate runner and are not covered by this
POSIX automation.

Runner logic has standard-library unit tests, including failure propagation,
explicit filters, configuration isolation and rejection of empty reports:

```sh
python3 -m unittest discover -s test -p test_run_matrix.py -v
```

### Test-system compatibility regressions

`tst_test_support.cpp` covers two issues found by the first JUnit/sanitizer matrix:

- **Locale-sensitive diagnostics:** `Glib::ustring`'s stream operator converts
  UTF-8 to the active C locale. Catch2 v2's JUnit reporter renders successful
  assertions too, so comparing valid Unicode values could throw a GLib conversion
  exception while producing the report. `support/catch.h` now supplies a
  `Catch::StringMaker<Glib::ustring>` that formats `raw()` UTF-8 through Catch2's
  standard string formatter. A regression forces the standard C locale with a
  restoring guard and exercises both explicit formatting and assertion output.
  Assertions and Unicode inputs are unchanged; no global locale initialization
  is needed to make the reports pass.
- **Dependency wrapper leak in XML mutation:** with libxml++ 2.40.1, calling
  `Element::remove_attribute()` after `set_attribute()` leaks a 16-byte C++
  wrapper. This reproduced using only a local `xmlpp::Document`, with no FINVOICE3
  code linked; keeping the attribute did not leak. Thirteen test-only removals
  accounted for the original 208-byte LeakSanitizer report.

The independent dependency reproducer is:

```cpp
xmlpp::Document document;
auto *element = document.create_root_node("Root");
element->set_attribute("Code", "X");
element->remove_attribute("Code");
```

Boundary tests now use `TestSupport::removeXmlAttribute()` instead. This helper
replaces an unqualified non-root fixture element at the same sibling position,
copies all remaining attributes and child content, then removes the complete old
element through the document's normal node-ownership API. It returns the new
element: pointers/references to the old element and descendants must not be used.
An absent attribute is a no-op; unsupported namespace/root mutations are rejected
without changing the document. Helper regressions verify content, sibling order,
other attributes, repeated removal and those rejection paths.

These are test-system adaptations, not changes to FINVOICE3 implementation or
validation behavior. No sanitizer suppressions, manual deletion of dependency
wrappers or disabled leak checks are used. Leak detection remains enabled for
all sanitizer matrix rows.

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

## Serialization, tags and object lifecycle

The expanded `tst_serialization.cpp`, `tst_tags.cpp` and `tst_lifecycle.cpp` cover:

- Round trips of special characters, apparent XML, pre-escaped-looking text,
  Unicode, line breaks and tabs. Assertions inspect reparsed values rather than
  requiring a particular entity spelling or attribute-quote style.
- Attribute escaping using the schema's free-form `SchemeVersion` attribute,
  including an attempted extra-attribute injection. Complete invoice outputs
  are checked against the authoritative schema.
- Distinct repeated leaf/row values, insertion order and schema position.
- Repeated builds with no duplicate roots, children or attributes; omission of
  unused optional placeholders; preservation of the required empty EPI reference.
- Agreement between `toXml()` and `build()` for populated, explicitly compacted
  generic tags. These isolated fragments are not claimed to be valid invoices.
- Value replacement, attribute/container snapshots, lookup precedence and
  weights configured **before** insertion into the parent's multiset.
- Exclusive ownership and nested destruction, exception unwinding, moving an
  owning `unique_ptr`, and repeated construction/destruction of built and unbuilt
  fixtures. Instrumented test tags count destructor calls.
- Validation failure without mutation of the model/XML, followed by correction
  and a successful rebuild/validation.

### Characterization is not a new contract

Tests tagged `[characterization]` deliberately record current behavior where
the API contract or repair policy remains undecided:

- Compaction destroys blank model objects and currently ignores a complex
  container's own attributes when deciding whether it is blank.
- Model edits do not refresh the built XML until `build()`; direct XML edits do
  not update the model and are replaced on rebuild. Explicit `compact()` changes
  the model but leaves the built XML snapshot untouched.
- Uncompacted `ComplexTag::toXml()` filters blank children whereas its `build()`
  emits them. The explicitly compacted comparison is covered separately.
- Attribute lookup currently throws for missing keys, recursive lookup prefers
  direct matches, and owning types currently advertise copying through C++ type
  traits.

These assertions are observations, not endorsements of defects or requirements
to retain unsafe behavior. A deliberate lifecycle/ownership fix may require
updating the corresponding characterization tests. The schema-correct
`[regression]` assertions remain separate and are not weakened by these tests.

No test performs an implicit copy of an owning library object: copying could
double-delete pointers. The traits checks only describe API availability and do
not establish safe copy semantics. Tests also avoid dereferencing pruned tags,
sharing an owned pointer between parents, inserting duplicate owning pointers,
or changing a comparator key while it is inside a multiset. Moving a
`unique_ptr<Finvoice3>` does not move/copy the `Finvoice3` object itself.

Destructor counts exercise supported ownership paths but are not a substitute
for separate AddressSanitizer/UndefinedBehaviorSanitizer runs.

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
