#include "gsfm/goldsrc_mdl.h"
#include "gsfm/studio.h"
#include "gsfm/scene.h"

#include <jni.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

extern "C" JNIEXPORT jstring JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_inspectMdl(
        JNIEnv* env, jclass, jbyteArray fileBytes) {
    if (fileBytes == nullptr) return env->NewStringUTF("No model file selected");
    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 64 * 1024 * 1024)
        return env->NewStringUTF("Invalid file size (limit: 64 MiB)");

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    env->GetByteArrayRegion(fileBytes, 0, length, reinterpret_cast<jbyte*>(bytes.data()));
    if (env->ExceptionCheck()) return nullptr;

    GsfmStudioView view{};
    char error[160]{};
    if (!gsfm_studio_open(bytes.data(), bytes.size(), &view, error, sizeof(error)))
        return env->NewStringUTF(error);

    const GsfmStudioHeader& header = *view.header;
    int validBones = 0;
    int validTextures = 0;
    for (int32_t i = 0; i < header.num_bones; ++i) {
        GsfmStudioBone bone{};
        if (gsfm_studio_get_bone(&view, i, &bone)) ++validBones;
    }
    for (int32_t i = 0; i < header.num_textures; ++i) {
        GsfmStudioTextureInfo texture{};
        if (gsfm_studio_get_texture(&view, i, &texture)) ++validTextures;
    }
    const std::string report =
        "GoldSrc Studio MDL v10\\n" + std::string(header.name, strnlen(header.name, sizeof(header.name))) +
        "\\nBones: " + std::to_string(validBones) +
        "  |  Sequences: " + std::to_string(header.num_sequences) +
        "\\nTextures: " + std::to_string(validTextures) +
        "  |  Skin families: " + std::to_string(header.num_skin_families) +
        "\\nBody parts: " + std::to_string(header.num_body_parts) +
        "  |  Controllers: " + std::to_string(header.num_bone_controllers) +
        "\\nMDL tables validated; texture palettes checked.";
    return env->NewStringUTF(report.c_str());
}


namespace {
GsfmScene gScene{};
bool gSceneReady = false;

void EnsureScene() {
    if (!gSceneReady) {
        gsfm_scene_init(&gScene, 24, 240);
        gSceneReady = true;
    }
}

bool ReadTransform(JNIEnv* env, jfloatArray values, GsfmTransform& transform) {
    if (values == nullptr || env->GetArrayLength(values) < 9) return false;
    jfloat raw[9]{};
    env->GetFloatArrayRegion(values, 0, 9, raw);
    if (env->ExceptionCheck()) return false;
    for (int i = 0; i < 3; ++i) {
        transform.position[i] = raw[i];
        transform.rotation[i] = raw[i + 3];
        transform.scale[i] = raw[i + 6];
    }
    return true;
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSceneReset(JNIEnv*, jclass, jint fps, jint duration) {
    gsfm_scene_init(&gScene, static_cast<int32_t>(fps), static_cast<int32_t>(duration));
    gSceneReady = true;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSceneAddObject(JNIEnv*, jclass, jint type) {
    EnsureScene();
    return static_cast<jint>(gsfm_scene_add_object(&gScene, static_cast<int32_t>(type)));
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSceneSetTransform(
        JNIEnv* env, jclass, jint objectId, jfloatArray values) {
    EnsureScene();
    GsfmTransform transform{};
    if (!ReadTransform(env, values, transform)) return JNI_FALSE;
    return gsfm_scene_set_transform(&gScene, static_cast<uint32_t>(objectId), &transform)
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSceneAddKeyframe(
        JNIEnv* env, jclass, jint objectId, jint frame, jfloatArray values) {
    EnsureScene();
    GsfmTransform transform{};
    if (!ReadTransform(env, values, transform)) return JNI_FALSE;
    return gsfm_scene_add_keyframe(&gScene, static_cast<uint32_t>(objectId),
                                   static_cast<int32_t>(frame), &transform)
        ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSceneGetTransform(
        JNIEnv* env, jclass, jint objectId, jfloat frame) {
    EnsureScene();
    GsfmTransform transform{};
    if (!gsfm_scene_evaluate(&gScene, static_cast<uint32_t>(objectId), frame, &transform))
        return nullptr;
    const jfloat raw[9] = {
        transform.position[0], transform.position[1], transform.position[2],
        transform.rotation[0], transform.rotation[1], transform.rotation[2],
        transform.scale[0], transform.scale[1], transform.scale[2]
    };
    jfloatArray result = env->NewFloatArray(9);
    if (result != nullptr) env->SetFloatArrayRegion(result, 0, 9, raw);
    return result;
}

extern "C" void GSFM_ViewportCreate();
extern "C" void GSFM_ViewportResize(int width, int height);
extern "C" void GSFM_ViewportDraw();
extern "C" void GSFM_ViewportOrbit(float dx, float dy);
extern "C" void GSFM_ViewportSetActors(int count);\nextern "C" void GSFM_ViewportSetActorPosition(int index, float x, float y, float z);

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
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetActorPosition(
        JNIEnv*, jclass, jint index, jfloat x, jfloat y, jfloat z) {
    GSFM_ViewportSetActorPosition(static_cast<int>(index),
                                  static_cast<float>(x), static_cast<float>(y),
                                  static_cast<float>(z));
}
