# Migrating a calculation plugin

Start with one calculation whose inputs, errors and reference output can be specified without a chart window. Preserve a working conventional build and publish nothing during the experiment.

## Choose the right boundary

1. List every OpenCPN and GUI call. Keep the data reader, scientific code and tests in the existing project. For zOfflineTides, [CMake](zOfflineTides/CMakeLists.txt) selects the original prediction, timezone, model and package sources. No parallel tide algorithm is maintained. The independent module and reference binary compile against the same implementation. That comparison detects integration differences, not common engine errors.
2. Try the [standalone SDK](sdk/README.md) first. Build independent/sdk directly or use CMake install with a fresh local prefix to create the standalone SDK. The C example demonstrates an identity, lifecycle and bounded position calculation. The public header is the only API dependency.
3. Give the new plugin its own stable ASCII name and a matching filename such as `zPosition.ocpnmod`. Keep the legacy name and preferences untouched. Use the extended descriptor for version and startup hooks. Use a service only if its input and output already fit. If it does not fit, sketch a small data operation and test a second consumer before expanding the contract.
4. For C++ use C linkage on the query export and catch every exception inside the module. Use the platform's default C packing and the SDK calling convention. Keep all allocations on their original side. A series guest receives borrowed inputs and callbacks on a worker. Check for cancellation before and after potentially expensive stages. Copy needed output into the sink immediately. A position callback runs on the GUI thread and must be fast.
5. Treat every missing datum, stale fix, invalid range, masked cell and failed file load explicitly. Preserve source ID, quality, timestamps and units. zOfflineTides offers a fixed 48-hour window starting at a chosen UTC minute. It cannot substitute for other OfflineTides features such as native tide comparison, named timezone and selected local calendar-day views or chart-specific safety decisions.
6. Build once per supported platform, architecture and runtime baseline. Save the binary, hash, compiler, dependency closure, service requirements and reference outputs. Avoid GUI dependencies in transitively linked libraries. Repeat the host matrix against the original file after every toolkit change.

## Installation in disposable test profiles

- Conventional bridge users install the matching API 1.18 adapter in a test plugin directory. Stage trusted modules in the test profile's `independent-preview` folder before startup and use Independent Host preferences. The override key is `/Independent/PreviewDirectory`. Use separate folders per architecture. The manager sees one adapter.
- Integrated users configure OpenCPN with `OCPN_USE_INDEPENDENT_PLUGINS=ON`. Import a trusted .ocpnmod through Options → Plugins → Import plugin. Enable the new row. Disable before importing the same ID to replace it. Select the row to uninstall. Keep data under the paths provided by the host. Recover from repeated activation trouble using the OpenCPN safe-mode switch `-s`, then move the offending file out of the disposable profile while the app is closed.
- The staged demo pre-stages known test modules and settings. Its empty mode leaves the input file under the printed app/import directory. Every launch starts fresh by design. The launcher is for the test suite, not persistent deployment.

## Additional platform qualification

**Windows x64, unexecuted.** Use a disposable test VM with no production user profile, two matched x64 OpenCPN trees, Visual Studio developer PowerShell, CMake, Ninja, wx development libraries and a vcpkg toolchain with jsoncpp, libsodium and zstd for x64-windows-static-md. Use a new PowerShell process because the script isolates user folders for that process. Example arguments are placeholders.

```powershell
.\independent\tools\validate-windows.ps1 -Tides C:\test\tides `
  -Toolchain C:\test\vcpkg\scripts\buildsystems\vcpkg.cmake -Output C:\test\new-run `
  -WxRoot @('C:\test\wx32','C:\test\wx34') `
  -WxLib @('C:\test\wx32\lib\vc_x64_dll','C:\test\wx34\lib\vc_x64_dll') `
  -Api @('C:\test\old\include','C:\test\new\include') `
  -ImportLibrary @('C:\test\old\opencpn.lib','C:\test\new\opencpn.lib')
```

This prepares the modules, checks direct imports and runs non-GUI contract tests against two adapters. Check transitive DLL resolution separately. Build the core twice for each source/toolkit pair using the normal matching OpenCPN build process with the feature off and on. Keep the retained guest and test copies outside release installation paths. Use separate disposable VM snapshots per run. Before launching, confirm executable, app data, registry/user profile isolation and plugin paths. Verify logged locations and Get-FileHash after activation. Compare canonical output, then repeat the Linux matrix manually including replacement of a previously loaded DLL, safe mode, restart and cancellation. Windows file locking, non-ASCII paths, CRT choice, exports and package import remain qualification gates.

**macOS, unexecuted.** Use a clean test account in a disposable VM for each CPU and wx combination. Configure the SDK and tide targets with Ninja, the native compiler and the matching pkg-config dependencies, then run CTest. Pass the wx-config and API include paths to the host as in build-linux.sh. Retain the .ocpnmod and compare `shasum -a 256` at runtime. Inspect dependency closure with `otool -L`. Check bundle layout, dynamic lookup, code signing, library validation and quarantine requirements with a signed test app. Repeat import, activation, update, removal and shutdown in both host configurations before claiming support.

No non-Linux UI launcher or release signing pipeline is included. Do not install an unsigned preview on a live navigation machine.
