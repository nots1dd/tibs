#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include <Melon/Support/Glob.hpp>

namespace
{

namespace fs = std::filesystem;

//
// fixture: create a small directory tree under a tmp root for each test.
// Catch2 sections share the fixture; we just want fresh disk state per test.
//

class GlobFixture
{
public:
  GlobFixture()
  {
    root = fs::temp_directory_path() / fs::path("melon-glob-test-XXXXXX");

    fs::remove_all(root);

    fs::create_directories(root / "src");
    fs::create_directories(root / "src" / "lex");
    fs::create_directories(root / "src" / "lex" / "deep");
    fs::create_directories(root / "src" / "sema");
    fs::create_directories(root / "include");

    touch(root / "src" / "main.cc");
    touch(root / "src" / "extra.cpp");
    touch(root / "src" / "lex" / "lexer.cc");
    touch(root / "src" / "lex" / "tokens.cc");
    touch(root / "src" / "lex" / "deep" / "buried.cc");
    touch(root / "src" / "sema" / "sema.cc");
    touch(root / "include" / "header.h");
  }

  ~GlobFixture() { fs::remove_all(root); }

  GlobFixture(const GlobFixture&)                    = delete;
  GlobFixture(GlobFixture&&)                         = delete;
  auto operator=(const GlobFixture&) -> GlobFixture& = delete;
  auto operator=(GlobFixture&&) -> GlobFixture&      = delete;

  fs::path root;

private:
  static auto touch(const fs::path& p) -> void { std::ofstream{p}; }
};

} // namespace

TEST_CASE("is_glob_pattern recognises wildcards")
{
  REQUIRE(Melon::is_glob_pattern("src/*.cc"));
  REQUIRE(Melon::is_glob_pattern("**/foo.cc"));
  REQUIRE(Melon::is_glob_pattern("foo?.cc"));
  REQUIRE(Melon::is_glob_pattern("a[bc]d"));

  REQUIRE_FALSE(Melon::is_glob_pattern("src/main.cc"));
  REQUIRE_FALSE(Melon::is_glob_pattern(""));
  REQUIRE_FALSE(Melon::is_glob_pattern("/absolute/path.h"));
}

TEST_CASE_METHOD(GlobFixture, "expand_glob with single-segment * matches one level only")
{
  const auto matches = Melon::expand_glob(root / "src" / "*.cc");

  REQUIRE(matches.size() == 1);
  REQUIRE(matches[0] == root / "src" / "main.cc");
}

TEST_CASE_METHOD(GlobFixture, "expand_glob with * does not cross directory boundaries")
{
  //
  // pattern src/*.cc must NOT pick up src/lex/lexer.cc or src/sema/sema.cc.
  //

  const auto matches = Melon::expand_glob(root / "src" / "*.cc");

  for (const auto& match : matches)
  {
    REQUIRE(match.parent_path() == root / "src");
  }
}

TEST_CASE_METHOD(GlobFixture, "expand_glob with ** recurses across subdirectories")
{
  const auto matches = Melon::expand_glob(root / "src" / "**" / "*.cc");

  //
  // expected: main.cc, lexer.cc, tokens.cc, buried.cc, sema.cc.
  // extra.cpp does not match (.cpp ≠ .cc).
  //

  REQUIRE(matches.size() == 5);

  REQUIRE(std::any_of(matches.begin(), matches.end(),
                      [&](const auto& p) { return p.filename() == "main.cc"; }));

  REQUIRE(std::any_of(matches.begin(), matches.end(),
                      [&](const auto& p) { return p.filename() == "buried.cc"; }));

  REQUIRE(std::none_of(matches.begin(), matches.end(),
                       [&](const auto& p) { return p.filename() == "extra.cpp"; }));
}

TEST_CASE_METHOD(GlobFixture, "expand_glob returns sorted results")
{
  const auto matches = Melon::expand_glob(root / "src" / "**" / "*.cc");

  for (std::size_t i = 1; i < matches.size(); ++i)
  {
    REQUIRE(matches[i - 1] < matches[i]);
  }
}

TEST_CASE_METHOD(GlobFixture, "expand_glob on a non-matching pattern returns empty")
{
  const auto matches = Melon::expand_glob(root / "src" / "*.xyz");

  REQUIRE(matches.empty());
}

TEST_CASE_METHOD(GlobFixture, "expand_glob on a missing base directory returns empty")
{
  const auto matches = Melon::expand_glob(root / "absent" / "*.cc");

  REQUIRE(matches.empty());
}

TEST_CASE("expand_glob on a non-pattern path returns the path unchanged")
{
  const fs::path literal = "/some/real/path.cc";

  const auto matches = Melon::expand_glob(literal);

  REQUIRE(matches.size() == 1);
  REQUIRE(matches[0] == literal);
}

TEST_CASE_METHOD(GlobFixture, "expand_glob respects single-char ? wildcard")
{
  //
  // create two siblings that differ only in one position.
  //

  std::ofstream{root / "src" / "a1.txt"};
  std::ofstream{root / "src" / "a2.txt"};
  std::ofstream{root / "src" / "abc.txt"};

  const auto matches = Melon::expand_glob(root / "src" / "a?.txt");

  REQUIRE(matches.size() == 2);
}

TEST_CASE_METHOD(GlobFixture, "expand_glob with literal directory + wildcard tail still works")
{
  //
  // ensures split_at_first_glob correctly stops at the first segment with
  // a wildcard rather than at the first segment with any non-alphanumeric.
  //

  const auto matches = Melon::expand_glob(root / "src" / "lex" / "*.cc");

  REQUIRE(matches.size() == 2);

  for (const auto& match : matches)
  {
    REQUIRE(match.parent_path() == root / "src" / "lex");
  }
}
