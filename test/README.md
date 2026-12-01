# Tests

The test application uses Catch2 v2 or v3 and the authoritative schema at
`lib/Finvoice3.0.xsd`. The existing `test/Finvoice3.0.xsd` copy is not used by
these tests.

## Building and running

From the source root (or substitute an absolute source path for `.`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

CMake 3.20+, C++17, pkg-config and the project's libxml++ development dependency
are required. Qt is not required. Use `-DBUILD_TESTING=OFF` for a library-only
build, which does not look for Catch2 or Python.

Catch2 v2/v3 is found through its CMake package, with pkg-config as an automatic
fallback. To select a custom installed CMake package:

```sh
cmake -S . -B build/v3 -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=/path/to/catch2
```

Use a separate build directory for each Catch2 installation/version. Set
`FINVOICE_CATCH2_DISCOVERY` to `CONFIG` or `PKGCONFIG` to explicitly select a
discovery method; its default is `AUTO`. pkg-config paths can be selected with
`PKG_CONFIG_PATH`. Catch2 must provide an installed CMake or pkg-config package.
The custom runner in `main.cpp` provides the only main; Catch2's supplied main
is not linked.

CMake generates `test_config.h` in the test build directory with the absolute
source path to the schema. The executable can run from any working directory,
but the source schema must remain available. Re-run CMake if the source tree
moves. No test writes an invoice or other output file into the working directory.

CTest registers the complete Catch suite once as `finvoice3.tests`, identically
for both Catch versions and dependency-discovery methods. When Python is
available, it also registers the infrastructure unit tests as
`finvoice3.matrix_runner`. Use `ctest --test-dir build -R matrix_runner` to run
only those unit tests. Known library/test failures remain normal failures.

The direct executable is `build/test/finvoice3_tests` for single-configuration
generators; multi-configuration generators add their usual configuration
subdirectory. `test-executable-<Configuration>.txt` in the build root records the
actual target path for automation. An empty build type produces
`test-executable-.txt`; explicit Debug/Release builds are recommended.

Useful filters, supported by both Catch2 versions:

```sh
./build/test/finvoice3_tests '[foundation]'
./build/test/finvoice3_tests '[unit]'
./build/test/finvoice3_tests '[schema]'
./build/test/finvoice3_tests '[serialization]'
./build/test/finvoice3_tests '[regression]'
./build/test/finvoice3_tests '[boundaries]'
./build/test/finvoice3_tests '[raw-api]'
./build/test/finvoice3_tests '[lifecycle]'
./build/test/finvoice3_tests '[ownership]'
./build/test/finvoice3_tests '[characterization]'
./build/test/finvoice3_tests '[test-support]'
./build/test/finvoice3_tests '[reporting]'
./build/test/finvoice3_tests '~[regression]'
```

Expected validation failures are checked explicitly. The test helper captures
the boolean validation wrapper's stdout diagnostic and restores the stream, so
successful negative tests do not print misleading error messages. Actual failing
assertions still report their diagnostics through Catch2.

## Sanitizer builds

Sanitizers are opt-in; ordinary builds are unchanged. The shared
`config/Sanitizers.cmake` instruments **both** the static library and test executable
with AddressSanitizer and UndefinedBehaviorSanitizer, disables sanitizer recovery
and preserves frame pointers. GCC or Clang is required. From the source root,
using a separate build tree:

```sh
cmake -S . -B build/sanitize -DCMAKE_BUILD_TYPE=Debug -DFINVOICE_ENABLE_SANITIZERS=ON
cmake --build build/sanitize --parallel 2
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ./build/sanitize/test/finvoice3_tests '~[regression]'
```

The explicit filter above selects non-regression tests, not a guaranteed passing
subset: known failures may also exist outside `[regression]`. Omit the filter to
exercise the full suite. To use an explicit filter through CTest, configure with
`-DFINVOICE_TEST_FILTER='~[regression]'`; the default is empty (all Catch tests).
Failing assertions still produce a nonzero exit. No leak
or sanitizer suppressions are shipped. Third-party dependency libraries may not
themselves be instrumented. Leak-check availability depends on the runtime/OS;
Linux GCC is the validation environment for this project setup.

## Repeatable compiler/Catch2 matrix

The optional `run_matrix.py` runner requires Python 3.8+, CMake, a CMake build
tool and a POSIX host for compiler selection. It needs no additional Python
packages and does not install compilers or
dependencies. With no compiler options it selects installed `g++`/`clang++`
executables; explicitly requesting a missing compiler is an error, not a passed
or silently skipped configuration. With no Catch2 options it uses automatic
CMake-package/pkg-config discovery.

For example, from the source root:

```sh
python3 test/run_matrix.py --build-root /tmp/opencode --cmake cmake --compiler g++ --catch2-prefix v2=/opt/catch2-v2 --catch2-prefix v3=/opt/catch2-v3 --sanitize
```

Repeat `--compiler clang++` to include Clang when installed. Each compiler/Catch2
combination gets separate debug and release builds; `--sanitize` adds a debug
ASan/UBSan build. Prefix rows set `FINVOICE_CATCH2_PREFIX`, which searches only
that installation for Catch2's CMake package and errors rather than falling back
to a different system installation. Repeat `--catch2-pkgconfig LABEL=/path/to/pkgconfig` to test a
specific pkg-config discovery path instead of a prefix. Labels must be unique.
`--jobs` controls `cmake --build --parallel` (default 2); `--generator` optionally
selects a CMake generator, otherwise CMake's default is used.

Every invocation creates a fresh directory below `--build-root`; it never reuses,
cleans or deletes existing builds. Each row configures the complete CMake project
with the chosen compiler, mode, dependency discovery and instrumentation, then
builds both targets in that tree. The generated executable manifest avoids
assuming a build generator's output layout. Each test process
runs away from the source/executable directory, in randomized order with a
recorded seed (`--seed`, default 12345).

Artifacts include configure/build logs, compiler/CMake version logs, per-row
JUnit XML, test-process logs and `summary.json`. A row fails on a configure/build
error, nonzero test exit, missing/malformed report, zero executed tests or reported
test failures/errors. Failed rows remain failed in the summary and make the
runner return nonzero; there is no whitelist for the known schema failures.
The runner continues through independent rows to collect their results. It
executes the Catch target directly for version-compatible JUnit reporting;
CTest remains available for the normal project testing workflow.

By default **all tests run**, including the currently failing `[regression]`
tests, so the current full matrix is expected to report failures. To explicitly
select only the non-regression suites, append:

```sh
--test-filter '~[regression]'
```

The selected filter is recorded in the summary and configured for CTest too.
Non-regression tests may also have known failures; the filter is not a guarantee
of success. A filtered green matrix must not be presented as a passing full
suite. Sanitizer rows additionally enforce leak
detection and halt-on-error settings; custom runtime options are preserved, but
these mandatory settings are appended last. No automatic retries are performed.

The runner is CI-provider-independent. A CI job can invoke the same command,
honor its exit status, and publish the run directory's logs/JUnit/JSON artifacts.
Non-POSIX compiler selection is not covered by this automation; Windows
validation remains deferred.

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
