#ifndef GSFM_GEOMETRY_H
#define GSFM_GEOMETRY_H

#include "gsfm/ref_api.h"
#include "gsfm/studio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GsfmStudioMeshData {
    GsfmRenderVertex *vertices;
    uint8_t *vertex_bones;
    uint8_t *normal_bones;
    int32_t vertex_count;
    int32_t triangle_count;
    int32_t texture_index;
} GsfmStudioMeshData;

/* Decodes GoldSrc strip/fan command streams into a non-indexed triangle list.
 * Returned buffers are owned by the caller and must be released with free(). */
int gsfm_studio_decode_mesh(const GsfmStudioView *view,
                            const GsfmStudioModel *model,
                            const GsfmStudioMesh *mesh,
                            int32_t skin_family,
                            GsfmStudioMeshData *out,
                            char *error, size_t error_capacity);
void gsfm_studio_free_mesh(GsfmStudioMeshData *mesh);\nint gsfm_studio_skin_mesh(GsfmStudioMeshData *mesh,\n                          const float *bone_matrices, int32_t bone_count);

#ifdef __cplusplus
}
#endif
#endif
