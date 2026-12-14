#include "gsfm/studio.h"

#include <stdio.h>
#include <string.h>
#include <limits.h>\n\n_Static_assert(sizeof(GsfmStudioHeader) == 244u, "GoldSrc Studio header layout mismatch");\n_Static_assert(sizeof(GsfmStudioBone) == 112u, "GoldSrc bone layout mismatch");\n_Static_assert(sizeof(GsfmStudioSequence) == 176u, "GoldSrc sequence layout mismatch");

static int range_ok(size_t total, int32_t offset, int32_t count, size_t stride) {
    size_t start, items;
    if (offset < (int32_t)GSFM_STUDIO_HEADER_SIZE || count < 0) return count == 0;
    start = (size_t)offset;
    items = (size_t)count;
    if (items != 0 && stride > SIZE_MAX / items) return 0;
    return start <= total && items * stride <= total - start;
}

static void set_error(char *dst, size_t cap, const char *message) {
    if (dst != NULL && cap > 0) {
        (void)snprintf(dst, cap, "%s", message);
    }
}

int gsfm_studio_open(const void *source, size_t size, GsfmStudioView *out,
                     char *error, size_t error_capacity) {
    const GsfmStudioHeader *header;
    if (out == NULL || source == NULL || size < GSFM_STUDIO_HEADER_SIZE) {
        set_error(error, error_capacity, "MDL header is truncated");
        return 0;
    }
    memset(out, 0, sizeof(*out));
    header = (const GsfmStudioHeader *)source;
    if ((uint32_t)header->id != GSFM_STUDIO_IDST) {
        set_error(error, error_capacity, "Invalid IDST signature");
        return 0;
    }
    if (header->version != GSFM_STUDIO_VERSION) {
        set_error(error, error_capacity, "Only GoldSrc Studio v10 is supported");
        return 0;
    }
    if (header->length < (int32_t)GSFM_STUDIO_HEADER_SIZE ||
        (size_t)header->length > size) {
        set_error(error, error_capacity, "Declared MDL length is outside file bounds");
        return 0;
    }
    size = (size_t)header->length;
    if (header->num_bones < 0 || header->num_bones > 128 ||
        header->num_bone_controllers < 0 || header->num_bone_controllers > 32 ||
        header->num_hitboxes < 0 || header->num_hitboxes > 256 ||
        header->num_sequences < 0 || header->num_sequences > 256 ||
        header->num_sequence_groups < 0 || header->num_sequence_groups > 256 ||
        header->num_textures < 0 || header->num_textures > 256 ||
        header->num_body_parts < 0 || header->num_body_parts > 32 ||
        header->num_attachments < 0 || header->num_attachments > 64 ||
        header->num_skin_refs < 0 || header->num_skin_families < 0 ||
        header->num_skin_refs > 256 || header->num_skin_families > 256 ||
        (header->num_skin_refs != 0 &&
         header->num_skin_families > INT_MAX / header->num_skin_refs)) {
        set_error(error, error_capacity, "MDL table count exceeds supported limits");
        return 0;
    }
    if (!range_ok(size, header->bone_index, header->num_bones, sizeof(GsfmStudioBone)) ||
        !range_ok(size, header->bone_controller_index, header->num_bone_controllers, sizeof(GsfmStudioBoneController)) ||
        !range_ok(size, header->texture_index, header->num_textures, sizeof(GsfmStudioTexture)) ||
        !range_ok(size, header->body_part_index, header->num_body_parts, sizeof(GsfmStudioBodyPart)) ||
        !range_ok(size, header->sequence_index, header->num_sequences, 176u) ||
        !range_ok(size, header->sequence_group_index, header->num_sequence_groups, 104u) ||
        !range_ok(size, header->hitbox_index, header->num_hitboxes, 32u) ||
        !range_ok(size, header->attachment_index, header->num_attachments, 88u) ||
        !range_ok(size, header->skin_index, header->num_skin_refs * header->num_skin_families, sizeof(int16_t))) {
        set_error(error, error_capacity, "A top-level MDL table exceeds file bounds");
        return 0;
    }
    out->bytes = (const uint8_t *)source;
    out->size = size;
    out->header = header;
    if (error != NULL && error_capacity > 0) error[0] = '\0';
    return 1;
}

int gsfm_studio_get_bone(const GsfmStudioView *view, int32_t index, GsfmStudioBone *out) {
    if (!view || !view->header || !out || index < 0 || index >= view->header->num_bones) return 0;
    memcpy(out, view->bytes + view->header->bone_index + (size_t)index * sizeof(*out), sizeof(*out));
    return out->parent < view->header->num_bones && out->parent >= -1;
}

int gsfm_studio_get_controller(const GsfmStudioView *view, int32_t index, GsfmStudioBoneController *out) {
    if (!view || !view->header || !out || index < 0 || index >= view->header->num_bone_controllers) return 0;
    memcpy(out, view->bytes + view->header->bone_controller_index + (size_t)index * sizeof(*out), sizeof(*out));
    return out->bone >= -1 && out->bone < view->header->num_bones;
}

