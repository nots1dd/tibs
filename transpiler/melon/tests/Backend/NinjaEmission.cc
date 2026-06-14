#include <catch2/catch_test_macros.hpp>

#include <sstream>

#include <Melon/Backend/BackendContext.hpp>
#include <Melon/Backend/BackendLoweringPass.hpp>
#include <Melon/Backend/Backends/CMakeBackend.hpp>
#include <Melon/Backend/Backends/NinjaBackend.hpp>
#include <Melon/CLI/FrontendPipeline.hpp>

namespace
{

//
// graph_source goes through FilesystemValidationPass which complains about
// missing files; the Ninja tests do not need on-disk source files so we use
// analyze_source + manually run graph lowering against the build graph.
// Instead of replicating that wiring, we simply use graph_source and tolerate
// G003/G005 warnings: the BackendGraph is still populated and the emitter
// runs on it.
//

auto render(const std::string& source) -> std::string
{
  auto result = Melon::FrontendPipeline::graph_source("ninja.melon", source);

  REQUIRE(result.build_graph.targets.size() >= 1);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;
  Melon::NinjaBackend backend;

  backend.emit(stream, backend_graph);

  return stream.str();
}

} // namespace

TEST_CASE("ninja emits standard rule preamble")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("ninja_required_version") != std::string::npos);
  REQUIRE(output.find("builddir = build") != std::string::npos);
  REQUIRE(output.find("rule cxx_compile") != std::string::npos);
  REQUIRE(output.find("rule cc_compile") != std::string::npos);
  REQUIRE(output.find("rule link_exe") != std::string::npos);
  REQUIRE(output.find("rule link_static") != std::string::npos);
  REQUIRE(output.find("rule link_shared") != std::string::npos);
  REQUIRE(output.find("deps = gcc") != std::string::npos);
}

TEST_CASE("ninja emits per-source compile and link for an executable")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources [ "src/a.cpp", "src/b.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  //
  // graph normalization resolves source paths to absolute form, so we look
  // for the suffix pattern rather than the verbatim source string.
  //

  REQUIRE(output.find("a.cpp.o: cxx_compile") != std::string::npos);
  REQUIRE(output.find("b.cpp.o: cxx_compile") != std::string::npos);
  REQUIRE(output.find("build $builddir/app: link_exe") != std::string::npos);
}

TEST_CASE("ninja emits a static archive via ar for static libraries")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/x.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("build $builddir/libcore.a: link_static") != std::string::npos);

  //
  // static archives ignore $libs.
  //

  const auto archive_pos = output.find("build $builddir/libcore.a");

  REQUIRE(archive_pos != std::string::npos);

  const auto next_line = output.find('\n', archive_pos);

  REQUIRE(next_line != std::string::npos);

  REQUIRE(output.find("libs", next_line) > output.find("\n\n", next_line));
}

TEST_CASE("ninja uses cc_compile rule for .c sources")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/a.c", "src/b.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("a.c.o: cc_compile") != std::string::npos);
  REQUIRE(output.find("b.cpp.o: cxx_compile") != std::string::npos);
}

TEST_CASE("ninja propagates PUBLIC and INTERFACE entries from deps")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/c.cpp" ]
        include_dirs public  [ "include" ]
        defines      public  [ "PUBLIC_API" ]
        defines      private [ "PRIVATE_INTERNAL" ]
        compile_options interface [ "-fvisibility=hidden" ]
      }

      executable "app" {
        sources [ "src/main.cpp" ]
        depends [ core ]
      }
    }
  )";

  const auto output = render(source);

  //
  // core's PUBLIC contributions appear in app's compile flags. The include
  // path is normalised to absolute form by the graph layer, so we look for
  // the suffix.
  //

  const auto app_section = output.find("# === executable: app ===");

  REQUIRE(app_section != std::string::npos);

  const auto core_section = output.find("# === static_library: core ===");

  REQUIRE(core_section != std::string::npos);

  //
  // helper: find a per-target variable assignment line.
  //

  auto line_after = [&](const std::string& prefix, std::size_t from) -> std::string
  {
    const auto start = output.find(prefix, from);

    if (start == std::string::npos)
    {
      return {};
    }

    const auto end = output.find('\n', start);

    return output.substr(start, end - start);
  };

  const auto includes_app_line = line_after("includes_app = ", app_section);

  const auto defines_app_line = line_after("defines_app = ", app_section);

  const auto cflags_app_line = line_after("cflags_app = ", app_section);

  REQUIRE(includes_app_line.find("/include") != std::string::npos);
  REQUIRE(defines_app_line.find("-DPUBLIC_API") != std::string::npos);
  REQUIRE(cflags_app_line.find("-fvisibility=hidden") != std::string::npos);

  //
  // core's PRIVATE entries stay with core only.
  //

  REQUIRE(output.find("PRIVATE_INTERNAL", core_section) != std::string::npos);
  REQUIRE(line_after("defines_app", app_section).find("PRIVATE_INTERNAL") == std::string::npos);

  //
  // app links against core's static archive (transitive input).
  //

  REQUIRE(output.find("$builddir/libcore.a") != std::string::npos);
}

