#pragma once

#include <wx/string.h>

class opencpn_plugin;

namespace independent {
bool ValidName(const wxString& filename);
opencpn_plugin* Create(void* manager, const wxString& path);
}  // namespace independent
