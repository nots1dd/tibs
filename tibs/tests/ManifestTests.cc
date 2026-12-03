#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

#include <unistd.h>

#include <Tibs/Project/Manifest.hpp>
#include <Tibs/Project/MelonDriver.hpp>

using Tibs::Package::SourceKind;
using Tibs::Project::Manifest;
using Tibs::Project::MelonDriver;
using Tibs::Project::TranspileDefaults;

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

TEST_CASE("manifest cpp_standard fills targets that don't declare cpp_std", "[melondriver]")
{
  const auto dir = std::filesystem::temp_directory_path() /
                   ("tibs_melondriver_" + std::to_string(::getpid()));
  std::filesystem::create_directories(dir);

  const auto base = dir / "build.melon";

  {
    std::ofstream stream(base);
    stream << "project \"demo\" {\n  executable \"demo\" {\n"
              "    sources [\"main.cpp\"]\n  }\n}\n";
  }

  // The pipeline validates that sources exist (G003).
  std::ofstream(dir / "main.cpp") << "int main() {}\n";

  // Without a cpp_std declaration, the manifest default lands on the target.
  CHECK(MelonDriver::transpile_cmake(base, {.cpp_standard = 23}).find("CXX_STANDARD 23") !=
        std::string::npos);

  // No default means no standard is emitted at all.
  CHECK(MelonDriver::transpile_cmake(base).find("CXX_STANDARD") == std::string::npos);

  std::filesystem::remove_all(dir);
}

TEST_CASE("an explicit cpp_std in build.melon wins over the manifest default", "[melondriver]")
{
  const auto dir = std::filesystem::temp_directory_path() /
                   ("tibs_melondriver_override_" + std::to_string(::getpid()));
  std::filesystem::create_directories(dir);

  const auto base = dir / "build.melon";

  {
    std::ofstream stream(base);
    stream << "project \"demo\" {\n  cpp_std 20\n\n  executable \"demo\" {\n"
              "    sources [\"main.cpp\"]\n  }\n}\n";
  }

  std::ofstream(dir / "main.cpp") << "int main() {}\n";

  CHECK(MelonDriver::transpile_cmake(base, {.cpp_standard = 23}).find("CXX_STANDARD 20") !=
        std::string::npos);
  CHECK(MelonDriver::transpile_cmake(base, {.cpp_standard = 23}).find("CXX_STANDARD 23") ==
        std::string::npos);

  std::filesystem::remove_all(dir);
}
