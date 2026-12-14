#include "gsfm/animation.h"

#include <string.h>

static int read_u16(const uint8_t *data, size_t size, size_t offset, uint16_t *out) {
    if (offset > size || size - offset < 2u) return 0;
    *out = (uint16_t)((uint16_t)data[offset] | ((uint16_t)data[offset + 1u] << 8u));
    return 1;
}

static int sample_rle(const uint8_t *data, size_t size, size_t offset,
                      int32_t frame, int16_t *out) {
    size_t cursor = offset;
    int32_t remaining = frame;
    while (cursor <= size && size - cursor >= 2u) {
        const uint8_t valid = data[cursor];
        const uint8_t total = data[cursor + 1u];
        size_t values_bytes;
        if (total == 0u || valid == 0u || valid > total) return 0;
        values_bytes = (size_t)valid * 2u;
        if (values_bytes > size - cursor - 2u) return 0;
        if (remaining < (int32_t)valid) {
            uint16_t raw;
            if (!read_u16(data, size, cursor + 2u + (size_t)remaining * 2u, &raw)) return 0;
            *out = (int16_t)raw;
            return 1;
        }
        if (remaining < (int32_t)total) {
            uint16_t raw;
            if (!read_u16(data, size, cursor + 2u + ((size_t)valid - 1u) * 2u, &raw)) return 0;
            *out = (int16_t)raw;
            return 1;
        }
        remaining -= (int32_t)total;
        cursor += 2u + values_bytes;
    }
    return 0;
}

int gsfm_studio_sample_bone(const GsfmStudioView *view,
                            int32_t sequence_index,
                            const uint8_t *animation_data,
                            size_t animation_size,
                            int32_t blend_index,
                            int32_t bone_index,
                            int32_t frame,
                            float out_pose[6]) {
    GsfmStudioSequence sequence;
    GsfmStudioBone bone;
    size_t animation_offset, record_offset;
    int channel;
    if (view == NULL || view->header == NULL || out_pose == NULL ||
        !gsfm_studio_get_sequence(view, sequence_index, &sequence) ||
        !gsfm_studio_get_bone(view, bone_index, &bone) ||
        blend_index < 0 || blend_index >= sequence.num_blends ||
        frame < 0 || frame >= sequence.num_frames) return 0;

    if (animation_data == NULL) {
        if (sequence.sequence_group != 0) return 0;
        animation_data = view->bytes;
        animation_size = view->size;
    }
    if ((size_t)sequence.animation_index > animation_size) return 0;
    animation_offset = (size_t)sequence.animation_index;
    record_offset = animation_offset +
        ((size_t)blend_index * (size_t)view->header->num_bones + (size_t)bone_index) * 12u;
    if (record_offset > animation_size || animation_size - record_offset < 12u) return 0;

    for (channel = 0; channel < 6; ++channel) {
        uint16_t relative;
        int16_t sample = 0;
        if (!read_u16(animation_data, animation_size, record_offset + (size_t)channel * 2u, &relative))
            return 0;
        if (relative != 0u) {
            if ((size_t)relative > animation_size - record_offset ||
                !sample_rle(animation_data, animation_size, record_offset + (size_t)relative,
                            frame, &sample)) return 0;
        }
        out_pose[channel] = bone.value[channel] + bone.scale[channel] * (float)sample;
    }
    return 1;
}
