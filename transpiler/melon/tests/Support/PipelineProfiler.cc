#include <catch2/catch_test_macros.hpp>

#include <sstream>
#include <thread>

#include <Melon/Support/PipelineProfiler.hpp>

namespace
{

auto reset_profiler() -> void
{
  auto& profiler = Melon::PipelineProfiler::instance();
  profiler.disable();
  profiler.reset();
}

} // namespace

TEST_CASE("PipelineProfiler records stages only when enabled")
{
  reset_profiler();

  auto& profiler = Melon::PipelineProfiler::instance();

  {
    auto stage = profiler.scope("ignored");
    std::this_thread::sleep_for(std::chrono::microseconds(50));
  }

  REQUIRE(profiler.stages().empty());

  profiler.enable();

  {
    auto stage = profiler.scope("measured");
    std::this_thread::sleep_for(std::chrono::microseconds(50));
  }

  REQUIRE(profiler.stages().size() == 1);
  REQUIRE(profiler.stages()[0].name == "measured");
  REQUIRE(profiler.stages()[0].duration.count() > 0);

  reset_profiler();
}

TEST_CASE("PipelineProfiler captures multiple stages in declaration order")
{
  reset_profiler();

  auto& profiler = Melon::PipelineProfiler::instance();
  profiler.enable();

  {
    auto stage = profiler.scope("first");
    std::this_thread::sleep_for(std::chrono::microseconds(10));
  }

  {
    auto stage = profiler.scope("second");
    std::this_thread::sleep_for(std::chrono::microseconds(10));
  }

  {
    auto stage = profiler.scope("third");
    std::this_thread::sleep_for(std::chrono::microseconds(10));
  }

  const auto& stages = profiler.stages();
  REQUIRE(stages.size() == 3);
  REQUIRE(stages[0].name == "first");
  REQUIRE(stages[1].name == "second");
  REQUIRE(stages[2].name == "third");

  reset_profiler();
}

TEST_CASE("PipelineProfiler reset clears recorded stages")
{
  reset_profiler();

  auto& profiler = Melon::PipelineProfiler::instance();
  profiler.enable();

  {
    auto stage = profiler.scope("a");
  }
  {
    auto stage = profiler.scope("b");
  }

  REQUIRE(profiler.stages().size() == 2);

  profiler.reset();

  REQUIRE(profiler.stages().empty());

  reset_profiler();
}

TEST_CASE("PipelineProfiler::report emits stage names and a total row")
{
  reset_profiler();

  auto& profiler = Melon::PipelineProfiler::instance();
  profiler.enable();

  {
    auto stage = profiler.scope("alpha");
  }
  {
    auto stage = profiler.scope("beta");
  }

  std::stringstream output;
  profiler.report(output, /*colorize=*/false);

  const auto rendered = output.str();

  REQUIRE(rendered.find("Pipeline Profile") != std::string::npos);
  REQUIRE(rendered.find("alpha") != std::string::npos);
  REQUIRE(rendered.find("beta") != std::string::npos);
  REQUIRE(rendered.find("Total") != std::string::npos);

  reset_profiler();
}

TEST_CASE("PipelineProfiler reports zero stages when nothing ran")
{
  reset_profiler();

  std::stringstream output;
  Melon::PipelineProfiler::instance().report(output, false);

  REQUIRE(output.str().empty());
}

TEST_CASE("PipelineProfiler::current_rss_bytes returns a positive value on linux")
{
#if defined(__linux__)
  REQUIRE(Melon::PipelineProfiler::current_rss_bytes() > 0);
  REQUIRE(Melon::PipelineProfiler::peak_rss_bytes() > 0);
#endif
}
