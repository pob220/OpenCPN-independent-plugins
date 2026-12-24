/* Deliberately incompatible descriptors for the loader tests. */
#include "ocpn_independent.h"
static int32_t OCPN_CALL fail(const OcpnNativeHost* h, void** p) {
  return OCPN_FAILED;
}
static void OCPN_CALL stop(void* p) {}
static int32_t OCPN_CALL position(void* p, double a, double b, char* s,
                                  uint32_t n) {
  return OCPN_FAILED;
}
OCPN_EXPORT const OcpnNativePlugin* OCPN_CALL
ocpn_native_query_v1(uint32_t abi) {
  static const OcpnNativePluginEx broken = {
      {sizeof(OcpnNativePluginEx), OCPN_NATIVE_ABI, OCPN_POSITION_V1, "BadInit",
       "Expected failure", 0},
      "0",
      fail,
      stop,
      position};
#ifdef SHORT_TABLE
  static const OcpnNativePlugin bad = {4};
  return &bad;
#else
  return &broken.base;
#endif
}
