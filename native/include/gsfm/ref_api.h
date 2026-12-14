#ifndef GSFM_REF_API_H
#define GSFM_REF_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GsfmRenderVertex {
    float position[3];
    float normal[3];
    float uv[2];
} GsfmRenderVertex;

typedef struct GsfmRefApi {
    uint32_t version;
    void (*begin_frame)(int width, int height);
    void (*draw_studio_mesh)(const GsfmRenderVertex *vertices, int vertex_count,
                             const uint16_t *indices, int index_count,
                             const float *model_view_projection,
                             const uint8_t *rgba);
    void (*end_frame)(void);
} GsfmRefApi;

#define GSFM_REF_API_VERSION 1u

const GsfmRefApi *gsfm_gl_studio_api(void);

#ifdef __cplusplus
}
#endif
#endif