int gsfm_studio_get_sequence(const GsfmStudioView *view, int32_t index, GsfmStudioSequence *out) {
    if (!view || !view->header || !out || index < 0 || index >= view->header->num_sequences) return 0;
    memcpy(out, view->bytes + view->header->sequence_index + (size_t)index * sizeof(*out), sizeof(*out));
    if (out->num_frames < 1 || out->num_frames > 100000 ||
        out->num_blends < 1 || out->num_blends > 16 ||
        out->sequence_group < 0 || out->sequence_group >= view->header->num_sequence_groups ||
        out->animation_index < 0) return 0;
    if (out->sequence_group == 0) {
        size_t records = (size_t)out->num_blends * (size_t)view->header->num_bones;
        if (records > SIZE_MAX / 12u || (size_t)out->animation_index > view->size ||
            records * 12u > view->size - (size_t)out->animation_index) return 0;
    }
    return 1;
}

int gsfm_studio_get_texture(const GsfmStudioView *view, int32_t index, GsfmStudioTextureInfo *out) {
    GsfmStudioTexture texture;
    size_t pixel_count, palette_offset;
    uint16_t palette_count;
    if (!view || !view->header || !out || index < 0 || index >= view->header->num_textures) return 0;
    memcpy(&texture, view->bytes + view->header->texture_index + (size_t)index * sizeof(texture), sizeof(texture));
    if (texture.width <= 0 || texture.height <= 0 || texture.index < 0) return 0;
    if ((size_t)texture.width > SIZE_MAX / (size_t)texture.height) return 0;
    pixel_count = (size_t)texture.width * (size_t)texture.height;
    if ((size_t)texture.index > view->size || pixel_count > view->size - (size_t)texture.index) return 0;
    palette_offset = (size_t)texture.index + pixel_count;
    if (palette_offset > view->size || view->size - palette_offset < 2) return 0;
    memcpy(&palette_count, view->bytes + palette_offset, sizeof(palette_count));
    if (palette_count == 0 || palette_count > 256 ||
        (size_t)palette_count * 3 > view->size - palette_offset - 2) return 0;
    out->name = (const char *)(view->bytes + view->header->texture_index + (size_t)index * sizeof(texture));
    out->width = texture.width;
    out->height = texture.height;
    out->flags = texture.flags;
    out->indexed_pixels = view->bytes + texture.index;
    out->palette_rgb = view->bytes + palette_offset + 2;
    out->palette_entries = palette_count;
    return 1;
}

int32_t gsfm_studio_skin_texture(const GsfmStudioView *view, int32_t family, int32_t reference) {
    int16_t value;
    size_t offset;
    if (!view || !view->header || family < 0 || family >= view->header->num_skin_families ||
        reference < 0 || reference >= view->header->num_skin_refs) return -1;
    offset = (size_t)view->header->skin_index +
             ((size_t)family * (size_t)view->header->num_skin_refs + (size_t)reference) * sizeof(value);
    if (offset > view->size || view->size - offset < sizeof(value)) return -1;
    memcpy(&value, view->bytes + offset, sizeof(value));
    if (value < 0 || value >= view->header->num_textures) return -1;
    return value;
}

int gsfm_studio_get_body_part(const GsfmStudioView *view, int32_t index, GsfmStudioBodyPart *out) {
    if (!view || !view->header || !out || index < 0 || index >= view->header->num_body_parts) return 0;
    memcpy(out, view->bytes + view->header->body_part_index + (size_t)index * sizeof(*out), sizeof(*out));
    return out->num_models >= 0 && out->num_models <= 256 &&
           range_ok(view->size, out->model_index, out->num_models, sizeof(GsfmStudioModel));
}

int gsfm_studio_get_model(const GsfmStudioView *view, const GsfmStudioBodyPart *part, int32_t index, GsfmStudioModel *out) {
    if (!view || !part || !out || index < 0 || index >= part->num_models) return 0;
    memcpy(out, view->bytes + part->model_index + (size_t)index * sizeof(*out), sizeof(*out));
    return out->num_meshes >= 0 && out->num_meshes <= 256 &&
           out->num_vertices >= 0 && out->num_vertices <= 65536 &&
           range_ok(view->size, out->mesh_index, out->num_meshes, sizeof(GsfmStudioMesh));
}

int gsfm_studio_get_mesh(const GsfmStudioView *view, const GsfmStudioModel *model, int32_t index, GsfmStudioMesh *out) {
    if (!view || !model || !out || index < 0 || index >= model->num_meshes) return 0;
    memcpy(out, view->bytes + model->mesh_index + (size_t)index * sizeof(*out), sizeof(*out));
    return out->num_triangles >= 0 && out->num_triangles <= 1000000 &&
           out->skin_ref >= 0 && out->skin_ref < view->header->num_skin_refs;
}
