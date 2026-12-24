#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/dir.h>
#include <wx/choicdlg.h>
#include <wx/fileconf.h>
#include <wx/filename.h>

#include <algorithm>
#include <cmath>
#include <future>
#include <memory>

#include "ocpn_plugin.h"
#include "host.h"
#include "module.h"

namespace independent {
#ifdef OCPN_STANDALONE_ADAPTER
static wxString Directory() {
  auto configured =
      GetOCPNConfigObject()->Read("/Independent/PreviewDirectory", "");
  if (!configured.empty() && wxFileName(configured, "").IsAbsolute())
    return configured;
  auto location = GetpPrivateApplicationDataLocation();
  if (!location || location->empty()) return {};
  wxFileName root(*location, "");
  root.AppendDir("independent-preview");
  return root.GetPath();
}
#endif

bool ValidName(const wxString& filename) {
  auto id = wxFileName(filename).GetName();
  return filename == id + ".ocpnmod" && !id.empty() && id.size() <= 64 &&
         id.find_first_not_of(
             "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"
             "-") == wxString::npos;
}

namespace {
struct Position {
  double lat = 0, lon = 0;
  bool known = false;
};

wxString Utc(int64_t seconds) {
  return wxDateTime(static_cast<time_t>(seconds))
      .Format("%Y-%m-%d %H:%M", wxDateTime::UTC);
}

class ServiceDialog final : public wxDialog {
public:
  ServiceDialog(const wxString& name, const Module& module,
                const Position& cursor, const Position& vessel)
      : wxDialog(GetOCPNCanvasWindow(), wxID_ANY, name, wxDefaultPosition,
                 wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
        module(module),
        cursor(cursor),
        vessel(vessel),
        key("/Independent/" + name + "/"),
        timer(this) {
    auto* layout = new wxBoxSizer(wxVERTICAL);
    auto* form = new wxFlexGridSizer(2, 6, 8);
    form->AddGrowableCol(1);
    auto* config = GetOCPNConfigObject();
    auto field = [&](const wxString& label, const wxString& value) {
      form->Add(new wxStaticText(this, wxID_ANY, label), 0,
                wxALIGN_CENTER_VERTICAL);
      auto* entry = new wxTextCtrl(this, wxID_ANY, value);
      form->Add(entry, 1, wxEXPAND);
      return entry;
    };
    bool series = module.Service() == OCPN_SERIES_V1;
    if (series) file = field(_("Tide data"), config->Read(key + "Path", ""));
    auto* browse = new wxButton(this, wxID_ANY,
                                series ? _("Open .xtdt…") : _("Use waypoint"));
    auto* use_cursor = new wxButton(this, wxID_ANY, _("Use chart cursor"));
    form->Add(browse);
    form->Add(use_cursor);
    latitude = field(_("Latitude (°)"), config->Read(key + "Latitude", ""));
    longitude = field(_("Longitude (°)"), config->Read(key + "Longitude", ""));
    auto* use_vessel = new wxButton(this, wxID_ANY, _("Last vessel fix"));
    form->Add(use_vessel);
    auto* select = new wxButton(
        this, wxID_ANY, series ? _("Waypoint or mark…") : _("Calculate"));
    form->Add(select);
    use_cursor->Bind(wxEVT_BUTTON,
                     [this](wxCommandEvent&) { Use(this->cursor); });
    use_vessel->Bind(wxEVT_BUTTON,
                     [this](wxCommandEvent&) { Use(this->vessel); });
    (series ? select : browse)->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
      PickMark();
    });
    if (series) {
      start = field(_("Start (UTC)"), Utc(wxDateTime::Now().GetTicks()));
      auto* now = new wxButton(this, wxID_ANY, _("Now"));
      now->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        start->SetValue(Utc(wxDateTime::Now().GetTicks()));
      });
      form->Add(now);
      local = new wxCheckBox(this, wxID_ANY, _("Show results in local time"));
      local->SetValue(config->ReadBool(key + "Local", false));
      local->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        GetOCPNConfigObject()->Write(key + "Local", local->GetValue());
        ShowEvents();
        plot->Refresh();
      });
      form->Add(local, 0, wxALIGN_CENTER_VERTICAL);
      chart = new wxCheckBox(this, wxID_ANY, _("Chart Datum"));
      chart->SetValue(config->ReadBool(key + "ChartDatum", true));
      calculate = new wxButton(this, wxID_ANY, _("Predict 48 hours"));
      form->Add(chart, 0, wxALIGN_CENTER_VERTICAL);
      form->Add(calculate);
    }
    layout->Add(form, 0, wxEXPAND | wxALL, 12);
    if (!series) {
      status = new wxStaticText(this, wxID_ANY, module.Description(),
                                wxDefaultPosition, FromDIP(wxSize(410, 65)),
                                wxST_NO_AUTORESIZE);
      layout->Add(status, 0, wxEXPAND | wxALL, 12);
      select->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        double lat, lon;
        if (!Coordinates(lat, lon)) {
          status->SetLabel(_("Enter a valid WGS84 position."));
          return;
        }
        try {
          status->SetLabel(this->module.Description() + "\n" +
                           this->module.PositionText(lat, lon));
          SavePosition();
        } catch (const std::exception& e) {
          status->SetLabel(wxString::FromUTF8(e.what()));
        }
      });
      for (auto* input : {latitude, longitude})
        input->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
          status->SetLabel(this->module.Description());
        });
      Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Hide(); });
      SetSizerAndFit(layout);
      CentreOnParent();
      return;
    }
    status = new wxStaticText(this, wxID_ANY, _("Select data and a position."),
                              wxDefaultPosition, FromDIP(wxSize(450, 76)),
                              wxST_NO_AUTORESIZE);
    layout->Add(status, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);
    plot = new wxPanel(this, wxID_ANY, wxDefaultPosition,
                       FromDIP(wxSize(450, 155)));
    plot->SetBackgroundStyle(wxBG_STYLE_PAINT);
    plot->Bind(wxEVT_PAINT, &ServiceDialog::Paint, this);
    layout->Add(plot, 1, wxEXPAND | wxALL, 10);
    events = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
                            FromDIP(wxSize(450, 110)),
                            wxTE_MULTILINE | wxTE_READONLY);
    layout->Add(events, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(layout);
    CentreOnParent();
    browse->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
      wxFileDialog picker(this, _("Choose tide data"), "", "",
                          "OfflineTides (*.xtdt)|*.xtdt",
                          wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if (picker.ShowModal() == wxID_OK) file->SetValue(picker.GetPath());
    });
    calculate->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Predict(); });
    Bind(wxEVT_TIMER, &ServiceDialog::Poll, this);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
      cancelled = true;
      Hide();
    });
    for (auto* input : {file, latitude, longitude, start})
      input->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Clear(); });
    chart->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Clear(); });
  }

  ~ServiceDialog() override {
    timer.Stop();
    cancelled = true;
    if (job.valid()) job.wait();
  }

