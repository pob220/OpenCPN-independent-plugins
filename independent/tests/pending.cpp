// Exercise cancellation during actual app shutdown with a test-only guest.
#include "ocpn_independent.h"
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
static int32_t OCPN_CALL wait_for_stop(const OcpnSeriesRequest* request,
                                       const OcpnSeriesSink* sink) {
  const auto marker = std::string(request->data_path) + ".test";
  std::ofstream(marker) << "worker entered";
  for (int i = 0; i < 1000; ++i) {
    if (sink->cancelled(sink->context)) {
      std::ofstream(marker) << "worker drained";
      return OCPN_CANCELLED;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return OCPN_FAILED;
}
extern "C" OCPN_EXPORT const OcpnNativePlugin* OCPN_CALL
ocpn_native_query_v1(uint32_t abi) {
  static const OcpnNativePlugin test = {sizeof test,
                                        OCPN_NATIVE_ABI,
                                        OCPN_SERIES_V1,
                                        "PendingTest",
                                        "Test-only cancellable operation",
                                        wait_for_stop};
  return abi == OCPN_NATIVE_ABI ? &test : nullptr;
}
