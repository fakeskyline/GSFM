#include "gsfm/goldsrc_mdl.h"
#include "gsfm/studio.h"
#include "gsfm/scene.h"
#include "gsfm/geometry.h"
#include "gsfm/animation.h"
#include "gsfm/skeleton.h"

#include <jni.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

extern "C" void GSFM_ViewportSetGeometry(const float* vertices,int vertexCount);
extern "C" void GSFM_ViewportSetTexture(const uint8_t* rgba,int width,int height);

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
std::vector<uint8_t> gImportedModelBytes;
std::vector<std::vector<uint8_t>> gSequenceGroupBytes(256);
int32_t gActiveSequence = 0;
int32_t gActiveSkinFamily = 0;
bool gTextureReady = false;
bool gModelBoundsReady = false;
float gModelCenter[3]{0.f,0.f,0.f};
float gModelScale = 1.f;

void MultiplyMatrix(const float a[16],const float b[16],float out[16]){
 float result[16]{};
 for(int col=0;col<4;col++)for(int row=0;row<4;row++)for(int k=0;k<4;k++)
  result[col*4+row]+=a[k*4+row]*b[col*4+k];
 std::memcpy(out,result,sizeof(result));
}
void InvertRigidMatrix(const float in[16],float out[16]){
 std::fill(out,out+16,0.f);out[15]=1.f;
 for(int col=0;col<3;col++)for(int row=0;row<3;row++)out[col*4+row]=in[row*4+col];
 out[12]=-(out[0]*in[12]+out[4]*in[13]+out[8]*in[14]);
 out[13]=-(out[1]*in[12]+out[5]*in[13]+out[9]*in[14]);
 out[14]=-(out[2]*in[12]+out[6]*in[13]+out[10]*in[14]);
}
void ConvertTexture(const GsfmStudioTextureInfo& texture,std::vector<uint8_t>& rgba){
 if(texture.width<=0||texture.height<=0||texture.width>2048||texture.height>2048)return;
 const size_t count=(size_t)texture.width*(size_t)texture.height;
 rgba.resize(count*4u);
 for(size_t i=0;i<count;i++){
  const uint8_t index=texture.indexed_pixels[i];
  if(index<texture.palette_entries){
   rgba[i*4u]=texture.palette_rgb[(size_t)index*3u];
   rgba[i*4u+1u]=texture.palette_rgb[(size_t)index*3u+1u];
   rgba[i*4u+2u]=texture.palette_rgb[(size_t)index*3u+2u];
  }else rgba[i*4u]=rgba[i*4u+1u]=rgba[i*4u+2u]=255;
  rgba[i*4u+3u]=255;
 }
}
bool RebuildImportedModel(int32_t frame){
 if(gImportedModelBytes.empty())return false;
 GsfmStudioView view{};char error[160]{};
 if(!gsfm_studio_open(gImportedModelBytes.data(),gImportedModelBytes.size(),&view,error,sizeof(error)))return false;
 const int boneCount=view.header->num_bones;
 std::vector<float> bindPose((size_t)boneCount*6u,0.f),pose((size_t)boneCount*6u,0.f);
 std::vector<float> bindMatrices((size_t)boneCount*16u,0.f),currentMatrices((size_t)boneCount*16u,0.f),skinMatrices((size_t)boneCount*16u,0.f);
 GsfmStudioSequence sequence{};bool hasSequence=gsfm_studio_get_sequence(&view,gActiveSequence,&sequence)!=0;
 const uint8_t* groupData=nullptr;size_t groupSize=0;
 if(hasSequence&&sequence.sequence_group>0&&sequence.sequence_group<(int32_t)gSequenceGroupBytes.size()){
  const auto& group=gSequenceGroupBytes[(size_t)sequence.sequence_group];
  if(!group.empty()){groupData=group.data();groupSize=group.size();}
 }
 for(int32_t b=0;b<boneCount;b++){
  GsfmStudioBone bone{};if(!gsfm_studio_get_bone(&view,b,&bone))return false;
  for(int ch=0;ch<6;ch++)bindPose[(size_t)b*6u+(size_t)ch]=pose[(size_t)b*6u+(size_t)ch]=bone.value[ch];
  if(hasSequence&&(sequence.sequence_group==0||groupData!=nullptr)){
   float sampled[6]{};
   const int sampleFrame=std::clamp(frame,0,sequence.num_frames-1);
   if(gsfm_studio_sample_bone(&view,gActiveSequence,groupData,groupSize,0,b,sampleFrame,sampled))
    for(int ch=0;ch<6;ch++)pose[(size_t)b*6u+(size_t)ch]=sampled[ch];
  }
 }
 bool canSkin=boneCount>0&&gsfm_studio_build_bone_matrices(&view,bindPose.data(),bindMatrices.data(),bindMatrices.size())&&
  gsfm_studio_build_bone_matrices(&view,pose.data(),currentMatrices.data(),currentMatrices.size());
 if(canSkin){
  for(int32_t b=0;b<boneCount;b++){
   float inverseBind[16],skin[16];
   InvertRigidMatrix(bindMatrices.data()+(size_t)b*16u,inverseBind);
   MultiplyMatrix(currentMatrices.data()+(size_t)b*16u,inverseBind,skin);
   std::memcpy(skinMatrices.data()+(size_t)b*16u,skin,sizeof(skin));
  }
 }
 std::vector<float> vertices;std::vector<uint8_t> rgba;int textureWidth=0,textureHeight=0;
 for(int32_t p=0;p<view.header->num_body_parts;p++){
  GsfmStudioBodyPart part{};if(!gsfm_studio_get_body_part(&view,p,&part))continue;
  for(int32_t m=0;m<part.num_models;m++){
   GsfmStudioModel model{};if(!gsfm_studio_get_model(&view,&part,m,&model))continue;
   for(int32_t k=0;k<model.num_meshes;k++){
    GsfmStudioMesh mesh{};GsfmStudioMeshData decoded{};
    if(!gsfm_studio_get_mesh(&view,&model,k,&mesh)||
       !gsfm_studio_decode_mesh(&view,&model,&mesh,gActiveSkinFamily,&decoded,error,sizeof(error)))continue;
    if(canSkin)gsfm_studio_skin_mesh(&decoded,skinMatrices.data(),boneCount);
    for(int32_t i=0;i<decoded.vertex_count;i++){
     const auto& q=decoded.vertices[i];
     vertices.insert(vertices.end(),{q.position[0],q.position[1],q.position[2],q.normal[0],q.normal[1],q.normal[2],q.uv[0],q.uv[1]});
    }
    if(rgba.empty()){
     GsfmStudioTextureInfo tex{};
     if(gsfm_studio_get_texture(&view,decoded.texture_index,&tex)){
      ConvertTexture(tex,rgba);textureWidth=tex.width;textureHeight=tex.height;
     }
    }
    gsfm_studio_free_mesh(&decoded);
   }
  }
 }
 if(vertices.empty())return false;
 // GoldSrc studio coordinates use Z-up; map into Y-up space.
 for(size_t i=0;i<vertices.size();i+=8u){
  const float x=vertices[i],y=vertices[i+1u],z=vertices[i+2u];
  vertices[i]=x;vertices[i+1u]=z;vertices[i+2u]=-y;
  const float nx=vertices[i+3u],ny=vertices[i+4u],nz=vertices[i+5u];
  vertices[i+3u]=nx;vertices[i+4u]=nz;vertices[i+5u]=-ny;
 }
 // Keep one normalization transform for the whole animation so the model never jumps or changes size between frames.
 if(!gModelBoundsReady){
  float minimum[3]={vertices[0],vertices[1],vertices[2]};
  float maximum[3]={vertices[0],vertices[1],vertices[2]};
  for(size_t i=0;i<vertices.size();i+=8u)for(int axis=0;axis<3;axis++){
   minimum[axis]=std::min(minimum[axis],vertices[i+(size_t)axis]);
   maximum[axis]=std::max(maximum[axis],vertices[i+(size_t)axis]);
  }
  const float extent=std::max({maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2],0.001f});
  for(int axis=0;axis<3;axis++)gModelCenter[axis]=(minimum[axis]+maximum[axis])*.5f;
  gModelScale=2.2f/extent;
  gModelBoundsReady=true;
 }
 for(size_t i=0;i<vertices.size();i+=8u)for(int axis=0;axis<3;axis++)
  vertices[i+(size_t)axis]=(vertices[i+(size_t)axis]-gModelCenter[axis])*gModelScale;
 GSFM_ViewportSetGeometry(vertices.data(),static_cast<int>(vertices.size()/8u));
 if(!rgba.empty()&&!gTextureReady){GSFM_ViewportSetTexture(rgba.data(),textureWidth,textureHeight);gTextureReady=true;}
 return true;
}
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

