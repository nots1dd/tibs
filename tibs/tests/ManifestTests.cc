#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

#include <Tibs/Project/Manifest.hpp>

using Tibs::Package::SourceKind;
using Tibs::Project::Manifest;

namespace
{

auto temp_manifest_path() -> std::filesystem::path
{
  return std::filesystem::temp_directory_path() / "tibs_manifest_test.toml";
}

} // namespace

TEST_CASE("scaffolded manifest carries sensible defaults", "[manifest]")
{
  const auto manifest = Manifest::scaffold("demo");

  CHECK(manifest.project.name == "demo");
  CHECK(manifest.project.version == "0.1.0");
  CHECK(manifest.project.language == "cpp");
  CHECK(manifest.project.cpp_standard == 20);
  CHECK(manifest.project.build_file == "build.melon");
  CHECK(manifest.dependencies.empty());
}

TEST_CASE("manifest round-trips through TOML", "[manifest]")
{
  auto original = Manifest::scaffold("roundtrip");

  Tibs::Package::DependencySpec git;
  git.name        = "fmt";
  git.kind        = SourceKind::Git;
  git.git_url     = "https://github.com/fmtlib/fmt";
  git.git_tag     = "10.2.1";
  git.link_target = "fmt::fmt";
  original.dependencies.push_back(git);

  Tibs::Package::DependencySpec sys;
  sys.name = "OpenSSL";
  sys.kind = SourceKind::System;
  original.dependencies.push_back(sys);

  Tibs::Package::DependencySpec local;
  local.name = "mylib";
  local.kind = SourceKind::Path;
  local.path = "../mylib";
  original.dependencies.push_back(local);

  const auto path = temp_manifest_path();
  original.save(path);

  const auto reloaded = Manifest::load(path);

  REQUIRE(reloaded.dependencies.size() == original.dependencies.size());

  // Serialising the reloaded manifest must reproduce the same TOML.
  CHECK(reloaded.to_toml() == original.to_toml());

  std::filesystem::remove(path);
}

TEST_CASE("a dependency with multiple sources is rejected", "[manifest]")
{
  const auto path = std::filesystem::temp_directory_path() / "tibs_bad_manifest.toml";

  {
    std::ofstream stream(path);
    stream << "[project]\nname = \"bad\"\n\n[dependencies]\n"
              "x = { git = \"u\", path = \"p\" }\n";
  }

  CHECK_THROWS(Manifest::load(path));

  std::filesystem::remove(path);
}

TEST_CASE("a git dependency with both tag and branch is rejected", "[manifest]")
{
  const auto path = std::filesystem::temp_directory_path() / "tibs_ambiguous_manifest.toml";

  {
    std::ofstream stream(path);
    stream << "[project]\nname = \"ambiguous\"\n\n[dependencies]\n"
              "x = { git = \"u\", tag = \"v1\", branch = \"main\" }\n";
  }

  CHECK_THROWS(Manifest::load(path));

  std::filesystem::remove(path);
}
