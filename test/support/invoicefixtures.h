#ifndef FINVOICE_TEST_INVOICEFIXTURES_H
#define FINVOICE_TEST_INVOICEFIXTURES_H

#include <finvoice3/finvoice3.h>

#include <memory>
#include <string>

namespace TestSupport {

// Throw with context rather than dereferencing a missing fixture placeholder.
Tag& requireSubtag(Tag &parent, const std::string &name, bool recursive = false);

// Each call returns a fresh, unbuilt invoice owned exclusively by the caller.
std::unique_ptr<Finvoice3> minimalInvoice();
std::unique_ptr<Finvoice3> finnishB2bInvoice();
// Minimal fixture using only the SubInvoiceRow alternative, not mixed row fields.
std::unique_ptr<Finvoice3> subrowInvoice();

} // namespace TestSupport

#endif // FINVOICE_TEST_INVOICEFIXTURES_H