private:
  bool Coordinates(double& lat, double& lon) const {
    return latitude->GetValue().ToDouble(&lat) &&
           longitude->GetValue().ToDouble(&lon) && std::isfinite(lat) &&
           std::isfinite(lon) && std::abs(lat) <= 90 && std::abs(lon) <= 180;
  }

  void SavePosition() {
    auto* config = GetOCPNConfigObject();
    config->Write(key + "Latitude", latitude->GetValue());
    config->Write(key + "Longitude", longitude->GetValue());
  }

  void Use(Position source) {
    if (!source.known || !std::isfinite(source.lat) ||
        !std::isfinite(source.lon) || std::abs(source.lat) > 90 ||
        std::abs(source.lon) > 180) {
      wxMessageBox(_("No valid position available."), GetTitle(), wxOK, this);
      return;
    }
    latitude->SetValue(wxString::Format("%.7f", source.lat));
    longitude->SetValue(wxString::Format("%.7f", source.lon));
  }

  void PickMark() {
    wxArrayString labels;
    std::vector<wxString> ids;
    for (const auto& id : GetWaypointGUIDArray()) {
      auto mark = GetWaypoint_Plugin(id);
      if (!mark) continue;
      labels.Add(mark->m_MarkName +
                 wxString::Format("   %.5f, %.5f", mark->m_lat, mark->m_lon));
      ids.push_back(id);
    }
    if (ids.empty()) {
      wxMessageBox(_("No waypoints or marks found."), GetTitle(), wxOK, this);
      return;
    }
    wxSingleChoiceDialog picker(this, _("Choose a waypoint or mark"),
                                GetTitle(), labels);
    if (picker.ShowModal() != wxID_OK || picker.GetSelection() < 0) return;
    auto mark = GetWaypoint_Plugin(ids.at(picker.GetSelection()));
    if (mark)
      Use({mark->m_lat, mark->m_lon, true});
    else
      Use({});
  }

  wxString DisplayTime(int64_t seconds) const {
    if (!local->GetValue()) return Utc(seconds) + " UTC";
    return wxDateTime(static_cast<time_t>(seconds)).Format("%Y-%m-%d %H:%M %z");
  }

  void ShowEvents() {
    wxString rows;
    for (const auto& event : result.events)
      rows += DisplayTime(event.utc) + "    " +
              wxString::FromUTF8(event.label) +
              wxString::Format("    %.3f m\n", event.metres);
    events->SetValue(rows);
  }

  void Clear() {
    cancelled = true;
    result = {};
    status->SetLabel("");
    events->Clear();
    plot->Refresh();
  }

  void Predict() {
    if (job.valid()) {
      cancelled = true;
      return;
    }
    Clear();
    double lat, lon;
    wxDateTime date;
    wxString value = start->GetValue() + " +0000";
    wxString::const_iterator end;
    if (!Coordinates(lat, lon) ||
        !date.ParseFormat(value, "%Y-%m-%d %H:%M %z", &end) ||
        end != value.end() || !date.IsValid() ||
        date.GetTicks() == (time_t)-1 || !wxFileExists(file->GetValue())) {
      status->SetLabel(_(
          "Check file, decimal coordinates and UTC time (YYYY-MM-DD HH:MM)."));
      return;
    }
    auto* config = GetOCPNConfigObject();
    config->Write(key + "Path", file->GetValue());
    SavePosition();
    config->Write(key + "ChartDatum", chart->GetValue());
    auto path = file->GetValue().ToStdString(wxConvUTF8);
    OcpnSeriesRequest request{sizeof(OcpnSeriesRequest),
                              chart->GetValue(),
                              nullptr,
                              lat,
                              lon,
                              date.GetTicks()};
    cancelled = false;
    try {
      started = std::chrono::steady_clock::now();
      job = std::async(std::launch::async, [this, path, request]() mutable {
        request.data_path = path.c_str();
        return module.Run(request, cancelled);
      });
      calculate->SetLabel(_("Cancel"));
      status->SetLabel(_("Calculating…"));
      timer.Start(40);
    } catch (const std::exception& error) {
      status->SetLabel(wxString::FromUTF8(error.what()));
    }
  }

  void Poll(wxTimerEvent&) {
    if (!job.valid() ||
        job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    timer.Stop();
    calculate->SetLabel(_("Predict 48 hours"));
    try {
      auto completed = job.get();
      if (cancelled) {
        status->SetLabel(_("Cancelled"));
        return;
      }
      result = std::move(completed);
      const auto elapsed =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now() - started)
              .count();
      wxLogMessage(
          "Independent Host: series ready, %d samples, %d events, %lld ms",
          static_cast<int>(result.samples.size()),
          static_cast<int>(result.events.size()),
          static_cast<long long>(elapsed));
      status->SetLabel("m " + wxString::FromUTF8(result.datum) + "\n" +
                       wxString::FromUTF8(result.quality) + "\n" +
                       wxString::FromUTF8(result.source));
      status->Wrap(status->GetClientSize().x);
      ShowEvents();
      plot->Refresh();
    } catch (const std::exception& error) {
      status->SetLabel(wxString::FromUTF8(error.what()));
      status->Wrap(status->GetClientSize().x);
    }
  }

  void Paint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(plot);
    dc.SetBackground(wxBrush(plot->GetBackgroundColour()));
    dc.Clear();
    auto& points = result.samples;
    if (points.empty()) return;
    auto bounds = std::minmax_element(
        points.begin(), points.end(),
        [](const Point& a, const Point& b) { return a.metres < b.metres; });
    const double low = bounds.first->metres;
    const double high = bounds.second->metres;
    auto size = plot->GetClientSize();
    int left = dc.GetTextExtent("-000.00 m").x;
    int bottom = size.y - dc.GetCharHeight() - 4;
    if (bottom < 20 || size.x <= left) return;
    dc.SetTextForeground(plot->GetForegroundColour());
    dc.DrawText(wxString::Format("%.2f m", high), 0, 0);
    dc.DrawText(wxString::Format("%.2f m", low), 0,
                bottom - dc.GetCharHeight());
    dc.DrawText(DisplayTime(points.front().utc), left, bottom);
    auto end = DisplayTime(points.back().utc);
    dc.DrawText(end, size.x - dc.GetTextExtent(end).x, bottom);
    dc.SetPen(wxPen(wxColour(35, 145, 193), FromDIP(2)));
    wxPoint previous;
    for (const auto& point : points) {
      double fraction = double(point.utc - points.front().utc) /
                        double(points.back().utc - points.front().utc);
      double height = high == low ? 0.5 : (high - point.metres) / (high - low);
      wxPoint current(left + fraction * (size.x - left - 1),
                      4 + height * (bottom - 8));
      if (&point != &points.front()) dc.DrawLine(previous, current);
      previous = current;
    }
  }

  const Module& module;
  const Position& cursor;
  const Position& vessel;
  wxString key;
  wxTimer timer;
  wxTextCtrl *file, *latitude, *longitude, *start, *events;
  wxStaticText* status;
  wxPanel* plot;
  wxButton* calculate;
  wxCheckBox *chart, *local;
  std::atomic<bool> cancelled{false};
  std::chrono::steady_clock::time_point started;
  std::future<Series> job;
  Series result;
};

