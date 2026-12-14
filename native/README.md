# Native GSFM core

The Android shell uses Kotlin for lifecycle, UI and document access, Java for the JNI boundary, and portable C/C++ for GoldSrc data, scene state and rendering.

## Implemented native modules

- `include/gsfm/studio.h`: GoldSrc Studio v10 records with layout assertions for the 244-byte header, 112-byte bone and 176-byte sequence descriptor.
- `src/common/mod_studio.c`: safe IDST/version/length checks; bounded table access; bones, controllers, sequences, bodyparts, models and meshes; embedded indexed textures and RGB palettes; skin-family lookup.
- `src/common/geometry.c`: decodes signed triangle-strip and triangle-fan command streams into triangle lists, reads model vertex/normal and bone-index arrays, resolves the selected skin-family texture, and provides CPU skeletal skinning.
- `src/animation/animation.c`: samples GoldSrc six-channel animation RLE for a selected sequence, blend, bone and frame.
- `src/animation/skeleton.c`: builds hierarchical 4x4 bone matrices and rejects invalid/cyclic parent hierarchies.
- `src/common/model.c`: fixed-capacity model handle registry. It stores non-owning views; the source byte buffer must outlive each registered entry.
- `include/gsfm/ref_api.h` and `src/ref/gl/gl_studio.c`: renderer boundary and GLES2 drawing for normalized indexed or expanded studio meshes.
- `include/gsfm/scene.h` and `src/scene/scene.c`: scene objects, camera/light data, sorted frame-keyed transforms and interpolated playback evaluation.
- `src/jni_bridge.cpp`: Android JNI entry points.

## Remaining integration work

The native parsing and evaluation APIs are in place, but the Android viewport does not yet load an MDL into a persistent scene object and pass its decoded geometry, palette texture and animated bone matrices to the GLES renderer. External sequence-group files and companion texture MDLs still need dependency resolution. The timeline and camera/light data structures also need to be connected to the Android editor controls. Movie export still needs an Android frame-capture and encoder pipeline; no completed MP4 export is claimed.

## Build

CMake builds the native C11/C++17 library for Android ARM64, ARMv7 and x86_64. GitHub Actions installs the Android platform, NDK and CMake, builds `assembleDebug`, and uploads the APK artifact.

## Compatibility and licensing

The parser is independently written against the GoldSrc Studio v10 binary layout. Xash3D FWGS is an architectural and compatibility reference; no Xash3D implementation code is copied into this project. Review upstream file-level notices and licensing before considering any code reuse.
