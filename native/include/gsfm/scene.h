#ifndef GSFM_SCENE_H
#define GSFM_SCENE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GSFM_SCENE_MAX_OBJECTS 128
#define GSFM_SCENE_MAX_KEYFRAMES 256
#define GSFM_SCENE_MAX_LIGHTS 16

typedef enum GsfmSceneObjectType {
    GSFM_SCENE_ACTOR = 1,
    GSFM_SCENE_PROP = 2,
    GSFM_SCENE_CAMERA = 3
} GsfmSceneObjectType;

typedef struct GsfmTransform {
    float position[3];
    float rotation[3];
    float scale[3];
} GsfmTransform;

typedef struct GsfmKeyframe {
    int32_t frame;
    GsfmTransform transform;
} GsfmKeyframe;

typedef struct GsfmSceneObject {
    uint32_t id;
    int32_t type;
    int32_t visible;
    GsfmTransform transform;
    int32_t keyframe_count;
    GsfmKeyframe keyframes[GSFM_SCENE_MAX_KEYFRAMES];
} GsfmSceneObject;

typedef struct GsfmSceneCamera {
    float position[3];
    float target[3];
    float field_of_view;
    float near_plane;
    float far_plane;
} GsfmSceneCamera;

typedef struct GsfmSceneLight {
    float position[3];
    float color[3];
    float intensity;
} GsfmSceneLight;

typedef struct GsfmScene {
    int32_t frames_per_second;
    int32_t duration_frames;
    uint32_t next_id;
    int32_t object_count;
    GsfmSceneObject objects[GSFM_SCENE_MAX_OBJECTS];
    int32_t light_count;
    GsfmSceneLight lights[GSFM_SCENE_MAX_LIGHTS];
    GsfmSceneCamera camera;
} GsfmScene;

void gsfm_scene_init(GsfmScene *scene, int32_t fps, int32_t duration_frames);
uint32_t gsfm_scene_add_object(GsfmScene *scene, int32_t type);\nint gsfm_scene_set_transform(GsfmScene *scene, uint32_t object_id,\n                             const GsfmTransform *transform);
int gsfm_scene_add_keyframe(GsfmScene *scene, uint32_t object_id,
                            int32_t frame, const GsfmTransform *transform);
int gsfm_scene_evaluate(const GsfmScene *scene, uint32_t object_id,
                        float frame, GsfmTransform *out);
int gsfm_scene_add_light(GsfmScene *scene, const GsfmSceneLight *light);
int gsfm_scene_set_camera(GsfmScene *scene, const GsfmSceneCamera *camera);
const GsfmSceneObject *gsfm_scene_find(const GsfmScene *scene, uint32_t object_id);

#ifdef __cplusplus
}
#endif
#endif