struct Action {
  wxString name;
  Module module;
  std::unique_ptr<ServiceDialog> dialog;
  int id = -1;
  explicit Action(const wxString& path) : module(path) {}
};

class Host final : public opencpn_plugin_118 {
public:
  Host(void* manager, const wxString& path)
      : opencpn_plugin_118(manager), path(path), icon(32, 32), locator(32, 32) {
    wxMemoryDC dc(icon);
    dc.SetBackground(wxBrush(wxColour(15, 78, 111)));
    dc.Clear();
    dc.SetPen(wxPen(*wxWHITE, 2));
    for (int y : {12, 20}) dc.DrawSpline(2, y, 9, y - 8, 17, y);
    for (int y : {12, 20}) dc.DrawSpline(16, y, 23, y + 8, 30, y);
    dc.SelectObject(locator);
    dc.SetBackground(wxBrush(wxColour(24, 106, 89)));
    dc.Clear();
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawCircle(16, 16, 10);
    dc.DrawLine(16, 1, 16, 31);
    dc.DrawLine(1, 16, 31, 16);
  }

  int GetAPIVersionMajor() override { return 1; }
  int GetAPIVersionMinor() override { return 18; }
  int GetPlugInVersionMajor() override { return 0; }
  int GetPlugInVersionMinor() override { return 1; }
  wxString GetCommonName() override {
    return path.empty() ? wxString("Independent Host")
                        : wxFileName(path).GetName();
  }
  wxString GetShortDescription() override { return description; }
  wxString GetLongDescription() override { return description; }
  wxBitmap* GetPlugInBitmap() override {
    return !path.empty() && !actions.empty() &&
                   actions.front()->module.Service() == OCPN_POSITION_V1
               ? &locator
               : &icon;
  }
  int GetToolbarToolCount() override {
    return static_cast<int>(actions.size());
  }

