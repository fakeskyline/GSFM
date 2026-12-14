#include "gsfm/skeleton.h"

#include <math.h>
#include <string.h>

static void multiply4(const float a[16], const float b[16], float out[16]) {
    float result[16] = {0};
    int row, col, k;
    for (col = 0; col < 4; ++col)
        for (row = 0; row < 4; ++row)
            for (k = 0; k < 4; ++k)
                result[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
    memcpy(out, result, sizeof(result));
}

static void make_local(const float pose[6], float out[16]) {
    const float sx = sinf(pose[3]), cx = cosf(pose[3]);
    const float sy = sinf(pose[4]), cy = cosf(pose[4]);
    const float sz = sinf(pose[5]), cz = cosf(pose[5]);
    const float rx[16] = {1,0,0,0, 0,cx,sx,0, 0,-sx,cx,0, 0,0,0,1};
    const float ry[16] = {cy,0,-sy,0, 0,1,0,0, sy,0,cy,0, 0,0,0,1};
    const float rz[16] = {cz,sz,0,0, -sz,cz,0,0, 0,0,1,0, 0,0,0,1};
    float temp[16];
    multiply4(rz, ry, temp);
    multiply4(temp, rx, out);
    out[12] = pose[0];
    out[13] = pose[1];
    out[14] = pose[2];
}

static int build_one(const GsfmStudioView *view, const float *poses,
                     float *matrices, int index, uint8_t *state) {
    GsfmStudioBone bone;
    float local[16];
    float *world = matrices + (size_t)index * 16u;
    if (state[index] == 2u) return 1;
    if (state[index] == 1u || !gsfm_studio_get_bone(view, index, &bone)) return 0;
    state[index] = 1u;
    make_local(poses + (size_t)index * 6u, local);
    if (bone.parent >= 0) {
        if (bone.parent >= view->header->num_bones ||
            !build_one(view, poses, matrices, bone.parent, state)) return 0;
        multiply4(matrices + (size_t)bone.parent * 16u, local, world);
    } else {
        memcpy(world, local, sizeof(local));
    }
    state[index] = 2u;
    return 1;
}

int gsfm_studio_build_bone_matrices(const GsfmStudioView *view,
                                    const float *poses,
                                    float *world_matrices,
                                    size_t matrix_float_capacity) {
    int32_t i;
    uint8_t state[128] = {0};
    size_t required;
    if (view == NULL || view->header == NULL || poses == NULL || world_matrices == NULL ||
        view->header->num_bones < 0 || view->header->num_bones > 128) return 0;
    required = (size_t)view->header->num_bones * 16u;
    if (matrix_float_capacity < required) return 0;
    for (i = 0; i < view->header->num_bones; ++i)
        if (!build_one(view, poses, world_matrices, i, state)) return 0;
    return 1;
}
