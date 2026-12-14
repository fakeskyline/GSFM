#ifndef GSFM_MODEL_H
#define GSFM_MODEL_H

#include "gsfm/studio.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GSFM_MODEL_CAPACITY 128

typedef struct GsfmModelHandle { uint32_t id; } GsfmModelHandle;
typedef struct GsfmModelEntry {
    GsfmModelHandle handle;
    GsfmStudioView studio;
    const char *source_name;
    int occupied;
} GsfmModelEntry;

void gsfm_model_registry_reset(void);
GsfmModelHandle gsfm_model_register(const GsfmStudioView *view,
                                    const char *source_name);
const GsfmModelEntry *gsfm_model_find(GsfmModelHandle handle);
int gsfm_model_unregister(GsfmModelHandle handle);

#ifdef __cplusplus
}
#endif
#endif
