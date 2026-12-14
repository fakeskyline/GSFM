#ifndef GSFM_ANIMATION_H
#define GSFM_ANIMATION_H

#include "gsfm/studio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Samples one GoldSrc sequence blend at an integer frame.
 * For sequence group 0, animation_data may be NULL and the MDL is used.
 * For external groups, pass the corresponding sequence-group file bytes. */
int gsfm_studio_sample_bone(const GsfmStudioView *view,
                            int32_t sequence_index,
                            const uint8_t *animation_data,
                            size_t animation_size,
                            int32_t blend_index,
                            int32_t bone_index,
                            int32_t frame,
                            float out_pose[6]);

#ifdef __cplusplus
}
#endif
#endif
