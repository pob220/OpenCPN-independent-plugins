// Exercise the same loader and collector as both GUI hosts, without a display.
#include "module.h"

#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <wx/filename.h>

namespace {
void Require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

template <typename F>
void MustFail(F operation, const char* expected) {
  try {
    operation();
  } catch (const std::runtime_error& e) {
    if (std::string(e.what()).find(expected) != std::string::npos) return;
    throw;
  }
  throw std::runtime_error("Expected failure");
}
}  // namespace

int main(int argc, char** argv) try {
  if (argc != 3 && argc != 4) return 2;
  wxFileName file(wxString::FromUTF8(argv[1]));
  file.MakeAbsolute();
  auto path = file.GetFullPath();
  MustFail([&] { independent::Module wrong(path, "WrongID"); }, "filename");
  {
    wxDynamicLibrary lib(path, wxDL_NOW | wxDL_VERBATIM);
    auto query =
        reinterpret_cast<OcpnNativeQuery>(lib.GetSymbol(OCPN_NATIVE_QUERY));
    Require(query && !query(OCPN_NATIVE_ABI + 1), "Unknown ABI accepted");
    const auto* plugin = query(OCPN_NATIVE_ABI);
    Require(plugin && plugin->run(nullptr, nullptr) == OCPN_FAILED,
            "Null input accepted");
    OcpnSeriesRequest short_request{};
    OcpnSeriesSink short_sink{};
    Require(plugin->run(&short_request, &short_sink) == OCPN_FAILED,
            "Short tables accepted");
  }
  OcpnSeriesRequest request{
      sizeof(OcpnSeriesRequest), 0, argv[2], 53, -3, 1798106280};
  std::atomic<bool> cancel{false};
  if (argc == 3) {
    cancel = true;
    independent::Module module(path);
    module.Activate(path);
    auto run = [&] { return module.Run(request, cancel); };
    MustFail(run, "Cancelled");
    cancel = false;
    request.chart_datum = 1;
    MustFail(run, "Chart Datum");
    request.chart_datum = 0;
    request.latitude_deg = -80;
    MustFail(run, "");
    request.latitude_deg = 53;
    request.data_path = "incorrect.txt";
    MustFail(run, ".xtdt");
    request.data_path = argv[2];
  }
  independent::Module reloaded(path);
  reloaded.Activate(path);
  const auto output = reloaded.Run(request, cancel);
  Require(output.samples.size() == 289 && !output.events.empty(),
          "Incomplete result");
  std::cout << std::setprecision(17) << output.source << '\n'
            << output.datum << '\n'
            << output.quality << '\n';
  for (const auto& point : output.samples)
    std::cout << point.utc << ' ' << point.metres << '\n';
  for (const auto& event : output.events)
    std::cout << event.utc << ' ' << event.metres << ' ' << event.label << '\n';
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
