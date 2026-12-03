#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

#include <Tibs/Error.hpp>
#include <Tibs/Package/Resolver.hpp>

using Tibs::TibsError;
using Tibs::Package::DependencySpec;
using Tibs::Package::Resolver;
using Tibs::Package::SourceKind;

namespace fs = std::filesystem;

namespace
{

auto test_root(const char* case_name) -> fs::path
{
  const auto root = fs::temp_directory_path() /
                    (std::string("tibs_resolver_") + case_name + "_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root);

  return root;
}

auto make_dir(const fs::path& dir, const std::string& manifest = "") -> void
{
  fs::create_directories(dir);

  if (!manifest.empty())
  {
    std::ofstream(dir / "tibs.toml") << manifest;
  }
}

auto path_spec(const std::string& name, const std::string& path) -> DependencySpec
{
  DependencySpec spec;
  spec.name = name;
  spec.kind = SourceKind::Path;
  spec.path = path;

  return spec;
}

} // namespace

TEST_CASE("path deps resolve in dependency order through transitive manifests", "[resolver]")
{
  const auto root = test_root("order");
  make_dir(root / "liba", "[dependencies]\nlibb = { path = \"../libb\" }\n");
  make_dir(root / "libb");

  const auto resolved = Resolver::resolve({path_spec("liba", "liba")}, root);

  REQUIRE(resolved.size() == 2);
  CHECK(resolved[0].name == "libb"); // a dependency precedes its dependent
  CHECK(resolved[1].name == "liba");

  fs::remove_all(root);
}

TEST_CASE("an identical spec reached twice via a diamond resolves once", "[resolver]")
{
  const auto root = test_root("diamond");
  make_dir(root / "libb");
  make_dir(root / "libc", "[dependencies]\nlibb = { path = \"../libb\" }\n");
  make_dir(root / "libd", "[dependencies]\nlibb = { path = \"../libb\" }\n");

  const auto resolved =
    Resolver::resolve({path_spec("libc", "libc"), path_spec("libd", "libd")}, root);

  REQUIRE(resolved.size() == 3);
  CHECK(resolved[0].name == "libb"); // deduplicated, and emitted first
  CHECK(resolved[1].name == "libc");
  CHECK(resolved[2].name == "libd");

  fs::remove_all(root);
}

TEST_CASE("conflicting pins for the same name are rejected", "[resolver]")
{
  const auto root = test_root("conflict");
  make_dir(root / "one");
  make_dir(root / "two");

  CHECK_THROWS_AS(Resolver::resolve({path_spec("x", "one"), path_spec("x", "two")}, root),
                  TibsError);

  fs::remove_all(root);
}

TEST_CASE("a dependency cycle through transitive manifests is reported", "[resolver]")
{
  const auto root = test_root("cycle");
  make_dir(root / "liba", "[dependencies]\nlibb = { path = \"../libb\" }\n");
  make_dir(root / "libb", "[dependencies]\nliba = { path = \"../liba\" }\n");

  CHECK_THROWS_AS(Resolver::resolve({path_spec("liba", "liba")}, root), TibsError);

  fs::remove_all(root);
}

TEST_CASE("a missing path dependency is an error", "[resolver]")
{
  const auto root = test_root("missing");

  CHECK_THROWS_AS(Resolver::resolve({path_spec("ghost", "ghost")}, root), TibsError);

  fs::remove_all(root);
}
