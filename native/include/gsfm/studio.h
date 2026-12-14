#ifndef GSFM_STUDIO_H
#define GSFM_STUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GSFM_STUDIO_IDST 0x54534449u
#define GSFM_STUDIO_VERSION 10
#define GSFM_STUDIO_HEADER_SIZE 244u

typedef struct GsfmStudioHeader {
    int32_t id, version;
    char name[64];
    int32_t length;
    float eye_position[3], min[3], max[3], bbmin[3], bbmax[3];
    int32_t flags;
    int32_t num_bones, bone_index;
    int32_t num_bone_controllers, bone_controller_index;
    int32_t num_hitboxes, hitbox_index;
    int32_t num_sequences, sequence_index;
    int32_t num_sequence_groups, sequence_group_index;
    int32_t num_textures, texture_index, texture_data_index;
    int32_t num_skin_refs, num_skin_families, skin_index;
    int32_t num_body_parts, body_part_index;
    int32_t num_attachments, attachment_index;
    int32_t sound_table, sound_index, sound_groups, sound_group_index;
    int32_t num_transitions, transition_index;
} GsfmStudioHeader;

typedef struct GsfmStudioBone {
    char name[32];
    int32_t parent, flags, bone_controller[6];
    float value[6], scale[6];
} GsfmStudioBone;

typedef struct GsfmStudioBoneController {
    int32_t bone, type;\n    float start, end;\n    int32_t rest, index;
} GsfmStudioBoneController;

typedef struct GsfmStudioSequence {
    char label[32];
    float fps;
    int32_t flags, activity, activity_weight;
    int32_t num_events, event_index, num_frames;
    int32_t num_pivots, pivot_index, motion_type, motion_bone;
    float linear_movement[3];
    int32_t auto_move_position_index, auto_move_angle_index;
    float bounds_min[3], bounds_max[3];
    int32_t num_blends, animation_index;
    int32_t blend_type[2];
    float blend_start[2], blend_end[2];
    int32_t blend_parent, sequence_group, entry_node, exit_node, node_flags, next_sequence;
} GsfmStudioSequence;

typedef struct GsfmStudioTexture {
    char name[64];
    int32_t flags, width, height, index;
} GsfmStudioTexture;

typedef struct GsfmStudioBodyPart {
    char name[64];
    int32_t num_models, base, model_index;
} GsfmStudioBodyPart;

typedef struct GsfmStudioModel {
    char name[64];
    int32_t type;
    float bounding_radius;
    int32_t num_meshes, mesh_index, num_vertices, vertex_info_index;
    int32_t vertex_index, num_normals, normal_info_index, normal_index;
    int32_t num_groups, group_index;
} GsfmStudioModel;

typedef struct GsfmStudioMesh {
    int32_t num_triangles, triangle_index, skin_ref, num_normals, normal_index;
} GsfmStudioMesh;

typedef struct GsfmStudioView {
    const uint8_t *bytes;
    size_t size;
    const GsfmStudioHeader *header;
} GsfmStudioView;

typedef struct GsfmStudioTextureInfo {
    const char *name;
    int32_t width, height, flags;
    const uint8_t *indexed_pixels;
    const uint8_t *palette_rgb;
    uint16_t palette_entries;
} GsfmStudioTextureInfo;

typedef struct GsfmStudioSequenceInfo {
    char label[32];
    float fps;
    int32_t flags, activity, num_events, num_frames, motion_type, motion_bone;
    int32_t num_blends, anim_index;
} GsfmStudioSequenceInfo;

int gsfm_studio_open(const void *bytes, size_t size, GsfmStudioView *out,
                     char *error, size_t error_capacity);
int gsfm_studio_get_bone(const GsfmStudioView *view, int32_t index,
                         GsfmStudioBone *out);
int gsfm_studio_get_controller(const GsfmStudioView *view, int32_t index,
                               GsfmStudioBoneController *out);
int gsfm_studio_get_sequence(const GsfmStudioView *view, int32_t index,\n                             GsfmStudioSequence *out);\nint gsfm_studio_get_texture(const GsfmStudioView *view, int32_t index,
                            GsfmStudioTextureInfo *out);
int32_t gsfm_studio_skin_texture(const GsfmStudioView *view,
                                 int32_t family, int32_t reference);
int gsfm_studio_get_body_part(const GsfmStudioView *view, int32_t index,
                              GsfmStudioBodyPart *out);
int gsfm_studio_get_model(const GsfmStudioView *view,
                          const GsfmStudioBodyPart *part, int32_t index,
                          GsfmStudioModel *out);
int gsfm_studio_get_mesh(const GsfmStudioView *view,
                         const GsfmStudioModel *model, int32_t index,
                         GsfmStudioMesh *out);

#ifdef __cplusplus
}
#endif
#endif
