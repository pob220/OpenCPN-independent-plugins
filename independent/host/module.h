#pragma once

#include <atomic>
#include <string>
#include <vector>

#include <wx/dynlib.h>
#include <wx/string.h>

#include "ocpn_independent.h"

namespace independent {
struct Point {
  int64_t utc;
  double metres;
  std::string label;
};

struct Series {
  std::string source, datum, quality, error;
  std::vector<Point> samples, events;
};

class Module {
public:
  explicit Module(const wxString& path, const wxString& expected_id = {});
  ~Module();
  Module(const Module&) = delete;
  Module& operator=(const Module&) = delete;
  void Activate(const wxString& path);
  uint32_t Service() const { return plugin->required_service; }
  wxString PositionText(double lat, double lon) const;
  Series Run(const OcpnSeriesRequest& request,
             const std::atomic<bool>& cancel) const;
  wxString Description() const;

private:
  wxDynamicLibrary library;
  const OcpnNativePlugin* plugin;
  const OcpnNativePluginEx* extended = nullptr;
  std::string data_dir, resources;
  OcpnNativeHost host{};
  void* state = nullptr;
  bool active = false;
};
}  // namespace independent
