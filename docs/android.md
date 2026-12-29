# Android evidence

[Project](../README.md) · [Device measurements](../bench/ARCHIVE.md#android) · [Kotlin fixture](../ui/template/src/) · [C++ sampler](../src/pixels.cpp)

## Compact screen comparison

<table>
<tr><th>Seeded defects</th><th>Corrected layout</th></tr>
<tr><td align="center"><img src="../art/before.png" width="270" alt="Compact screen with clipped labels and small buttons"></td><td align="center"><img src="../art/after.png" width="270" alt="The same synthetic route list with larger touch targets and readable labels"></td></tr>
</table>

The Russian labels belong to the original synthetic test. Retaining the source pixels makes the checks reproducible. The image pair is a visual regression fixture, separate from the main project benchmark.

## How the interaction worked

A dedicated Android emulator ran a synthetic parcel list. The local Qwen4 endpoint received the current screenshot and a numbered view of the available controls. It could request tap, focused text entry, keyboard dismissal, scrolling or completion. The host converted a valid operation to a specific input action using [target geometry](../ui/geometry.cpp).

Before dispatch, the private device driver checked the emulator identity, foreground package, current view fingerprint, bounds and focus. A stale observation required a new capture. The model never received general ADB or shell access. During one run the action process was killed immediately after a save. The host examined the fixture's persisted state against a previously recorded intent and reconciled the write before proceeding.

A separate probe sent seven screenshots without the tree or expected labels. It tested the title, truncation and wrapping of one visible label. Interactive actions and screenshot probes used thinking off. The final two flows are retests after fixes to focus handling and stale geometry. Earlier failures are retained in the scorecard.

## What was measured

* A compact, regular and roomy layout were exercised with font scales of 1.4, 1.0 and 1.25. Two builds let the checker distinguish known faults from a reference implementation.
* The app exposes view bounds, clipping, ellipses, text metrics and visible regions. The host compares those readings to accessibility geometry. A separate [layout audit](../ui/geometry.cpp) checks visible hit areas, overlap, offscreen elements and clipped labels. A boundary inside a scroll container has special handling.
* The native sampler checks for foreground pixels and estimates text contrast. The local checks use a 48 dp target rule and a 4.5 contrast threshold. These samples do not certify every pixel or the application's accessibility.
* A scrolling control tests whether geometry has been refreshed after movement. A successful state change alone does not clear a visual failure.

## Reproduce the frame check

```sh
# Build the native tools with PROOFLOOP_PIXELS enabled first.
ctest --test-dir build -R geometry --output-on-failure
build/bin/proofview art/after
```

This replays two PNGs, verifies their digests and dimensions against the included measurement files, checks the recorded layout decisions and exercises target selection. The example runs without ADB or a device. These are screen captures of the supplied fixture.

## Build the fixture

Point `ANDROID_HOME` to a local Android SDK with platform 36 and build-tools 36.0.0, `JAVA_HOME` to JDK 21, and `KOTLIN_HOME` to a Kotlin 2.2 distribution. Run the optional fixture builder from the source root. It replaces the `LAB_FAULTS` marker separately in two temporary copies and verifies both unsigned APKs in `build/android/`. There is no signing, installation or emulator launch.

```sh
cmake --build build --target fixture-apk
build/fixture-apk
```

The public package includes the application, action validator, geometry audit and replay. It excludes machine-specific ADB routing, signing material and private emulator management. The lab wrote both app variants. Qwen4 navigated and inspected the app. No result here demonstrates autonomous Android implementation, an iOS Simulator run or general visual design judgment.