extern "C" void GSFM_ViewportSetActors(int count);
extern "C" void GSFM_ViewportSetActorPosition(int index, float x, float y, float z);
extern "C" void GSFM_ViewportSetActorTransform(int index, const float* transform);
extern "C" void GSFM_ViewportSetActorPrimitive(int index, int type);
extern "C" void GSFM_ViewportPanCamera(float dx, float dy);
extern "C" void GSFM_ViewportSetQuality(int quality);
extern "C" void GSFM_ViewportSetLight(float x,float y,float z,float r,float g,float b,float power);
extern "C" void GSFM_ViewportSetSceneCamera(const float* values,int enabled);
extern "C" void GSFM_ViewportSetTexture(const uint8_t* rgba, int width, int height);
extern "C" void GSFM_ViewportSetModel(const float* vertices, int vertexCount,
                                       const uint8_t* rgba, int width, int height);

extern "C" JNIEXPORT jstring JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeImportMdl(JNIEnv* env, jclass, jbyteArray fileBytes) {
    if (fileBytes == nullptr) return env->NewStringUTF("No MDL selected");
    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 64 * 1024 * 1024) return env->NewStringUTF("MDL exceeds 64 MiB");
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    env->GetByteArrayRegion(fileBytes, 0, length, reinterpret_cast<jbyte*>(bytes.data()));
    if (env->ExceptionCheck()) return nullptr;
    GsfmStudioView view{};
    char error[192]{};
    if (!gsfm_studio_open(bytes.data(), bytes.size(), &view, error, sizeof(error)))
        return env->NewStringUTF(error);
    std::vector<float> vertices;
    int meshes = 0, triangles = 0, tw = 0, th = 0;
    std::vector<uint8_t> rgba;
    for (int32_t p=0; p<view.header->num_body_parts; ++p) {
        GsfmStudioBodyPart part{};
        if (!gsfm_studio_get_body_part(&view,p,&part)) continue;
        for (int32_t m=0; m<part.num_models; ++m) {
            GsfmStudioModel model{};
            if (!gsfm_studio_get_model(&view,&part,m,&model)) continue;
            for (int32_t k=0; k<model.num_meshes; ++k) {
                GsfmStudioMesh mesh{}; GsfmStudioMeshData decoded{};
                if (!gsfm_studio_get_mesh(&view,&model,k,&mesh) ||
                    !gsfm_studio_decode_mesh(&view,&model,&mesh,0,&decoded,error,sizeof(error))) continue;
                for (int32_t v=0; v<decoded.vertex_count; ++v) {
                    const auto& q=decoded.vertices[v];
                    vertices.insert(vertices.end(),{q.position[0],q.position[1],q.position[2],
                        q.normal[0],q.normal[1],q.normal[2],q.uv[0],q.uv[1]});
                }
                triangles+=decoded.triangle_count; ++meshes;
                if (rgba.empty()) {
                    GsfmStudioTextureInfo tex{};
                    if (gsfm_studio_get_texture(&view,decoded.texture_index,&tex) &&
                        tex.width<=2048 && tex.height<=2048) {
                        tw=tex.width; th=tex.height;
                        const size_t count=static_cast<size_t>(tw)*static_cast<size_t>(th);
                        rgba.resize(count*4u);
                        for(size_t i=0;i<count;i++){
                            const uint8_t ix=tex.indexed_pixels[i];
                            if(ix<tex.palette_entries){
                                rgba[i*4u]=tex.palette_rgb[static_cast<size_t>(ix)*3u];
                                rgba[i*4u+1u]=tex.palette_rgb[static_cast<size_t>(ix)*3u+1u];
                                rgba[i*4u+2u]=tex.palette_rgb[static_cast<size_t>(ix)*3u+2u];
                            }else rgba[i*4u]=rgba[i*4u+1u]=rgba[i*4u+2u]=255;
                            rgba[i*4u+3u]=255;
                        }
                    }
                }
                gsfm_studio_free_mesh(&decoded);
            }
        }
    }
    if(vertices.empty()) return env->NewStringUTF("MDL valid, but no drawable mesh data was found");
    gImportedModelBytes=bytes;
    gActiveSequence=0;
    gActiveSkinFamily=0;
    gModelBoundsReady=false;
    gTextureReady=!rgba.empty();
    GSFM_ViewportSetModel(vertices.data(),static_cast<int>(vertices.size()/8u),
                          rgba.empty()?nullptr:rgba.data(),tw,th);
    RebuildImportedModel(0);
    const std::string report="GoldSrc model imported\nMeshes: "+std::to_string(meshes)+
        "\nTriangles: "+std::to_string(triangles)+
        (rgba.empty()?"\nTexture: external or unavailable":"\nTexture: embedded palette converted to RGBA");
    return env->NewStringUTF(report.c_str());
}


extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSetModelFrame(JNIEnv*,jclass,jint frame){RebuildImportedModel(static_cast<int32_t>(frame));}
extern "C" JNIEXPORT jint JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeGetSkinFamilyCount(JNIEnv*,jclass){
 if(gImportedModelBytes.empty())return 0;GsfmStudioView v{};char e[64]{};
 return gsfm_studio_open(gImportedModelBytes.data(),gImportedModelBytes.size(),&v,e,sizeof(e))?v.header->num_skin_families:0;
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSetSkinFamily(JNIEnv*,jclass,jint family){
 gActiveSkinFamily=std::max(0,static_cast<int32_t>(family));gTextureReady=false;RebuildImportedModel(0);
}
extern "C" JNIEXPORT jint JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeGetSequenceCount(JNIEnv*,jclass){
 if(gImportedModelBytes.empty())return 0;GsfmStudioView v{};char e[64]{};
 return gsfm_studio_open(gImportedModelBytes.data(),gImportedModelBytes.size(),&v,e,sizeof(e))?v.header->num_sequences:0;
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeSetSequence(JNIEnv*,jclass,jint sequence){
 gActiveSequence=std::max(0,static_cast<int32_t>(sequence));RebuildImportedModel(0);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeLoadSequenceGroup(JNIEnv* env,jclass,jint groupIndex,jbyteArray bytesArray){
 if(bytesArray==nullptr||groupIndex<=0||groupIndex>=256)return env->NewStringUTF("Invalid sequence group input");
 const jsize length=env->GetArrayLength(bytesArray);
 if(length<=0||length>64*1024*1024)return env->NewStringUTF("Sequence group exceeds 64 MiB");
 auto& target=gSequenceGroupBytes[(size_t)groupIndex];target.resize((size_t)length);
 env->GetByteArrayRegion(bytesArray,0,length,reinterpret_cast<jbyte*>(target.data()));
 if(env->ExceptionCheck()){target.clear();return nullptr;}
 const bool updated=RebuildImportedModel(0);
 return env->NewStringUTF(updated?"External GoldSrc sequence group loaded":"Sequence group stored; choose a sequence that references this group");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeImportTextureMdl(JNIEnv* env,jclass,jbyteArray fileBytes){
 if(!fileBytes)return env->NewStringUTF("No texture MDL selected");
 jsize length=env->GetArrayLength(fileBytes);
 if(length<=0||length>64*1024*1024)return env->NewStringUTF("Texture MDL exceeds 64 MiB");
 std::vector<uint8_t> bytes((size_t)length);
 env->GetByteArrayRegion(fileBytes,0,length,reinterpret_cast<jbyte*>(bytes.data()));
 if(env->ExceptionCheck())return nullptr;
 GsfmStudioView view{};char error[160]{};
 if(!gsfm_studio_open(bytes.data(),bytes.size(),&view,error,sizeof(error)))return env->NewStringUTF(error);
 for(int32_t i=0;i<view.header->num_textures;i++){
  GsfmStudioTextureInfo tex{};
  if(!gsfm_studio_get_texture(&view,i,&tex)||tex.width>2048||tex.height>2048)continue;
  const size_t count=(size_t)tex.width*(size_t)tex.height;
  std::vector<uint8_t> rgba(count*4u);
  for(size_t p=0;p<count;p++){
   uint8_t ix=tex.indexed_pixels[p];
   if(ix<tex.palette_entries){
    rgba[p*4u]=tex.palette_rgb[(size_t)ix*3u];
    rgba[p*4u+1u]=tex.palette_rgb[(size_t)ix*3u+1u];
    rgba[p*4u+2u]=tex.palette_rgb[(size_t)ix*3u+2u];
   }else rgba[p*4u]=rgba[p*4u+1u]=rgba[p*4u+2u]=255;
   rgba[p*4u+3u]=255;
  }
  GSFM_ViewportSetTexture(rgba.data(),tex.width,tex.height);gTextureReady=true;
  return env->NewStringUTF("Companion GoldSrc texture loaded and palette converted to RGBA");
 }
 return env->NewStringUTF("No embedded textures found in selected MDL");
}


extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetLight(JNIEnv*,jclass,jfloat x,jfloat y,jfloat z,jfloat r,jfloat g,jfloat b,jfloat power){
 GSFM_ViewportSetLight((float)x,(float)y,(float)z,(float)r,(float)g,(float)b,(float)power);
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetSceneCamera(JNIEnv* env,jclass,jfloatArray values,jboolean enabled){
 if(values==nullptr||env->GetArrayLength(values)<7)return;
 jfloat raw[7]{};env->GetFloatArrayRegion(values,0,7,raw);
 if(!env->ExceptionCheck())GSFM_ViewportSetSceneCamera(raw,enabled?1:0);
}

extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetActorTransform(JNIEnv* env,jclass,jint index,jfloatArray values){
    if(!values||env->GetArrayLength(values)<9)return;jfloat raw[9]{};env->GetFloatArrayRegion(values,0,9,raw);
    if(!env->ExceptionCheck())GSFM_ViewportSetActorTransform(static_cast<int>(index),raw);
}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetActorPrimitive(JNIEnv*,jclass,jint index,jint type){GSFM_ViewportSetActorPrimitive((int)index,(int)type);}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportPanCamera(JNIEnv*,jclass,jfloat dx,jfloat dy){GSFM_ViewportPanCamera((float)dx,(float)dy);}
extern "C" JNIEXPORT void JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportSetQuality(JNIEnv*,jclass,jint q){GSFM_ViewportSetQuality((int)q);}


extern "C" void GSFM_ViewportProjectPoint(float x,float y,float z,float* out);
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_fakeskyline_gsfm_NativeBridge_nativeViewportProjectPoint(JNIEnv* env,jclass,jfloat x,jfloat y,jfloat z){
 float projected[2]{-1000.f,-1000.f};
 GSFM_ViewportProjectPoint((float)x,(float)y,(float)z,projected);
 jfloatArray result=env->NewFloatArray(2);
 if(result)env->SetFloatArrayRegion(result,0,2,projected);
 return result;
}

extern "C" void GSFM_ViewportCreate();
extern "C" void GSFM_ViewportResize(int width, int height);
extern "C" void GSFM_ViewportDraw();
extern "C" void GSFM_ViewportOrbit(float dx, float dy);
extern "C" void GSFM_ViewportSetActors(int count);
extern "C" void GSFM_ViewportSetActorPosition(int index, float x, float y, float z);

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
