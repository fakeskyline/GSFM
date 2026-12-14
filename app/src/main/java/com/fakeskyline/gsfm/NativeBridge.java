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
    public static native String nativeImportMdl(byte[] fileBytes);
    public static native String nativeImportTextureMdl(byte[] fileBytes);
    public static native String nativeLoadSequenceGroup(int groupIndex, byte[] bytes);
    public static native void nativeSetModelFrame(int frame);
    public static native int nativeGetSkinFamilyCount();
    public static native void nativeSetSkinFamily(int family);
    public static native int nativeGetSequenceCount();
    public static native void nativeSetSequence(int sequence);
    public static native void nativeSceneReset(int fps, int durationFrames);
    public static native int nativeSceneAddObject(int type);
    public static native boolean nativeSceneSetTransform(int objectId, float[] transform);
    public static native boolean nativeSceneAddKeyframe(int objectId, int frame, float[] transform);
    public static native float[] nativeSceneGetTransform(int objectId, float frame);
    public static native void nativeViewportCreate();
    public static native void nativeViewportResize(int width, int height);
    public static native void nativeViewportDraw();
    public static native void nativeViewportOrbit(float dx, float dy);
    public static native void nativeViewportSetActors(int count);
    public static native void nativeViewportSetActorPosition(int index, float x, float y, float z);
    public static native void nativeViewportSetActorTransform(int index, float[] transform);
    public static native void nativeViewportSetActorPrimitive(int index, int type);
    public static native void nativeViewportPanCamera(float dx, float dy);
    public static native void nativeViewportSetQuality(int quality);
    public static native void nativeViewportSetLight(float x,float y,float z,float r,float g,float b,float power);
    public static native void nativeViewportSetSceneCamera(float[] camera,boolean enabled);
    public static native float[] nativeViewportProjectPoint(float x,float y,float z);
}
