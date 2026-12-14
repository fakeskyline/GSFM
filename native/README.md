# Native GSFM core

The Android shell uses Kotlin for lifecycle, UI and document access, Java for the JNI boundary, and portable C/C++ for GoldSrc data and rendering.

## Implemented foundations

- `include/gsfm/studio.h`: independently defined GoldSrc Studio v10 data structures and loader API.
- `src/common/mod_studio.c`: IDST/version/length validation, bounded table access, bone/controller records, bodypart/model/mesh records, indexed texture and RGB palette access, and skin-family lookup.
- `src/common/model.c`: fixed-capacity model handle registry. The registry stores non-owning views; the source byte buffer must outlive each registered entry.
- `include/gsfm/ref_api.h` and `src/ref/gl/gl_studio.c`: renderer API boundary and GLES2 draw path for normalized indexed studio meshes.
- `include/gsfm/scene.h` and `src/scene/scene.c`: scene object data, camera/light data, sorted keyframes, and interpolated transform evaluation.
- `src/goldsrc_mdl.cpp`: an additional bounds-checked diagnostic parser retained for native inspection tests.
- `src/jni_bridge.cpp`: Android JNI entry points.

## Import status

The importer now validates and exposes header-level records, skeletal metadata, bodypart/model/mesh descriptors, skin families, and indexed texture palettes. It does **not yet** decode Studio triangle command streams into complete mesh buffers, evaluate animation RLE channels into bone matrices, or resolve external sequence-group and companion texture files. Those are required before claiming complete MDL playback.

The scene core stores real object transforms and frame-keyed animation tracks. The Android UI and playback/export controls still need to be connected to that core. The GLES2 studio renderer accepts normalized vertex/index buffers; it does not yet receive geometry from the MDL loader.

## Build

CMake builds the native C11/C++17 library for Android ARM64, ARMv7 and x86_64. GitHub Actions installs the Android platform, NDK and CMake, builds `assembleDebug`, and uploads the APK artifact.

## Compatibility and licensing

The parser is an original implementation based on the public GoldSrc Studio v10 layout. Xash3D FWGS is an architectural and compatibility reference; no Xash3D source implementation is copied into this project. Review upstream file-level notices and licensing before considering any code reuse.
