#include "module.h"
#include <future>
#include <iostream>
#include <stdexcept>
#include <wx/filename.h>

using independent::Module;

int main(int argc, char** argv) try {
  if (argc != 6) return 2;
  for (int i = 1; i <= 2; ++i) {
    try {
      Module broken(argv[i]);
      broken.Activate(argv[i]);
      return 3;
    } catch (const std::runtime_error& e) {
      std::string text(e.what());
      if (text.find(i == 1 ? "ABI" : "initialization") == std::string::npos)
        throw;
    }
  }
  for (int i = 0; i < 25; ++i) {
    Module locator(argv[3]);
    locator.Activate(argv[3]);
    if (locator.PositionText(53, -3) != "IO83ma") return 4;
    Module module(argv[4]);
    module.Activate(argv[4]);
    std::atomic<bool> cancelled{false};
    std::promise<void> started;
    auto worker = std::async(std::launch::async, [&] {
      OcpnSeriesRequest request{sizeof request, 0, argv[5], 53, -3, 1798106280};
      started.set_value();
      try {
        return module.Run(request, cancelled).samples.size() == 289;
      } catch (const std::runtime_error& e) {
        return std::string(e.what()) == "Cancelled";
      }
    });
    started.get_future().wait();
    if (i % 2) cancelled = true;
    if (!worker.get()) return 5;
  }
  std::cout << "25 load, predict or cancel, join and unload cycles passed\n";
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