TEST_CASE("ninja maps cpp_standard / c_standard to -std flags")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/x.cpp" ]
        cpp_standard 23
      }

      executable "cli" {
        sources [ "src/cli.c" ]
        c_standard 11
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("cflags_core = -std=c++23") != std::string::npos);
  REQUIRE(output.find("cflags_cli = -std=c11") != std::string::npos);
}

TEST_CASE("ninja maps link entries to -l flags or passes them through")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources [ "src/main.cpp" ]
        link [ "pthread", "fmt::fmt", "-Wl,--no-as-needed", "/opt/lib/libbaz.a" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("-lpthread") != std::string::npos);
  REQUIRE(output.find("-lfmt") != std::string::npos);
  REQUIRE(output.find("-Wl,--no-as-needed") != std::string::npos);
  REQUIRE(output.find("/opt/lib/libbaz.a") != std::string::npos);
}

TEST_CASE("ninja emits phony rules for aliases")
{
  const std::string source = R"(
    project "demo" {
      static_library "core" {
        sources [ "src/x.cpp" ]
        aliases [ "Demo::core", "demo_core" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("build Demo::core: phony $builddir/libcore.a") != std::string::npos);
  REQUIRE(output.find("build demo_core: phony $builddir/libcore.a") != std::string::npos);
}

TEST_CASE("ninja emits a convenience phony alias matching the target name")
{
  const std::string source = R"(
    project "demo" {
      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("build app: phony $builddir/app") != std::string::npos);
}

TEST_CASE("ninja represents interface targets as phony nodes")
{
  const std::string source = R"(
    project "demo" {
      interface "iface" {
        include_dirs interface [ "include" ]
      }

      executable "app" {
        sources [ "src/main.cpp" ]
        depends [ iface ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("build iface: phony") != std::string::npos);

  //
  // app inherits iface's INTERFACE include dir. The path is absolutised by
  // the graph layer; check the includes_app variable contains some /include.
  //

  const auto includes_app_pos = output.find("includes_app = ");

  REQUIRE(includes_app_pos != std::string::npos);

  const auto eol = output.find('\n', includes_app_pos);

  REQUIRE(output.substr(includes_app_pos, eol - includes_app_pos).find("/include") !=
          std::string::npos);
}

TEST_CASE("ninja surfaces project-scope directives as skip comments")
{
  const std::string source = R"(
    project "demo" {
      option ENABLE_X = true "Enable X"
      let some_var = "value"
      message "configuring"
      package "fmt"

      raw {
        set(CMAKE_FOO bar)
      }

      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("# skipped (no Ninja equivalent): option ENABLE_X") != std::string::npos);
  REQUIRE(output.find("# skipped (no Ninja equivalent): let / standard some_var") !=
          std::string::npos);
  REQUIRE(output.find("# skipped (no Ninja equivalent): message") != std::string::npos);
  REQUIRE(output.find("# skipped (no Ninja equivalent): package fmt") != std::string::npos);
  REQUIRE(output.find("# skipped (no Ninja equivalent): raw block") != std::string::npos);
}

TEST_CASE("ninja emit still writes `# skipped` comments for unsupported constructs")
{
  //
  // the diagnostics live in NinjaValidationPass now (see NinjaValidation.cc),
  // but the inline `# skipped: ...` comments in the .ninja output stay so the
  // generated file documents its own gaps. This test only verifies the
  // comments — the diagnostics are exercised separately.
  //

  const std::string source = R"(
    project "demo" {
      option ENABLE_X = true "Enable X"
      package "fmt"

      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  const auto output = render(source);

  REQUIRE(output.find("# skipped (no Ninja equivalent): option ENABLE_X") != std::string::npos);
  REQUIRE(output.find("# skipped (no Ninja equivalent): package fmt") != std::string::npos);
}

TEST_CASE("ninja backend's own diagnostics() is empty (validation owns them)")
{
  //
  // post-refactor: the backend itself does not push diagnostics during emit.
  // NinjaValidationPass is the single source of truth. This test guards
  // against re-introducing emit-time diagnostic emission, which would create
  // two parallel reporting paths.
  //

  const std::string source = R"(
    project "demo" {
      option ENABLE_X = true "Enable X"
      package "fmt"

      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("ninja.melon", source);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;
  Melon::NinjaBackend backend;

  backend.emit(stream, backend_graph);

  REQUIRE(backend.diagnostics().empty());
}

TEST_CASE("cmake backend emits no skip diagnostics for the same source")
{
  const std::string source = R"(
    project "demo" {
      option ENABLE_X = true "Enable X"
      package "fmt"

      executable "app" {
        sources [ "src/main.cpp" ]
      }
    }
  )";

  auto result = Melon::FrontendPipeline::graph_source("cmake.melon", source);

  Melon::BackendContext      backend_context;
  Melon::BackendLoweringPass lowering{backend_context};

  auto backend_graph = lowering.run(result.build_graph);

  std::stringstream stream;
  Melon::CMakeBackend backend;

  backend.emit(stream, backend_graph);

  REQUIRE(backend.diagnostics().empty());
}
