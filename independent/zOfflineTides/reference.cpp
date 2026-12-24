// Produce the expected output by calling the original engine directly.
#include <chrono>
#include <iomanip>
#include <iostream>

#include "environmental_grib/platform.h"
#include "xtidal_prediction.h"

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  xtidal::PredictionService engine;
  engine.Load(environmental_grib::PathFromUtf8(argv[1]));
  const xtidal::TimePoint start{std::chrono::seconds(1798106280)};
  auto curve = engine.PredictHeightCurve(
      53, -3, start, std::chrono::hours(48), std::chrono::minutes(10),
      xtidal::HeightReference::kModelMeanSeaLevel);
  const auto events = engine.FindHeightEvents(curve);
  if (curve.samples.size() != 289 || events.empty()) return 1;
  std::cout << std::setprecision(17) << engine.package().package_id << '\n'
            << xtidal::HeightReferencePhrase(curve) << '\n'
            << (curve.quality ? xtidal::HeightSupportDescription(*curve.quality)
                              : "Quality unknown")
            << '\n';
  for (const auto& point : curve.samples)
    std::cout << point.time.time_since_epoch().count() << ' ' << point.height_m
              << '\n';
  for (const auto& point : events)
    std::cout << point.time.time_since_epoch().count() << ' ' << point.height_m
              << (point.type == xtidal::HeightEventType::kHighWater ? " HW"
                                                                    : " LW")
              << '\n';
}
