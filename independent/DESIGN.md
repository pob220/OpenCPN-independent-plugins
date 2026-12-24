# One Plugin Manager, two native loading paths

The useful boundary is the calculation and its input and output data. Keep the windows, chart state and UI events in OpenCPN. A guest can use C++ internally and still export just a C function. A new wxWidgets version then changes the host build, while the guest's compatibility depends on the operating system, processor, calling convention, runtime libraries and negotiated service.

```mermaid
flowchart TB
    PM[OpenCPN Plugin Manager] --> L[Existing conventional loader]
    L --> O[OfflineTides and other conventional plugins]
    L --> A[Independent Host adapter]
    PM -->|optional build flag| I[One built-in proxy per module]
    A --> H[Shared host code]
    I --> H
    H --> N[Host-owned windows, position sources and settings]
    H --> B[Versioned C query and service tables]
    B --> T[zOfflineTides]
    B --> P[zPosition]
    T --> E[Original OfflineTides prediction sources]
    N -. shared data model proposed .-> W[Optional Wasm bindings and permissions]
    W -.-> R[Portable Runtime Plugins]
```

## What crosses the boundary

The [header](../include/ocpn_independent.h) is the entire guest-facing API. The host requests ABI 1 through `ocpn_native_query_v1`. The guest returns an immutable descriptor or null. Exact ABI, minimum size, required service, callback completeness and identity are checked. The descriptor belongs to the loaded library. Extended descriptors begin with the old descriptor. zOfflineTides uses the old prefix and zPosition demonstrates the extension. Hosts can accept a shorter known prefix and ignore unrecognised suffixes. A new incompatible layout requires a new negotiation path. Retain old binaries in CI as long as the corresponding contract is supported.

The service field chooses one of two interfaces. The optional activation receives supported service bits and the module's own data and resource paths. Native strings are borrowed NUL-terminated UTF-8, times are Unix seconds in UTC, coordinates are WGS84 decimal degrees and heights are metres with an explicit reference phrase. Compilers must agree on platform C ABI, packing and pointer width. No wx, STL, exceptions, cross-library deletion or C++ virtual dispatch crosses this boundary.

| Service | Host responsibility | Example |
| --- | --- | --- |
| Position | Offer manual, chart cursor, last fix and waypoint or mark inputs. Call a fast bounded function with a 512-byte output buffer. | zPosition converts a point to a six-character Maidenhead locator. |
| Series | Collect a data path, point, UTC start and datum request. Run a calculation off the GUI thread. Collect ordered points, events, source, quality and reference. Draw a graph and event list. | zOfflineTides reads an authenticated .xtdt via the existing prediction engine and requires a complete 48-hour curve. |

The position selection, actions, preferences and lifecycle are shared. The series form still knows about tides and its ten-minute sampling convention. The guest rejects anything other than 289 samples. The collector enforces finite heights, increasing timestamps within each list, 4,096 elements per list, at least two samples and a nonempty datum. It cannot certify the physics or provenance of arbitrary guest output. The status line shows busy or cancelled, without a numerical completion percentage. Input is always UTC. Local display uses the host timezone with numeric offset. The last received fix may be stale.

## Integration and lifetime

1. The adapter has one conventional row. Its Preferences control the individual modules found at startup in `independent-preview`. New modules start disabled. The demonstration explicitly enables its known copies. The built-in host instead discovers valid filenames under the application's private `independent` directory and adds individual proxies to the normal plugin list. The GUI supplies a factory to the model. No module is executed simply to list a disabled entry.
2. The built-in option defaults off. It adds the shared host sources only when enabled. Conventional scanning, legacy factories, dependency checks and archive import remain in use. Some internal list and panel plumbing, including a discriminator defaulting to false, is shared even in the disabled build. The proxies implement OpenCPN's API 1.18 internally. No guest includes that header.
3. The module ID is the filename stem. Discovery skips case-insensitive collisions in the current list. Legacy catalogue metadata is excluded for independent entries. Do not stage the same ID through both paths in one profile. The adapter and built-in mechanism have different activation keys but share the settings namespace.
4. Activation checks the descriptor and optional paired activate/deactivate hooks before adding a toolbar tool. Failed activation releases the library and leaves the module inactive. A failed activate hook must release its own partial state. Core uses a per-ID load stamp around initialization and skips independent discovery in safe mode. A crash elsewhere in native code can still bring down the process.
5. GUI calls, preferences and lifecycle stay on the UI thread. A series worker owns its path copy and borrows its sink only for the call. An atomic flag cancels work. The guest checks between loading, prediction and emission. A 40 ms wx timer polls the future. Changing inputs cancels the outstanding request and clears old output. Closing hides and cancels. Destruction stops the timer and waits. The dialog is destroyed before its module. Successful activation has a matching teardown, then the native library is released. A non-cooperative guest or blocking I/O can delay shutdown.
6. Plugin Manager accepts a local `.ocpnmod` through Import. Confirming trust allows the OS to run library initializers, even during validation. A temporary file in the destination is checked for service and ID before rename. Installation leaves the module disabled. To update, disable the existing ID and import its replacement. Removal disables first and deletes the library and activation key. Preferences and data remain for a reinstall. There is no managed rollback, signature verification, network update or automatic version comparison. Carry a known-good copy when testing updates.

## Packaging and portability

The legacy adapter is still a wx-specific binary with the conventional plugin suffix. The local adapter archives have a metadata.xml and a conventional library payload. The separate JSON catalogue describes native module kind, ID, version, OS, CPU, runtime target, service, dependencies and SHA-256. It is a proposal and an inventory. The running manager imports actual libraries and does not consume this index. Checksums establish file identity against a trusted reference. They do not authenticate the publisher. A public catalogue needs a reviewed trust model, compatibility matching, upgrade rules, data migrations and handling of bundled resources.

[Portable Runtime Plugins](https://github.com/pob220/OpenCPN-portable-plugin-runtime/blob/main/portable-runtime/README.md) uses a typed component boundary and optional runtime. Its host can adapt services such as vessel position to a WIT record. The local conventional runtime-host project also supplies a useful comparison to the adapter approach. Keep one implementation of the position resolver and presentation model. Copy scalar fields into a C request or a WIT value after enforcing that runtime's permissions. Use explicit unavailable, timestamp and source fields before generalising to a live fix. A Wasm guest needs bounded memory, execution budgets, explicit capabilities and mediated file access. Native plugins are fully trusted in-process code. A directory convention offers no sandbox.

The SDK test compiles the same locator into C and a plain Wasm module. A Node host provides two coordinate imports. The equality test exercises the data semantics. Connecting the production WIT world, Wasmtime lifecycle and OpenCPN position resolver remains a separate project.

## Scope decision

Keep complex chart providers, bespoke rendering, chart editing and high-frequency callbacks conventional while evaluating this interface. Require a concrete consumer before adding menu trees, generalised tables, route mutation, chart overlays or plugin messaging. Try one read-only route snapshot or bounded drawing list next. Review accessibility, localisation, invalid data, busy-state latency, stable identities and resource ownership before committing to long-term ABI support.
