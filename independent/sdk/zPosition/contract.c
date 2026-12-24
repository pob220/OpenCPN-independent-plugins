#include "ocpn_independent.h"
#include <string.h>
#include <stdio.h>
extern const OcpnNativePlugin* OCPN_CALL ocpn_native_query_v1(uint32_t);
int main(void) {
  const OcpnNativePlugin* base = ocpn_native_query_v1(OCPN_NATIVE_ABI);
  if (!base || base->size < sizeof(OcpnNativePluginEx) ||
      ocpn_native_query_v1(99))
    return 1;
  const OcpnNativePluginEx* ex = (const OcpnNativePluginEx*)base;
  OcpnNativeHost host = {sizeof host, 0, ".", "."};
  void* state = NULL;
  char output[7];
  if (ex->activate(&host, &state) != OCPN_FAILED) return 2;
  host.services = OCPN_POSITION_V1;
  if (ex->activate(&host, &state) ||
      ex->position(state, 53, -3, output, 6) != OCPN_FAILED ||
      ex->position(state, 91, 0, output, 7) != OCPN_FAILED)
    return 3;
  const double points[][2] = {{53, -3}, {0, 0}, {-90, -180}, {90, 180}};
  const char* expected[] = {"IO83ma", "JJ00aa", "AA00aa", "AR09ax"};
  for (int i = 0; i < 4; ++i) {
    if (ex->position(state, points[i][0], points[i][1], output, 7) ||
        strcmp(output, expected[i]))
      return 4;
    puts(output);
  }
  ex->deactivate(state);
  return 0;
}
