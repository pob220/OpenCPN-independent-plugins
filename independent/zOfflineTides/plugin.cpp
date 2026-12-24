#include "ocpn_independent.h"

#include <chrono>
#include <exception>

#include "environmental_grib/platform.h"
#include "xtidal_prediction.h"

namespace {
int32_t OCPN_CALL Forecast(const OcpnSeriesRequest* request,
                           const OcpnSeriesSink* sink) noexcept {
  if (!request || request->size < sizeof(*request) || !sink ||
      sink->size < sizeof(*sink) || !request->data_path || !sink->cancelled ||
      !sink->sample || !sink->event || !sink->error || !sink->describe)
    return OCPN_FAILED;
  auto context = sink->context;
  try {
    if (sink->cancelled(context)) return OCPN_CANCELLED;
    xtidal::PredictionService engine;
    auto path = environmental_grib::PathFromUtf8(request->data_path);
    if (path.extension() != ".xtdt") {
      sink->error(context, "Select an OfflineTides .xtdt package");
      return OCPN_FAILED;
    }
    engine.Load(path);
    if (sink->cancelled(context)) return OCPN_CANCELLED;
    const auto reference = request->chart_datum
                               ? xtidal::HeightReference::kChartDatum
                               : xtidal::HeightReference::kModelMeanSeaLevel;
    const xtidal::TimePoint start{std::chrono::seconds(request->start_utc)};
    auto curve = engine.PredictHeightCurve(
        request->latitude_deg, request->longitude_deg, start,
        std::chrono::hours(48), std::chrono::minutes(10), reference);
    if (sink->cancelled(context)) return OCPN_CANCELLED;
    // Never interpolate events or draw across masked data.
    if (curve.samples.size() != 289) {
      sink->error(context, "Incomplete or masked coverage for this position");
      return OCPN_FAILED;
    }
    auto quality = curve.quality ? xtidal::HeightSupportDescription(*curve.quality)
                                 : "Quality unknown";
    const auto& info = engine.package();
    sink->describe(context, info.package_id.c_str(),
                   xtidal::HeightReferencePhrase(curve).c_str(), quality.c_str());
    for (const auto& sample : curve.samples)
      sink->sample(context, sample.time.time_since_epoch().count(), sample.height_m);
    for (const auto& event : engine.FindHeightEvents(curve))
      sink->event(context, event.time.time_since_epoch().count(), event.height_m,
                  event.type == xtidal::HeightEventType::kHighWater ? "HW" : "LW");
    return OCPN_OK;
  } catch (const std::exception& error) {
    sink->error(context, error.what());
  } catch (...) {
    sink->error(context, "OfflineTides prediction failed");
  }
  return OCPN_FAILED;
}
}  // namespace

extern "C" OCPN_EXPORT const OcpnNativePlugin* OCPN_CALL
ocpn_native_query_v1(uint32_t abi) {
  static const OcpnNativePlugin plugin = {
      sizeof(OcpnNativePlugin), OCPN_NATIVE_ABI, OCPN_SERIES_V1,
      "zOfflineTides", "48-hour offline tidal heights and high/low water", Forecast};
  return abi == plugin.abi ? &plugin : nullptr;
}
