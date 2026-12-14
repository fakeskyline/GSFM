#include "gsfm/model.h"

#include <string.h>

static GsfmModelEntry g_entries[GSFM_MODEL_CAPACITY];
static uint32_t g_next_id = 1;

void gsfm_model_registry_reset(void) {
    memset(g_entries, 0, sizeof(g_entries));
    g_next_id = 1;
}

GsfmModelHandle gsfm_model_register(const GsfmStudioView *view, const char *source_name) {
    size_t i;
    GsfmModelHandle invalid = {0};
    if (view == NULL || view->header == NULL) return invalid;
    for (i = 0; i < GSFM_MODEL_CAPACITY; ++i) {
        if (!g_entries[i].occupied) {
            g_entries[i].handle.id = g_next_id++;
            if (g_next_id == 0) g_next_id = 1;
            g_entries[i].studio = *view;
            g_entries[i].source_name = source_name;
            g_entries[i].occupied = 1;
            return g_entries[i].handle;
        }
    }
    return invalid;
}

const GsfmModelEntry *gsfm_model_find(GsfmModelHandle handle) {
    size_t i;
    if (handle.id == 0) return NULL;
    for (i = 0; i < GSFM_MODEL_CAPACITY; ++i)
        if (g_entries[i].occupied && g_entries[i].handle.id == handle.id) return &g_entries[i];
    return NULL;
}

int gsfm_model_unregister(GsfmModelHandle handle) {
    size_t i;
    for (i = 0; i < GSFM_MODEL_CAPACITY; ++i) {
        if (g_entries[i].occupied && g_entries[i].handle.id == handle.id) {
            memset(&g_entries[i], 0, sizeof(g_entries[i]));
            return 1;
        }
    }
    return 0;
}
