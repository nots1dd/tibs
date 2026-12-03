#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

#include <Tibs/Package/DependencyPrelude.hpp>
#include <Tibs/Package/Lockfile.hpp>
#include <Tibs/Package/ResolvedDependency.hpp>

using Tibs::Package::DependencyPrelude;
using Tibs::Package::Lockfile;
using Tibs::Package::ResolvedDependency;
using Tibs::Package::SourceKind;

namespace
{

auto sample_resolution() -> std::vector<ResolvedDependency>
{
  ResolvedDependency fmt;
  fmt.name             = "fmt";
  fmt.kind             = SourceKind::Git;
  fmt.source_path      = "/cache/fmt/abc";
  fmt.is_cmake_project = true;
  fmt.link_target      = "fmt::fmt";
  fmt.source_url       = "https://github.com/fmtlib/fmt";
  fmt.requested_ref    = "10.2.1";
  fmt.resolved_rev     = "abc123";

  ResolvedDependency ssl;
  ssl.name = "OpenSSL";
  ssl.kind = SourceKind::System;

  return {fmt, ssl};
}

} // namespace

TEST_CASE("prelude wires source deps via add_subdirectory and system via find_package",
          "[prelude]")
{
  const auto text = DependencyPrelude::generate(sample_resolution());

  CHECK(text.find("add_subdirectory(\"/cache/fmt/abc\"") != std::string::npos);
  CHECK(text.find("find_package(OpenSSL REQUIRED)") != std::string::npos);
  // No CMake FetchContent is ever emitted for managed deps.
  CHECK(text.find("FetchContent") == std::string::npos);
}

TEST_CASE("prelude generation is deterministic", "[prelude]")
{
  const auto resolved = sample_resolution();

  CHECK(DependencyPrelude::generate(resolved) == DependencyPrelude::generate(resolved));
}

TEST_CASE("header-only git dep gets a synthesised interface target", "[prelude]")
{
  ResolvedDependency header_only;
  header_only.name             = "json";
  header_only.kind             = SourceKind::Git;
  header_only.source_path      = "/cache/json/def";
  header_only.is_cmake_project = false;
  header_only.link_target      = "nlohmann::json";

  const auto text = DependencyPrelude::generate({header_only});

  CHECK(text.find("INTERFACE") != std::string::npos);
  CHECK(text.find("ALIAS") != std::string::npos);
}

TEST_CASE("paths inside the project root are emitted relative", "[prelude]")
{
  ResolvedDependency vendored;
  vendored.name             = "fmt";
  vendored.kind             = SourceKind::Git;
  vendored.source_path      = "/proj/deps/fmt";
  vendored.is_cmake_project = true;

  const auto text = DependencyPrelude::generate({vendored}, "/proj");

  // A committed prelude stays valid on other machines.
  CHECK(text.find("add_subdirectory(\"deps/fmt\"") != std::string::npos);

  // Paths outside the root keep their absolute form.
  CHECK(DependencyPrelude::generate({vendored}, "/other").find("add_subdirectory(\"/proj/deps/fmt\"")
        != std::string::npos);
}

TEST_CASE("a conan dep found in the native cache becomes an interface target", "[prelude]")
{
  namespace fs = std::filesystem;

  // Fake a conan package folder: include/ + lib/.
  const auto folder = fs::temp_directory_path() /
                      ("tibs_conan_pkg_" + std::to_string(::getpid()));
  fs::create_directories(folder / "include");
  fs::create_directories(folder / "lib");
  std::ofstream(folder / "include" / "zlib.h") << "// zlib\n";
  std::ofstream(folder / "lib" / "libz.a") << "fake archive\n";

  ResolvedDependency dep;
  dep.name        = "zlib";
  dep.kind        = SourceKind::Conan;
  dep.source_path = folder;
  dep.link_target = "zlib"; // the resolver's default

  const auto text = DependencyPrelude::generate({dep});

  CHECK(text.find("INTERFACE") != std::string::npos);
  CHECK(text.find((folder / "include").generic_string()) != std::string::npos);
  CHECK(text.find((folder / "lib" / "libz.a").generic_string()) != std::string::npos);
  CHECK(text.find("ALIAS zlib") != std::string::npos); // default link target

  fs::remove_all(folder);
}

