#ifndef GSFM_SKELETON_H
#define GSFM_SKELETON_H

#include "gsfm/studio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* poses is bone_count * 6 floats: XYZ translation followed by XYZ radians. */
int gsfm_studio_build_bone_matrices(const GsfmStudioView *view,
                                    const float *poses,
                                    float *world_matrices,
                                    size_t matrix_float_capacity);

#ifdef __cplusplus
}
#endif
#endif
