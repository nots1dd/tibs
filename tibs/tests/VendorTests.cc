#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

#include <Tibs/Package/Vendor.hpp>

using Tibs::Package::ResolvedDependency;
using Tibs::Package::SourceKind;
using Tibs::Package::Vendor;

namespace fs = std::filesystem;

namespace
{

auto test_root(const char* case_name) -> fs::path
{
  const auto root = fs::temp_directory_path() /
                    (std::string("tibs_vendor_") + case_name + "_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root);

  return root;
}

auto source_dep(const std::string& name, const fs::path& source) -> ResolvedDependency
{
  ResolvedDependency dep;
  dep.name        = name;
  dep.kind        = SourceKind::Path;
  dep.source_path = source;

  return dep;
}

} // namespace

TEST_CASE("vendoring copies a source dep and strips VCS metadata", "[vendor]")
{
  const auto root   = test_root("copy");
  const auto source = root / "external" / "liba";

  fs::create_directories(source / ".git");
  std::ofstream(source / "lib.hpp") << "// lib\n";
  std::ofstream(source / ".git" / "HEAD") << "ref: refs/heads/main\n";

  CHECK(Vendor::materialize(root, {source_dep("liba", source)}) == 1);
  CHECK(fs::exists(root / "deps" / "liba" / "lib.hpp"));
  CHECK_FALSE(fs::exists(root / "deps" / "liba" / ".git"));

  fs::remove_all(root);
}

TEST_CASE("re-vendoring an already-vendored dep keeps the snapshot intact", "[vendor]")
{
  const auto root     = test_root("idempotent");
  const auto vendored = root / "deps" / "liba";

  fs::create_directories(vendored);
  std::ofstream(vendored / "lib.hpp") << "// lib\n";

  //
  // The resolver prefers the vendored copy, so a second `tibs vendor` resolves
  // source_path to the destination itself; the materialise step must detect the
  // self-copy instead of deleting the tree it is about to copy.
  //
  CHECK(Vendor::materialize(root, {source_dep("liba", vendored)}) == 0);
  CHECK(fs::exists(vendored / "lib.hpp"));

  fs::remove_all(root);
}
