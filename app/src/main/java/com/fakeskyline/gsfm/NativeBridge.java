package com.fakeskyline.gsfm;

/** JNI boundary between the Android UI and the native GoldSrc asset pipeline. */
public final class NativeBridge {
    static {
        System.loadLibrary("gsfm_native");
    }

    private NativeBridge() {}

    /**
     * Inspects a GoldSrc Studio MDL v10 file and returns a concise diagnostic.
     * The native parser validates all top-level offsets before reading tables.
     */
    public static native String inspectMdl(byte[] fileBytes);
    public static native void nativeSceneReset(int fps, int durationFrames);\n    public static native int nativeSceneAddObject(int type);\n    public static native boolean nativeSceneSetTransform(int objectId, float[] transform);\n    public static native boolean nativeSceneAddKeyframe(int objectId, int frame, float[] transform);\n    public static native float[] nativeSceneGetTransform(int objectId, float frame);\n    public static native void nativeViewportCreate();
    public static native void nativeViewportResize(int width, int height);
    public static native void nativeViewportDraw();
    public static native void nativeViewportOrbit(float dx, float dy);
    public static native void nativeViewportSetActors(int count);
}
