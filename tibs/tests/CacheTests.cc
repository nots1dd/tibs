#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

#include <Tibs/Package/Cache.hpp>
#include <Tibs/Package/CacheManager.hpp>

using Tibs::Package::Cache;
using Tibs::Package::CacheManager;

namespace fs = std::filesystem;

TEST_CASE("human_size formats binary units", "[cache]")
{
  CHECK(CacheManager::human_size(0) == "0 B");
  CHECK(CacheManager::human_size(1024) == "1.0 KiB");
  CHECK(CacheManager::human_size(1536) == "1.5 KiB");
  CHECK(CacheManager::human_size(5ULL * 1024 * 1024) == "5.0 MiB");
}

TEST_CASE("cache records, lists, finds, prefers and removes a package", "[cache]")
{
  const auto home =
    fs::temp_directory_path() / ("tibs_cache_test_" + std::to_string(::getpid()));
  fs::remove_all(home);
  ::setenv("TIBS_HOME", home.c_str(), 1);

  // Fake a cached checkout that looks like a buildable CMake project.
  const auto checkout = Cache::git_checkout_path("https://example.com/foo.git", "deadbeef");
  fs::create_directories(checkout);
  std::ofstream(checkout / "CMakeLists.txt") << "project(foo)\n";
  std::ofstream(checkout / "data.bin") << std::string(2048, 'x');

  // Two projects reference the same checkout; usage should dedup to two consumers.
  CacheManager::record("foo", "https://example.com/foo.git", "v1", "deadbeef", checkout, "/proj/a");
  CacheManager::record("foo", "https://example.com/foo.git", "v1", "deadbeef", checkout, "/proj/b");
  CacheManager::record("foo", "https://example.com/foo.git", "v1", "deadbeef", checkout, "/proj/a");

  auto entries = CacheManager::entries();
  REQUIRE(entries.size() == 1);
  CHECK(entries[0].name == "foo");
  CHECK(entries[0].commit == "deadbeef");
  CHECK(entries[0].on_disk);
  CHECK(entries[0].is_cmake_project);
  CHECK(entries[0].size >= 2048);
  CHECK(entries[0].consumers.size() == 2);

  // prefer-.tibs lookup: an on-disk CMake project is found by name.
  const auto found = CacheManager::find_by_name("foo");
  REQUIRE(found.has_value());
  CHECK(found->commit == "deadbeef");
  CHECK(found->is_cmake_project);
  CHECK_FALSE(CacheManager::find_by_name("missing").has_value());

  // non-destructive lookup by name and by commit prefix.
  REQUIRE(CacheManager::find("foo").has_value());
  REQUIRE(CacheManager::find("deadbe").has_value());
  CHECK_FALSE(CacheManager::find("missing").has_value());

  const auto removed = CacheManager::remove("foo");
  REQUIRE(removed.has_value());
  CHECK(removed->name == "foo");
  CHECK(removed->freed >= 2048);
  CHECK_FALSE(fs::exists(checkout));
  CHECK(CacheManager::entries().empty());

  fs::remove_all(home);
  ::unsetenv("TIBS_HOME");
}

TEST_CASE("an on-disk checkout with no index entry is surfaced as an orphan", "[cache]")
{
  const auto home =
    fs::temp_directory_path() / ("tibs_cache_orphan_" + std::to_string(::getpid()));
  fs::remove_all(home);
  ::setenv("TIBS_HOME", home.c_str(), 1);

  const auto checkout = Cache::git_checkout_path("https://example.com/bar.git", "cafef00d");
  fs::create_directories(checkout);
  std::ofstream(checkout / "README") << "orphan";

  const auto entries = CacheManager::entries();
  REQUIRE(entries.size() == 1);
  CHECK(entries[0].commit == "cafef00d");
  CHECK(entries[0].on_disk);
  CHECK(entries[0].consumers.empty()); // never recorded, so no known usage

  fs::remove_all(home);
  ::unsetenv("TIBS_HOME");
}
