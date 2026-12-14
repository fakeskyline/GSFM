# Native asset pipeline

GSFM uses a small C++ core for binary asset parsing and future geometry/animation processing. Android UI and document access remain in Kotlin/Java; JNI is the boundary.

## Current module

- `goldsrc_mdl.cpp`: bounds-checked inspection of GoldSrc Studio MDL v10 headers and top-level tables.
- `jni_bridge.cpp`: converts Android byte arrays to the native parser and returns diagnostics.
- `include/gsfm/goldsrc_mdl.h`: platform-independent parser API.

This is an original parser implementation based on the public GoldSrc Studio v10 file layout. It does not copy Xash3D implementation code. Xash3D FWGS is an architectural and compatibility reference; its repository contains code under different licensing terms, so any future code reuse must be reviewed file-by-file before integration.

The current importer validates metadata only. Mesh command streams, indexed texture palettes, skin families, sequence groups, animation RLE streams, bone controllers, and skeletal evaluation are separate upcoming modules.
