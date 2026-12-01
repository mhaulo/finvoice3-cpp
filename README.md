# libfinvoice3-cpp

C++ library for generating Finvoice 3.0 invoices.

## Introduction

This library provides tools for generating electronic invoices in the Finvoice 3.0 standard. The output is XML data.

Finvoice is a fairly large standard. Currently the focus of this library is on features needed for typical B2B invoices between two Finnish companies and service (or consulting) products.

## Requirements

- C++ compiler supporting C++17
- CMake 3.20 or newer and a supported build tool (for example, Make or Ninja)
- pkg-config and the libxml++ development package providing `libxml++-2.6`
- Catch2 v2 or v3 when building tests (enabled by default)
- (optional) Python 3.8+ for build-matrix automation and its unit tests
- (optional) a CMake-capable IDE, such as Qt Creator; Qt itself is not required


## Project structure

```text
finvoice3-cpp/
│
├── lib/ # library source
│ ├── (source files)
│ └── CMakeLists.txt
│
├── test/ # test application
│ ├── main.cpp
│ ├── (other test files)
│ └── CMakeLists.txt
│
├── config/ # CMake package and sanitizer support
└── CMakeLists.txt
```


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

From the source directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
```

Use `-DCMAKE_BUILD_TYPE=Debug` for a debug build. For multi-configuration
generators, select the build configuration with `cmake --build build --config Release`.
The static library is built under `build/lib/` (with a configuration subdirectory
where required by the generator).

To build only the library, without requiring Catch2:

```sh
cmake -S . -B build/library -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/library --parallel 2
```

For an IDE build, open the root `CMakeLists.txt` in Qt Creator or another
CMake-capable IDE and select the compiler/build configuration.

### Building and running tests

The tests support Catch2 v2 (header-only) and v3 (compiled library). CMake first
looks for a Catch2 CMake package and falls back to its `catch2` pkg-config package.
For a custom CMake-package installation, add `-DCMAKE_PREFIX_PATH=/path/to/catch2`
when configuring. `-DFINVOICE_CATCH2_DISCOVERY=CONFIG` or `PKGCONFIG` explicitly
selects the discovery method; the default is `AUTO`.

```sh
ctest --test-dir build --output-on-failure
# Or run the Catch suite directly (single-configuration layout):
./build/test/finvoice3_tests
```

CTest registers the complete Catch suite as `finvoice3.tests` and, when Python
is available, the matrix-runner unit tests as `finvoice3.matrix_runner`. The tests
provide their own main function; Catch2's supplied main is not linked. Existing
library/test failures remain visible and are not treated as expected successes.

See [test/README.md](test/README.md) for suite filters, fixture contracts and
schema-path configuration. Tests use `lib/Finvoice3.0.xsd`, independently of
their working directory.

## Using the library in another project

With the library source included as a subdirectory:

```cmake
add_subdirectory(/path/to/finvoice3-cpp finvoice3-build)
target_link_libraries(my_application PRIVATE finvoice3::finvoice3)
```

Alternatively, install the library, headers, schema and CMake package:

```sh
cmake --install build/library --prefix /path/to/install
```

Consumers can then configure with that prefix in `CMAKE_PREFIX_PATH` and use:

```cmake
find_package(finvoice3 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE finvoice3::finvoice3)
```

The target carries the C++17 requirement, public include directory and libxml++
dependencies. The installed package also exposes `finvoice3_SCHEMA_PATH`.


## Contributing

1. Fork it!
2. Create your feature branch: `git checkout -b my-new-feature`
3. Commit your changes: `git commit -am 'Add some feature'`
4. Push to the branch: `git push origin my-new-feature`
5. Submit a pull request

## License

This library is licensed under LGPL 2.1; see COPYING for more information.
