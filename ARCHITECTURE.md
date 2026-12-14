# GSFM architecture

## Product boundary

GSFM is a filmmaking/editor application for the **GoldSrc (GoldSource) asset ecosystem**. The word “Film Maker” describes the task; it does not mean the Source Engine, Source Filmmaker, or Source model format.

The target is the GoldSrc family of assets and runtime conventions: Studio MDL v10 models, skeletal animation sequences, bodygroups, skin families, attachments, sprites, WAD textures, and BSP maps. Source Engine model formats and Source animation systems are out of scope unless a separate importer is explicitly added in the future.

## What we learned from Xash3D FWGS

Xash3D FWGS is a cross-platform GoldSrc-compatible engine, not merely a model viewer. Its source tree separates important responsibilities:

| Xash3D area | Responsibility | GSFM equivalent |
|---|---|---|
| engine/common/model.c | Model registry and shared loading lifecycle | native/src/common/model.c |
| engine/common/mod_studio.c | GoldSrc Studio model loading and data preparation | native/src/common/mod_studio.c |
| engine/studio.h | Studio v10 data structures and limits | native/include/gsfm/studio.h |
| ref/gl/gl_studio.c | Studio model rendering | native/src/ref/gl/gl_studio.c |
| engine/ref_api.h | Renderer boundary/API | native/include/gsfm/ref_api.h |
| Xash virtual filesystem | Game/mod asset lookup and package handling | native/src/vfs/ |
| Android platform layer | Android integration and input | Kotlin/Java app shell + JNI |

Xash3D's renderer is separated behind a renderer API; the engine can use different rendering implementations. Its model subsystem also distinguishes model registration/loading from Studio model decoding and the renderer's job of drawing decoded data. GSFM should preserve that separation rather than putting parsing, scene state, and OpenGL calls in one class.

Useful source locations:
- engine/common/model.c
- engine/common/mod_studio.c
- engine/studio.h
- ref/gl/gl_studio.c
- engine/ref_api.h
- Documentation/development/engine-porting-guide.md

## GSFM layers

### Android application
Kotlin owns lifecycle, touch input, timeline widgets, document picker, and project UI. Java exposes a small stable JNI bridge. Android-specific APIs stay outside the portable C++ core.

### Native core (C++)
- **Asset formats:** safe binary readers for MDL, SPR, BSP, WAD and sequence-group data.
- **Asset database:** handles, dependencies, external texture companions, caching, and resource lifetime.
- **Scene:** actors, props, lights, cameras, transforms, groups and selection.
- **Animation:** bone hierarchy, controllers, sequence sampling, interpolation, pose tracks and keyframes.
- **Renderer:** viewport API independent of model parsing and scene editing.
- **Project I/O:** portable scene files and media references.

### Renderer
The initial backend is OpenGL ES 2.0 for compatibility. Renderer code must consume normalized GSFM scene/model data, not parse GoldSrc files directly. This makes a later GLES3/Vulkan backend possible without rewriting the importer or animation system.

## GoldSrc MDL v10 import pipeline

1. Read bytes through Android's Storage Access Framework.
2. Validate the IDST signature, version 10, declared file length, and every offset/count pair.
3. Decode header tables: bones, controllers, hitboxes, sequences, sequence groups, textures, skin families, bodyparts, attachments.
4. Decode bodypart/model/mesh records and triangle command streams.
5. Decode indexed texture pixels and 256-color palettes; resolve skin-family texture references.
6. Decode animation RLE channels and sequence-group files.
7. Evaluate local bone transforms and hierarchy for the requested sequence/frame.
8. Upload normalized vertex/index/texture data to the renderer.

External texture files (commonly _T.mdl) and sequence-group files must be resolved as model dependencies rather than silently ignored.

## Licensing and source reuse

Xash3D FWGS is GPL-3.0-or-later; its repository also contains headers and materials with separate upstream notices. The Studio header in particular carries Valve/Id Software restrictions. Therefore GSFM currently uses Xash3D as an architectural and compatibility reference and uses independently written format-validation code. Do not copy Xash implementation files or vendor the engine without a deliberate license and dependency review.

GoldSrc format compatibility does not require embedding the Xash3D game engine. GSFM is an editor/runtime of its own, and should implement only the asset and scene functionality it needs.

## Current implementation status

The repository now contains the initial native equivalents of the requested Xash3D subsystem boundaries:

- `common/model.c`: model-handle registry.
- `common/mod_studio.c` and `studio.h`: bounds-checked Studio v10 tables, skeleton metadata, texture palettes and skin-family lookup.
- `ref/gl/gl_studio.c` and `ref_api.h`: GLES2 studio-mesh drawing interface.
- `scene/scene.c`: scene objects, camera/light data and real frame-indexed transform keyframes with interpolation.

This is a working foundation, not yet a complete SFM replacement. Full triangle-command decoding, animation RLE sampling, bone-matrix evaluation, Android editor wiring and encoded movie export remain unimplemented until they are connected and tested end-to-end.
