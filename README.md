# GSFM — GoldSource Film Maker

GSFM is a native Android 3D scene and animation editor focused on **GoldSrc / GoldSource assets**. It is not a Source Engine tool and does not target Source model files.

“Film Maker” describes the filmmaking workflow (staging scenes, animating actors, placing cameras, and rendering shots). “GoldSource” identifies the engine family and asset formats the editor is built around.

## Current prototype

- Kotlin Android shell and touch-first controls.
- Java JNI bridge for the native engine.
- C++ OpenGL ES 2.0 viewport renderer.
- C++ GoldSrc Studio MDL v10 header inspector with bounds-checked table validation.
- Android document picker for importing MDL files.
- GitHub Actions builds a debug APK for ARM and x86_64 Android targets.

The current MDL importer validates file identity, version, declared size, and top-level bone/controller/sequence/texture/body-part/attachment tables. It does not yet decode mesh geometry, indexed palettes, animation RLE streams, or evaluate skeletons.

## Architecture

See [ARCHITECTURE.md](ARCHITECTURE.md) for the Xash3D-informed subsystem layout and licensing notes.

The implementation is split by responsibility:
- **Kotlin** — Android activity, touch UI, timeline controls, document picker.
- **Java** — stable JNI entry point between Android and native code.
- **C++** — scene viewport, binary asset parsing, model data, animation evaluation, scene runtime.
- **CMake / NDK** — native Android build.
- **Gradle / GitHub Actions** — APK packaging and CI.

## Build

Open the repository in Android Studio or run:

    gradle assembleDebug

APK output: app/build/outputs/apk/debug/app-debug.apk

Pushes to main trigger an Android debug build. Download the GSFM-debug-apk artifact from the Actions run.

## Technical references

- [Xash3D FWGS engine](https://github.com/FWGS/xash3d-fwgs)
- [Xash3D model loader](https://github.com/FWGS/xash3d-fwgs/tree/master/engine/common)
- [Xash3D Studio model renderer](https://github.com/FWGS/xash3d-fwgs/blob/master/ref/gl/gl_studio.c)
- [Xash3D renderer API](https://github.com/FWGS/xash3d-fwgs/blob/master/engine/ref_api.h)
- [GoldSrc Studio MDL v10 format overview](https://old-file-viewer.bobpritchett.com/docs/half-life-goldsrc-models-format)
- [Android NDK CMake guide](https://developer.android.com/studio/projects/configure-cmake)