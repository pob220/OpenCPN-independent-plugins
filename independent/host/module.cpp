#include "module.h"

#include <cmath>
#include <cstring>
#include <stdexcept>
#include <wx/filename.h>

namespace independent {
Module::Module(const wxString& path, const wxString& expected_id) {
  wxFileName file(path);
  if (!file.IsAbsolute() ||
      !library.Load(path, wxDL_NOW | wxDL_VERBATIM | wxDL_QUIET))
    throw std::runtime_error(
        "Cannot load native library. Check architecture and dependencies.");
  if (!library.HasSymbol(OCPN_NATIVE_QUERY))
    throw std::runtime_error("Missing independent plugin query export");
  auto query =
      reinterpret_cast<OcpnNativeQuery>(library.GetSymbol(OCPN_NATIVE_QUERY));
  plugin = query(OCPN_NATIVE_ABI);
  if (!plugin || plugin->size < sizeof(OcpnNativePlugin) ||
      plugin->abi != OCPN_NATIVE_ABI || !plugin->description)
    throw std::runtime_error("Incompatible independent plugin ABI");
  const auto id = expected_id.empty() ? file.GetName() : expected_id;
  if (!plugin->id || id != wxString::FromUTF8(plugin->id))
    throw std::runtime_error("Module filename must match plugin ID");
  if (plugin->size >= sizeof(OcpnNativePluginEx)) {
    extended = reinterpret_cast<const OcpnNativePluginEx*>(plugin);
    if (!extended->version || (!!extended->activate != !!extended->deactivate))
      throw std::runtime_error("Invalid version or unpaired lifecycle");
  }
  if (Service() == OCPN_SERIES_V1 && plugin->run) return;
  if (Service() == OCPN_POSITION_V1 && extended && extended->position) return;
  throw std::runtime_error("Unsupported or incomplete host service");
}

void Module::Activate(const wxString& path) {
  if (active) throw std::logic_error("Already active");
  if (extended && extended->activate) {
    wxFileName folder(path);
    folder.SetFullName("");
    folder.AppendDir("data");
    folder.AppendDir(wxString::FromUTF8(plugin->id));
    if (!folder.DirExists() &&
        !folder.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL))
      throw std::runtime_error("Cannot create module data directory");
    data_dir = folder.GetPath().ToStdString(wxConvUTF8);
    folder.RemoveLastDir();
    folder.RemoveLastDir();
    folder.AppendDir("resources");
    folder.AppendDir(wxString::FromUTF8(plugin->id));
    resources = folder.GetPath().ToStdString(wxConvUTF8);
    host = {sizeof host, OCPN_SERIES_V1 | OCPN_POSITION_V1, data_dir.c_str(),
            resources.c_str()};
    if (extended->activate(&host, &state) != OCPN_OK)
      throw std::runtime_error("Plugin initialization failed");
  }
  active = true;
}

Module::~Module() {
  if (active && extended && extended->deactivate) extended->deactivate(state);
}

wxString Module::PositionText(double lat, double lon) const {
  char buffer[512]{};
  if (!active || Service() != OCPN_POSITION_V1 ||
      extended->position(state, lat, lon, buffer, sizeof buffer) != OCPN_OK ||
      !std::memchr(buffer, 0, sizeof buffer) || !*buffer)
    throw std::runtime_error("Position calculation failed");
  return wxString::FromUTF8(buffer);
}

wxString Module::Description() const {
  auto result = wxString::FromUTF8(plugin->description);
  if (extended) result += " (" + wxString::FromUTF8(extended->version) + ")";
  return result;
}

namespace {
struct Collector {
  const std::atomic<bool>& cancel;
  Series series;
  bool invalid = false;

  static int32_t OCPN_CALL Cancelled(void* ctx) {
    return static_cast<Collector*>(ctx)->cancel.load();
  }
  static void OCPN_CALL Describe(void* ctx, const char* source,
                                 const char* datum,
                                 const char* quality) noexcept {
    auto& self = *static_cast<Collector*>(ctx);
    try {
      if (!source || !datum || !quality) {
        self.invalid = true;
        return;
      }
      self.series.source = source;
      self.series.datum = datum;
      self.series.quality = quality;
    } catch (...) {
      self.invalid = true;
    }
  }
  void Append(std::vector<Point>& points, int64_t utc, double metres,
              const char* label) noexcept {
    if (!label || points.size() >= 4096 || !std::isfinite(metres) ||
        (!points.empty() && utc <= points.back().utc)) {
      invalid = true;
      return;
    }
    try {
      points.push_back({utc, metres, label});
    } catch (...) {
      invalid = true;
    }
  }
  static void OCPN_CALL Sample(void* ctx, int64_t utc, double metres) {
    auto& self = *static_cast<Collector*>(ctx);
    self.Append(self.series.samples, utc, metres, "");
  }
  static void OCPN_CALL Event(void* ctx, int64_t utc, double metres,
                              const char* label) {
    auto& self = *static_cast<Collector*>(ctx);
    self.Append(self.series.events, utc, metres, label);
  }
  static void OCPN_CALL Error(void* ctx, const char* message) noexcept {
    auto& self = *static_cast<Collector*>(ctx);
    try {
      self.series.error = message ? message : "Unknown error";
    } catch (...) {
      self.invalid = true;
    }
  }
};
}  // namespace

Series Module::Run(const OcpnSeriesRequest& request,
                   const std::atomic<bool>& cancel) const {
  if (Service() != OCPN_SERIES_V1 || (extended && !active))
    throw std::runtime_error("Series service unavailable");
  Collector output{cancel, {}};
  OcpnSeriesSink sink{sizeof(OcpnSeriesSink), &output,
                      Collector::Cancelled,   Collector::Describe,
                      Collector::Sample,      Collector::Event,
                      Collector::Error};
  auto status = plugin->run(&request, &sink);
  auto& result = output.series;
  if (cancel || status == OCPN_CANCELLED) throw std::runtime_error("Cancelled");
  if (status != OCPN_OK || !result.error.empty())
    throw std::runtime_error(result.error.empty() ? "Prediction failed"
                                                  : result.error);
  if (output.invalid || result.samples.size() < 2 || result.datum.empty())
    throw std::runtime_error("Invalid series or missing vertical datum");
  return std::move(result);
}
}  // namespace independent