  int Init() override {
    if (!path.empty()) {
      Add(path);
    }
#ifdef OCPN_STANDALONE_ADAPTER
    else {
      wxArrayString files;
      const auto directory = Directory();
      if (!directory.empty() && wxDirExists(directory))
        wxDir::GetAllFiles(directory, &files, "*.ocpnmod", wxDIR_FILES);
      files.Sort();
      candidates.Clear();
      wxArrayString names;
      for (const auto& file : files) {
        wxFileName candidate(file);
        auto name = candidate.GetName();
        if (!ValidName(candidate.GetFullName()) ||
            names.Index(name, false) != wxNOT_FOUND)
          continue;
        names.Add(name);
        candidates.Add(file);
        auto key = "/Independent/" + name + "/Enabled";
        auto* config = GetOCPNConfigObject();
        if (config->ReadBool(key, false) && !Add(file))
          config->Write(key, false);
      }
      if (actions.empty())
        wxLogMessage("Independent Host: no usable modules in %s", directory);
    }
#endif
    if (path.empty())
      return WANTS_PREFERENCES | WANTS_TOOLBAR_CALLBACK |
             INSTALLS_TOOLBAR_TOOL | WANTS_CURSOR_LATLON | WANTS_NMEA_EVENTS;
    if (actions.empty()) return 0;
    return WANTS_TOOLBAR_CALLBACK | INSTALLS_TOOLBAR_TOOL |
           WANTS_CURSOR_LATLON | WANTS_NMEA_EVENTS;
  }

#ifdef OCPN_STANDALONE_ADAPTER
  void ShowPreferencesDialog(wxWindow* parent) override {
    if (candidates.empty()) {
      wxMessageBox(
          _("Place trusted .ocpnmod files here and reload the adapter:\n") +
              Directory(),
          GetCommonName(), wxOK, parent);
      return;
    }
    wxArrayString names;
    wxArrayInt selected;
    for (const auto& file : candidates) {
      auto name = wxFileName(file).GetName();
      if (Find(name) != actions.end()) selected.Add(names.size());
      names.Add(name);
    }
    wxMultiChoiceDialog dlg(parent,
                            _("Enable trusted modules from ") + Directory(),
                            GetCommonName(), names);
    dlg.SetSelections(selected);
    if (dlg.ShowModal() != wxID_OK) return;
    selected = dlg.GetSelections();
    for (size_t i = 0; i < names.size(); ++i) {
      auto item = Find(names[i]);
      if (selected.Index(i) == wxNOT_FOUND) {
        if (item != actions.end()) {
          RemovePlugInTool((*item)->id);
          actions.erase(item);
        }
      } else if (item == actions.end() && !Add(candidates[i])) {
        wxMessageBox(description, names[i], wxOK | wxICON_ERROR, parent);
      }
      GetOCPNConfigObject()->Write("/Independent/" + names[i] + "/Enabled",
                                   Find(names[i]) != actions.end());
    }
  }

