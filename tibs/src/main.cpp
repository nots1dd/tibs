#include <iostream>

#include <Tibs/Console.hpp>
#include <Tibs/CLI/TibsApplication.hpp>
#include <Tibs/Error.hpp>

auto main(int argc, char** argv) -> int
{
  try
  {
    Tibs::TibsApplication app;

    return app.run(argc, argv);
  }
  catch (const Tibs::TibsError& error)
  {
    Tibs::Console::error(error.what());

    return 1;
  }
  catch (const std::exception& error)
  {
    Tibs::Console::error(std::string("internal error: ") + error.what());

    return 2;
  }
}