TEST_CASE("a vcpkg dep links only libraries matching the port name", "[prelude]")
{
  namespace fs = std::filesystem;

  // Fake a vcpkg triplet root shared by several ports.
  const auto folder = fs::temp_directory_path() /
                      ("tibs_vcpkg_pkg_" + std::to_string(::getpid()));
  fs::create_directories(folder / "include");
  fs::create_directories(folder / "lib");
  std::ofstream(folder / "lib" / "libz.a") << "zlib archive\n";
  std::ofstream(folder / "lib" / "libfoo.a") << "other port\n";

  ResolvedDependency dep;
  dep.name        = "zlib";
  dep.kind        = SourceKind::Vcpkg;
  dep.source_path = folder;

  const auto text = DependencyPrelude::generate({dep});

  CHECK(text.find((folder / "lib" / "libz.a").generic_string()) != std::string::npos);
  CHECK(text.find("libfoo.a") == std::string::npos); // another port's lib is not linked

  fs::remove_all(folder);
}

TEST_CASE("a conan dep missing from the native cache falls back to find_package", "[prelude]")
{
  ResolvedDependency dep;
  dep.name = "zlib";
  dep.kind = SourceKind::Conan;

  const auto text = DependencyPrelude::generate({dep});

  CHECK(text.find("find_package(zlib REQUIRED)") != std::string::npos);
}

TEST_CASE("lockfile is sorted by name for stable diffs", "[lockfile]")
{
  ResolvedDependency b;
  b.name = "beta";
  b.kind = SourceKind::System;

  ResolvedDependency a;
  a.name = "alpha";
  a.kind = SourceKind::System;

  const auto text = Lockfile::serialize({b, a});

  CHECK(text.find("alpha") < text.find("beta"));
}

TEST_CASE("lockfile round-trips through write and read", "[lockfile]")
{
  const auto path = std::filesystem::temp_directory_path() /
                    ("tibs_lock_roundtrip_" + std::to_string(::getpid()) + ".lock");

  Lockfile::write(path, sample_resolution());
  const auto packages = Lockfile::read(path);
  std::filesystem::remove(path);

  // Read back the pins serialize() emits, sorted by name (OpenSSL < fmt).
  REQUIRE(packages.size() == 2);

  CHECK(packages[0].name == "OpenSSL");
  CHECK(packages[0].kind == SourceKind::System);

  CHECK(packages[1].name == "fmt");
  CHECK(packages[1].kind == SourceKind::Git);
  CHECK(packages[1].source_url == "https://github.com/fmtlib/fmt");
  CHECK(packages[1].requested_ref == "10.2.1");
  CHECK(packages[1].resolved_rev == "abc123"); // the pin that lets resolve skip ls-remote
  CHECK(packages[1].link_target == "fmt::fmt");
}

TEST_CASE("reading a missing lockfile yields no pins", "[lockfile]")
{
  const auto missing = std::filesystem::temp_directory_path() / "tibs_no_such.lock";

  CHECK(Lockfile::read(missing).empty());
}

TEST_CASE("lockfile round-trips values needing TOML escapes", "[lockfile]")
{
  ResolvedDependency tricky;
  tricky.name          = "quote\"dep";
  tricky.kind          = SourceKind::Git;
  tricky.source_url    = "ssh://host/with\\backslash";
  tricky.requested_ref = "v\"1";
  tricky.resolved_rev  = "abcdef";
  tricky.link_target   = "ns::tr\"ick";

  const auto path = std::filesystem::temp_directory_path() /
                    ("tibs_lock_escape_" + std::to_string(::getpid()) + ".lock");

  Lockfile::write(path, {tricky});
  const auto packages = Lockfile::read(path);
  std::filesystem::remove(path);

  REQUIRE(packages.size() == 1);
  CHECK(packages[0].name == tricky.name);
  CHECK(packages[0].source_url == tricky.source_url);
  CHECK(packages[0].requested_ref == tricky.requested_ref);
  CHECK(packages[0].link_target == tricky.link_target);
}
