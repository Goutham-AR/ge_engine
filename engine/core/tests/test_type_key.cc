#include <doctest/doctest.h>

#include "gengine/core/type_key.hh"

using namespace ge;

namespace type_key_test {
    struct Shared {};
    struct Other {};
}  // namespace type_key_test

namespace {
    struct FileLocal {};
}  // namespace

TEST_CASE("a type has one key and different types have different keys") {
    CHECK(type_key<type_key_test::Shared>() == type_key<type_key_test::Shared>());
    CHECK_FALSE(type_key<type_key_test::Shared>() == type_key<type_key_test::Other>());
}

TEST_CASE("the same type compiled into two libraries has equal keys") {
    // Each library has its own copy of the tag, so only the name can match.
    const TypeKey& here = type_key<type_key_test::Shared>();
    const char tag_in_another_library = 0;
    CHECK(TypeKey{here.name, &tag_in_another_library} == here);
}

TEST_CASE("types that two files may both define are never matched by name") {
    struct FunctionLocal {};
    const char other_tag = 0;
    const TypeKey& file_local = type_key<FileLocal>();
    const TypeKey& function_local = type_key<FunctionLocal>();
    CHECK(file_local == type_key<FileLocal>());
    CHECK(function_local == type_key<FunctionLocal>());
    CHECK_FALSE(TypeKey{file_local.name, &other_tag} == file_local);
    CHECK_FALSE(TypeKey{function_local.name, &other_tag} == function_local);
}
