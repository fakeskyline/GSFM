#include "gsfm/goldsrc_mdl.h"

#include <jni.h>
#include <cstdint>
#include <string>
#include <vector>

extern "C" JNIEXPORT jstring JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_inspectMdl(
        JNIEnv* env, jclass, jbyteArray fileBytes) {
    if (fileBytes == nullptr) {
        return env->NewStringUTF("No model file selected");
    }

    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 64 * 1024 * 1024) {
        return env->NewStringUTF("Invalid file size (limit: 64 MiB)");
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    env->GetByteArrayRegion(fileBytes, 0, length,
                            reinterpret_cast<jbyte*>(bytes.data()));
    if (env->ExceptionCheck()) return nullptr;

    gsfm::goldsrc::MdlSummary model;
    std::string error;
    if (!gsfm::goldsrc::InspectStudioMdl(bytes.data(), bytes.size(), model, error)) {
        return env->NewStringUTF(error.c_str());
    }

    const std::string report =
        "GoldSrc Studio MDL v10\n" +
        (model.name.empty() ? std::string("Unnamed model") : model.name) +
        "\nBones: " + std::to_string(model.bones) +
        "  |  Sequences: " + std::to_string(model.sequences) +
        "\nTextures: " + std::to_string(model.textures) +
        "  |  Body parts: " + std::to_string(model.bodyParts) +
        "\nHeader validated. Geometry decoding is the next importer stage.";
    return env->NewStringUTF(report.c_str());
}

extern "C" void GSFM_ViewportCreate();
extern "C" void GSFM_ViewportResize(int width, int height);
extern "C" void GSFM_ViewportDraw();
extern "C" void GSFM_ViewportOrbit(float dx, float dy);
extern "C" void GSFM_ViewportSetActors(int count);

extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportCreate(JNIEnv*, jclass) {
    GSFM_ViewportCreate();
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportResize(JNIEnv*, jclass, jint width, jint height) {
    GSFM_ViewportResize(static_cast<int>(width), static_cast<int>(height));
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportDraw(JNIEnv*, jclass) {
    GSFM_ViewportDraw();
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportOrbit(JNIEnv*, jclass, jfloat dx, jfloat dy) {
    GSFM_ViewportOrbit(static_cast<float>(dx), static_cast<float>(dy));
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetActors(JNIEnv*, jclass, jint count) {
    GSFM_ViewportSetActors(static_cast<int>(count));
}