  std::vector<std::unique_ptr<Action>>::iterator Find(const wxString& name) {
    return std::find_if(
        actions.begin(), actions.end(),
        [&](const auto& action) { return action->name == name; });
  }
  wxArrayString candidates;
#endif

  bool DeInit() override {
    for (auto& action : actions) RemovePlugInTool(action->id);
    actions.clear();
    return true;
  }

  void SetPositionFix(PlugIn_Position_Fix& fix) override {
    vessel = {fix.Lat, fix.Lon, fix.FixTime > 0};
  }

  void SetCursorLatLon(double lat, double lon) override {
    if (std::isfinite(lat) && std::isfinite(lon) && std::abs(lat) <= 90 &&
        std::abs(lon) <= 180)
      cursor = {lat, lon, true};
  }

  void OnToolbarToolCallback(int id) override {
    for (auto& action : actions) {
      if (action->id != id) continue;
      if (!action->dialog)
        action->dialog = std::make_unique<ServiceDialog>(
            action->name, action->module, cursor, vessel);
      action->dialog->Show();
      action->dialog->Raise();
    }
  }

private:
  bool Add(const wxString& filename) {
    try {
      auto action = std::make_unique<Action>(filename);
      action->module.Activate(filename);
      action->name = wxFileName(filename).GetName();
      auto* bitmap =
          action->module.Service() == OCPN_POSITION_V1 ? &locator : &icon;
      action->id = InsertPlugInTool("", bitmap, bitmap, wxITEM_NORMAL,
                                    action->name, "", nullptr, -1, 0, this);
      if (action->id < 0)
        throw std::runtime_error("Cannot create toolbar action");
      if (!path.empty()) description = action->module.Description();
      wxLogMessage("Independent Host: activated %s with %s", filename,
                   wxVERSION_STRING);
      actions.push_back(std::move(action));
      return true;
    } catch (const std::exception& error) {
      description = wxString::FromUTF8(error.what());
      wxLogWarning("Independent Host: %s: %s", filename, description);
      return false;
    }
  }

  wxString path;
  wxString description = _("Independent native plugin (experimental)");
  wxBitmap icon, locator;
  Position cursor, vessel;
  std::vector<std::unique_ptr<Action>> actions;
};
}  // namespace

opencpn_plugin* Create(void* manager, const wxString& path) {
  if (!path.empty() && !ValidName(wxFileName(path).GetFullName()))
    return nullptr;
  return new Host(manager, path);
}
}  // namespace independent

#ifdef OCPN_STANDALONE_ADAPTER
extern "C" DECL_EXP opencpn_plugin* create_pi(void* manager) {
  return independent::Create(manager, "");
}
extern "C" DECL_EXP void destroy_pi(opencpn_plugin* plugin) { delete plugin; }
#endif
