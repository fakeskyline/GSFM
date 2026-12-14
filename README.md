# GSFM — GoldSource Film Maker

A mobile-first 3D scene and animation editor for Android, inspired by the scene-based filmmaking workflow of Source Filmmaker.

## Current prototype (0.1.0)

- Android app scaffold (Kotlin, OpenGL ES 2.0).
- Interactive 3D viewport with orbit controls, grid, axes, and primitive actor placeholders.
- Add-actor control and timeline/keyframe markers.
- Local scene-state persistence.
- GitHub Actions workflow that builds and uploads a debug APK.

## Roadmap

1. Scene graph, object selection, transform gizmos, and project files.
2. Real keyframe tracks, interpolation, playback, and camera animation.
3. GoldSrc Studio MDL v10 importer (mesh, indexed textures, bones, sequences, controllers, bodygroups).
4. Material and lighting controls, audio tracks, and final video export.
5. Touch-first animation-set and graph-editor workflows.

## Architecture

GSFM is not a port of Valve's Source engine or Source Filmmaker. SFM's workflow combines a real-time scene set, actors, props, lights, cameras, animation controls, a timeline, and movie output. GSFM will implement a native Android workflow around those concepts. GoldSrc MDL v10 is a different legacy format from Source Engine models, so its importer will be a dedicated module.

The first prototype uses OpenGL ES 2.0 to keep the renderer compatible with a broad range of Android devices. A later renderer can move to Filament when the project needs richer materials and lighting.

## Build

Run `gradle assembleDebug` from the repository root. The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.

Every push to `main` and every manual workflow run triggers a GitHub Actions build. Download the `GSFM-debug-apk` artifact from the workflow run.

## References

- [Valve: Source Filmmaker FAQ](https://www.sourcefilmmaker.com/faq/)
- [GoldSrc MDL format notes](https://github.com/skyrim/hlviewer.js/blob/master/docs/MDL_Format.md)
- [Google Filament documentation](https://google.github.io/filament/)