#ifndef FINVOICE_TEST_INVOICEFIXTURES_H
#define FINVOICE_TEST_INVOICEFIXTURES_H

#include "finvoice3.h"

#include <memory>
#include <string>

namespace TestSupport {

// Throw with context rather than dereferencing a missing fixture placeholder.
Tag& requireSubtag(Tag &parent, const std::string &name, bool recursive = false);

// Each call returns a fresh, unbuilt invoice owned exclusively by the caller.
std::unique_ptr<Finvoice3> minimalInvoice();
std::unique_ptr<Finvoice3> finnishB2bInvoice();

} // namespace TestSupport

#endif // FINVOICE_TEST_INVOICEFIXTURES_H
