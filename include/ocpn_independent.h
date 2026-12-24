/* Experimental OpenCPN native plugin ABI. C and C++ callers, default packing. */
#ifndef OCPN_INDEPENDENT_H
#define OCPN_INDEPENDENT_H

#include <stdint.h>

#ifdef _WIN32
#define OCPN_CALL __cdecl
#define OCPN_EXPORT __declspec(dllexport)
#else
#define OCPN_CALL
#define OCPN_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define OCPN_NATIVE_ABI 1u
#define OCPN_NATIVE_QUERY "ocpn_native_query_v1"
#define OCPN_SERIES_V1 1u
#define OCPN_POSITION_V1 2u
#define OCPN_OK 0
#define OCPN_FAILED 1
#define OCPN_CANCELLED 2

/* The host owns the form, cancellation state and output. All pointers are
 * borrowed until the enclosing call returns. Strings are NUL-terminated UTF-8.
 * No exceptions, allocation transfers, retained callbacks or detached work. */
typedef struct {
  uint32_t size;
  uint32_t chart_datum;
  const char* data_path;
  double latitude_deg;
  double longitude_deg;
  int64_t start_utc; /* Unix seconds */
} OcpnSeriesRequest;

typedef struct {
  uint32_t size;
  void* context;
  int32_t (OCPN_CALL *cancelled)(void*);
  void (OCPN_CALL *describe)(void*, const char* source, const char* datum,
                             const char* quality);
  void (OCPN_CALL *sample)(void*, int64_t utc, double metres);
  void (OCPN_CALL *event)(void*, int64_t utc, double metres, const char* label);
  void (OCPN_CALL *error)(void*, const char* message);
} OcpnSeriesSink;

typedef struct {
  uint32_t size;
  uint32_t abi;
  uint32_t required_service;
  const char* id; /* ASCII module basename, unique within this profile */
  const char* description;
  /* One synchronous worker call at a time. The host discards partial output
   * on failure/cancellation and joins the worker before unloading. */
  int32_t (OCPN_CALL *run)(const OcpnSeriesRequest*, const OcpnSeriesSink*);
} OcpnNativePlugin;

/* Optional revision 1 tail. A descriptor can still end at OcpnNativePlugin.
 * Each service ID is one bit. Hosts must reject unknown required services.
 * Paths and the host table remain borrowed through deactivate. No calls into
 * the guest after deactivate. A failed activate cleans up its own work.
 * One activation per loaded instance. Stateless series modules can omit this. */
typedef struct {
  uint32_t size;
  uint32_t services;
  const char* data_directory;      /* per-ID writable directory */
  const char* resource_directory;  /* optional per-ID resources */
} OcpnNativeHost;

/* Position service: a selected WGS84 point in decimal degrees. Host supplies
 * an output buffer for a short NUL-terminated UTF-8 result. This UI-thread
 * operation must be bounded, without I/O, blocking or retained pointers. */
typedef struct {
  OcpnNativePlugin base; /* base.size covers this whole structure */
  const char* version;
  int32_t (OCPN_CALL *activate)(const OcpnNativeHost*, void** instance);
  void (OCPN_CALL *deactivate)(void* instance);
  int32_t (OCPN_CALL *position)(void* instance, double latitude_deg,
      double longitude_deg, char* output, uint32_t capacity);
} OcpnNativePluginEx;

/* Query returns immutable module-owned storage until unload, or NULL for
 * unsupported host ABI. Check size before reading appended fields. */
typedef const OcpnNativePlugin* (OCPN_CALL *OcpnNativeQuery)(uint32_t host_abi);

#ifdef __cplusplus
}
#endif
#endif
