#include "gsfm/scene.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static void copy_transform(GsfmTransform *dst, const GsfmTransform *src) {
    *dst = *src;
}

static float lerp(float a, float b, float t) { return a + (b - a) * t; }

static float lerp_angle(float a, float b, float t) {
    float delta = fmodf(b - a + 540.0f, 360.0f) - 180.0f;
    return a + delta * t;
}

static const GsfmSceneObject *find_const(const GsfmScene *scene, uint32_t id) {
    int32_t i;
    if (scene == NULL || id == 0) return NULL;
    for (i = 0; i < scene->object_count; ++i)
        if (scene->objects[i].id == id) return &scene->objects[i];
    return NULL;
}

void gsfm_scene_init(GsfmScene *scene, int32_t fps, int32_t duration_frames) {
    if (scene == NULL) return;
    memset(scene, 0, sizeof(*scene));
    scene->frames_per_second = fps > 0 && fps <= 120 ? fps : 24;
    scene->duration_frames = duration_frames > 0 ? duration_frames : 240;
    scene->next_id = 1;
    scene->camera.field_of_view = 45.0f;
    scene->camera.near_plane = 0.05f;
    scene->camera.far_plane = 1000.0f;
    scene->camera.position[2] = 8.0f;
}

uint32_t gsfm_scene_add_object(GsfmScene *scene, int32_t type) {
    GsfmSceneObject *object;
    int i;
    if (scene == NULL || scene->object_count >= GSFM_SCENE_MAX_OBJECTS ||
        type < GSFM_SCENE_ACTOR || type > GSFM_SCENE_CAMERA) return 0;
    i = scene->object_count++;
    object = &scene->objects[i];
    memset(object, 0, sizeof(*object));
    object->id = scene->next_id++;
    if (scene->next_id == 0) scene->next_id = 1;
    object->type = type;
    object->visible = 1;
    object->transform.scale[0] = 1.0f;
    object->transform.scale[1] = 1.0f;
    object->transform.scale[2] = 1.0f;
    return object->id;
}


int gsfm_scene_set_transform(GsfmScene *scene, uint32_t object_id,
                             const GsfmTransform *transform) {
    int32_t i;
    if (scene == NULL || transform == NULL) return 0;
    for (i = 0; i < scene->object_count; ++i) {
        if (scene->objects[i].id == object_id) {
            scene->objects[i].transform = *transform;
            return 1;
        }
    }
    return 0;
}

int gsfm_scene_add_keyframe(GsfmScene *scene, uint32_t object_id,
                            int32_t frame, const GsfmTransform *transform) {
    int i, insert_at;
    GsfmSceneObject *object = NULL;
    if (scene == NULL || transform == NULL || frame < 0 ||
        frame > scene->duration_frames) return 0;
    for (i = 0; i < scene->object_count; ++i)
        if (scene->objects[i].id == object_id) { object = &scene->objects[i]; break; }
    if (object == NULL) return 0;
    for (i = 0; i < object->keyframe_count; ++i) {
        if (object->keyframes[i].frame == frame) {
            object->keyframes[i].transform = *transform;
            return 1;
        }
    }
    if (object->keyframe_count >= GSFM_SCENE_MAX_KEYFRAMES) return 0;
    insert_at = object->keyframe_count;
    while (insert_at > 0 && object->keyframes[insert_at - 1].frame > frame) {
        object->keyframes[insert_at] = object->keyframes[insert_at - 1];
        --insert_at;
    }
    object->keyframes[insert_at].frame = frame;
    copy_transform(&object->keyframes[insert_at].transform, transform);
    ++object->keyframe_count;
    return 1;
}

int gsfm_scene_evaluate(const GsfmScene *scene, uint32_t object_id,
                        float frame, GsfmTransform *out) {
    const GsfmSceneObject *object = find_const(scene, object_id);
    const GsfmKeyframe *left, *right;
    int i, axis;
    float t;
    if (object == NULL || out == NULL) return 0;
    if (object->keyframe_count == 0) {
        *out = object->transform;
        return 1;
    }
    if (frame <= (float)object->keyframes[0].frame) {
        *out = object->keyframes[0].transform;
        return 1;
    }
    if (frame >= (float)object->keyframes[object->keyframe_count - 1].frame) {
        *out = object->keyframes[object->keyframe_count - 1].transform;
        return 1;
    }
    left = &object->keyframes[0];
    right = &object->keyframes[object->keyframe_count - 1];
    for (i = 1; i < object->keyframe_count; ++i) {
        if (frame <= (float)object->keyframes[i].frame) {
            left = &object->keyframes[i - 1];
            right = &object->keyframes[i];
            break;
        }
    }
    t = (frame - (float)left->frame) / (float)(right->frame - left->frame);
    for (axis = 0; axis < 3; ++axis) {
        out->position[axis] = lerp(left->transform.position[axis], right->transform.position[axis], t);
        out->rotation[axis] = lerp_angle(left->transform.rotation[axis], right->transform.rotation[axis], t);
        out->scale[axis] = lerp(left->transform.scale[axis], right->transform.scale[axis], t);
    }
    return 1;
}

int gsfm_scene_add_light(GsfmScene *scene, const GsfmSceneLight *light) {
    if (scene == NULL || light == NULL || scene->light_count >= GSFM_SCENE_MAX_LIGHTS) return 0;
    scene->lights[scene->light_count++] = *light;
    return 1;
}

int gsfm_scene_set_camera(GsfmScene *scene, const GsfmSceneCamera *camera) {
    if (scene == NULL || camera == NULL || camera->field_of_view <= 1.0f ||
        camera->field_of_view >= 179.0f || camera->near_plane <= 0.0f ||
        camera->far_plane <= camera->near_plane) return 0;
    scene->camera = *camera;
    return 1;
}

const GsfmSceneObject *gsfm_scene_find(const GsfmScene *scene, uint32_t object_id) {
    return find_const(scene, object_id);
}
