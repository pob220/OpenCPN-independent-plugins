# OpenCPN Independent Plugins

**Can a plugin keep working when OpenCPN changes its version of wxWidgets?** This experiment shows one way to do it. OpenCPN draws the windows, buttons and graphs. The plugin supplies the calculations and data.

This repository contains the **complete [OpenCPN 5.14.2](https://github.com/OpenCPN/OpenCPN/releases/tag/Release_5.14.2) source tree with the optional Independent Plugin Host already integrated**. It is an experimental build for developers. Use a separate test profile and synthetic data. Do not use it for navigation.

## What you can try

- **Built-in host** — each independent plugin has its own entry in the existing Plugin Manager. Conventional plugins keep their normal loading path.
- **[Independent Host adapter](independent/host)** — try the same idea on an unchanged OpenCPN build using a conventional plugin compiled for that build.
- **[Independent Plugin SDK](independent/sdk)** — write a plugin against a [small C interface](include/ocpn_independent.h) without installing wxWidgets. [zPosition](independent/sdk/zPosition) converts a position to a Maidenhead locator. [zOfflineTides](independent/zOfflineTides) uses the existing OfflineTides prediction engine.

## Build OpenCPN with the host enabled

Use the usual OpenCPN build prerequisites for your platform. The tested baseline is Linux x86-64 with wxGTK 3.2.12. No patching or separate plugin runtime is required. The CMake option defaults to **OFF**.

```sh
git clone https://github.com/pob220/OpenCPN-independent-plugins.git
cd OpenCPN-independent-plugins
cmake -S . -B build-host -DOCPN_USE_INDEPENDENT_PLUGINS=ON
cmake --build build-host --target opencpn --parallel 4
```

Follow the **[Linux demo instructions](independent/README.md)** to build the two examples, generate test data and run a private copy without installing anything. To try just the SDK with CMake and a C compiler, run these commands from the repository root.

```sh
cmake -S independent/sdk -B build-sdk
cmake --build build-sdk
ctest --test-dir build-sdk --output-on-failure
```

## What worked

On Linux x86-64 the **same zOfflineTides binary** ran with wxGTK 3.2.12 on OpenCPN 5.14.2 and wxGTK 3.4.0 on development builds. Both the adapter and the built-in host were tested. The 289 height samples and eight high/low events in each comparison matched the original engine. Conventional OfflineTides and zOfflineTides also ran side by side.

The scope is one compatible operating system, processor architecture and set of runtime libraries. Windows x64 and macOS still need testing. Native modules have the same permissions as OpenCPN. Only load trusted code. The interface is experimental.

## Review the changes

| Resource | What to look for |
| --- | --- |
| [5.14.2 integration patch](independent/patches/OpenCPN-5.14.2.patch) | All 11 files involved in integrating the host. Already applied here. |
| [Development patch](independent/patches/OpenCPN-295a3e6b0.patch) | For upstream revision `295a3e6b0` only |
| [Design and architecture](independent/DESIGN.md) | Loading, services, settings, shutdown and the proposed relationship to [Portable Runtime Plugins](https://github.com/pob220/OpenCPN-portable-plugin-runtime) |
| [Test report](independent/results.md) | Compatibility, timings, limitations and the distinction between the original experiment and the public rebuild |
| [Migration guide](independent/MIGRATION.md) | What plugin developers can reuse and what still needs qualification |

This is an independent evaluation, separate from official OpenCPN releases. The baseline is a snapshot of [upstream source bd6986a08](https://github.com/OpenCPN/OpenCPN/commit/bd6986a0854d89c662a3d3cab011e629337fcb88). Upstream CI workflows are preserved in `.github/upstream-workflows` to avoid triggering their release and notification jobs. See the original [OpenCPN overview](README), [authors](Authors.adoc) and licence files in this tree. No private checkout, packaged application, chart collection or real tide package is included.
