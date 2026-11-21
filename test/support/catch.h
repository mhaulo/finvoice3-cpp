#ifndef FINVOICE_TEST_CATCH_H
#define FINVOICE_TEST_CATCH_H

#if __has_include(<catch2/catch_test_macros.hpp>)
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_tostring.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <glibmm/ustring.h>

// Glib::ustring's ostream operator converts UTF-8 to the current C locale.
// Reporters that render successful assertions (notably Catch2 v2 JUnit) must
// not turn a passing Unicode comparison into a locale-conversion exception.
namespace Catch {

template<>
struct StringMaker<Glib::ustring> {
    static std::string convert(const Glib::ustring &value)
    {
        return StringMaker<std::string>::convert(value.raw());
    }
};

} // namespace Catch

#endif // FINVOICE_TEST_CATCH_H
