# OpenCPN Independent Plugin SDK · experimental ABI 1

This source kit builds with CMake 3.20 and a C compiler. There are no OpenCPN or wxWidgets headers or libraries to install. Use a compiler for the host OS and architecture and default packing.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Import `build/zPosition.ocpnmod` into a test build with the optional host enabled. In the adapter, stage it under `independent-preview` before startup and choose it in Independent Host preferences. Click the green crosshair and enter 53 and -3. Calculate should give IO83ma.

## Write a plugin

Copy the zPosition source and add a target using `independent_module(MyID my_plugin.c)`. Give the descriptor the exact same case-sensitive ID. Use 1–64 ASCII letters, digits, underscores or hyphens. For C++ declare the entry point with C linkage. Return a static descriptor only for supported ABI numbers. No DllMain work, GUI creation, background threads or callbacks after return. Do not propagate exceptions across C.

- ABI 1 uses the original sized prefix for a stateless series guest. Return the total size of the supported descriptor. A host accepts that prefix indefinitely during this experiment. An extended descriptor includes the prefix as its first field. Its version string is independent of the ABI. Older hosts can reject unsupported service IDs.
- Choose exactly one required service. The host advertises its services as bits at activation. The series service takes a path, WGS84 coordinates, UTC Unix seconds and a datum flag. Send a complete 48-hour curve at 600-second steps, sorted labelled high/low events, a source, quality and datum. Emit errors through the sink. The host owns the worker, polls for completion, discards partial results on cancellation and joins before unload. Check cancellation between expensive stages.
- The position service receives one selected WGS84 point and writes a short UTF-8 string into a host-owned buffer. Bound work to a fast calculation. Latitudes and longitudes are degrees. zPosition maps the antimeridian to -180 and assigns +90 to the last grid cell.
- Query and optional activate/deactivate run on the main thread. Import validates the descriptor without activating it. If activation fails, release your own allocations before returning. A successful activation gets one matching deactivation after all work drains. Host and path pointers are valid until then. The host provides per-ID directories beside the module under data/ID and resources/ID. Resources may be absent. The stock forms own settings under /Independent/ID. Arbitrary preferences, HTTP and messaging are outside this revision.
- A native library has full process permissions. Do not accept untrusted libraries or depend on these path conventions for access control. Package runtime dependencies for the actual machine. Keep toolkit imports out of the entire dependency tree.

## Optional WebAssembly comparison

With Clang, wasm-ld and Node installed, run the following from the extracted kit.

```sh
clang --target=wasm32 -nostdlib -O2 -Iinclude -Wl,--no-entry zPosition/position.c -o build/position.wasm
node zPosition/check-wasm.mjs build/position.wasm build/contract
```

The same locator consumes position values through two small Wasm imports. This is a raw Wasm binding exercise. It is not an installable Portable Plugin package.
