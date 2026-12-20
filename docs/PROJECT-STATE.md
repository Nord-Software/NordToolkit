# Nord Toolkit: current SDKs and validation

Nord Toolkit is the C++20/Skia UI foundation for Nord Software. The shared
layer provides rendering, layout, text, reusable controls, SoftGlass styling
and the interactive Gallery. The platform backends are not interchangeable.

| Target | How to use it | Status |
| --- | --- | --- |
| Independent NordOS | Stage the pinned SDK with Forge and build with the independent launcher | Used by the native desktop and first-party apps |
| Debian 13 AMD64 | Install the portable SDL3 SDK package | 1.0 Preview 1 published |
| Windows x64 | Use the portable SDL3 SDK installer | 1.0 Preview 1 published |
| macOS Intel, Apple Silicon, Universal 2 | Use the corresponding portable SDL3 disk image | 1.0 Preview 1 published; not notarized |

Use the [published installers and checksums](https://github.com/serjykalstryke/NordToolkit/releases/tag/v1.0-preview1)
or the [NordOS Forge guide](https://github.com/serjykalstryke/NordOS/blob/main/docs/DEVELOPMENT.md).
The [December SDL3 experiments](SDL3-PORTABILITY.md) describe historical test
coverage. Published installers do not imply a stable ABI, parity across all
platforms, or the availability of Windows or macOS app compatibility in NordOS.
