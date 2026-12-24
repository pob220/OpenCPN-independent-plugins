/* Position to six-character Maidenhead locator. No wx, OS or libc calls. */
#include "ocpn_independent.h"

static int32_t OCPN_CALL locate(void* instance, double lat, double lon,
                                char* output, uint32_t capacity) {
  (void)instance;
  if (!(lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180) || !output ||
      capacity < 7)
    return OCPN_FAILED;
  /* Map +180 onto -180 and clamp the northern endpoint into the last cell. */
  unsigned x = (unsigned)((lon + 180) * 12);
  unsigned y = (unsigned)((lat + 90) * 24);
  if (lon == 180) x = 0;
  if (x >= 4320) x = 4319;
  if (y >= 4320) y = 4319;
  output[0] = 'A' + x / 240;
  output[1] = 'A' + y / 240;
  output[2] = '0' + (x / 24) % 10;
  output[3] = '0' + (y / 24) % 10;
  output[4] = 'a' + x % 24;
  output[5] = 'a' + y % 24;
  output[6] = 0;
  return OCPN_OK;
}

#ifdef __wasm__
/* Optional plain Wasm binding for the same host position contract. */
__attribute__((import_module("host"), import_name("latitude"))) double latitude(
    void);
__attribute__((import_module("host"), import_name("longitude"))) double
longitude(void);
__attribute__((export_name("locator"))) const char* locator(void) {
  static char output[7];
  return locate(0, latitude(), longitude(), output, sizeof output) == OCPN_OK
             ? output
             : 0;
}
#else
static int32_t OCPN_CALL activate(const OcpnNativeHost* host, void** state) {
  if (!host || host->size < sizeof *host ||
      !(host->services & OCPN_POSITION_V1) || !host->data_directory || !state)
    return OCPN_FAILED;
  *state = 0; /* stateless */
  return OCPN_OK;
}
static void OCPN_CALL deactivate(void* state) { (void)state; }

OCPN_EXPORT const OcpnNativePlugin* OCPN_CALL
ocpn_native_query_v1(uint32_t abi) {
  static const OcpnNativePluginEx plugin = {
      {sizeof(OcpnNativePluginEx), OCPN_NATIVE_ABI, OCPN_POSITION_V1,
       "zPosition", "Maidenhead locator from a WGS84 position", 0},
      "0.1.0",
      activate,
      deactivate,
      locate};
  return abi == OCPN_NATIVE_ABI ? &plugin.base : 0;
}
#endif
