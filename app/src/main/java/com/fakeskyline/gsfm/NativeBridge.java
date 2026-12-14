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
}
