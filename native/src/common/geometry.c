#include "gsfm/geometry.h"

#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GSFM_MAX_MESH_TRIANGLES 32768

static void fail(char *error, size_t capacity, const char *message) {
    if (error != NULL && capacity > 0) (void)snprintf(error, capacity, "%s", message);
}

static int read_i16(const uint8_t *data, size_t size, size_t offset, int16_t *out) {
    uint16_t raw;
    if (offset > size || size - offset < 2u) return 0;
    raw = (uint16_t)((uint16_t)data[offset] | ((uint16_t)data[offset + 1u] << 8u));
    *out = (int16_t)raw;
    return 1;
}

static int read_vec3(const uint8_t *data, size_t size, int32_t offset,
                     int32_t index, float out[3]) {
    size_t at;
    if (offset < 0 || index < 0) return 0;
    at = (size_t)offset + (size_t)index * 12u;
    if (at > size || size - at < 12u) return 0;
    memcpy(out, data + at, 12u);
    return 1;
}

static int read_command_vertex(const GsfmStudioView *view,
                               const GsfmStudioModel *model,
                               const GsfmStudioTextureInfo *texture,
                               int32_t vertex_index, int32_t normal_index,
                               int32_t s, int32_t t,
                               GsfmRenderVertex *out,
                               uint8_t *vertex_bone, uint8_t *normal_bone) {
    if (vertex_index < 0 || vertex_index >= model->num_vertices ||
        normal_index < 0 || normal_index >= model->num_normals) return 0;
    if (!read_vec3(view->bytes, view->size, model->vertex_index, vertex_index, out->position) ||
        !read_vec3(view->bytes, view->size, model->normal_index, normal_index, out->normal)) return 0;
    if (model->vertex_info_index < 0 || model->normal_info_index < 0) return 0;
    if ((size_t)model->vertex_info_index + (size_t)vertex_index >= view->size ||
        (size_t)model->normal_info_index + (size_t)normal_index >= view->size) return 0;
    *vertex_bone = view->bytes[(size_t)model->vertex_info_index + (size_t)vertex_index];
    *normal_bone = view->bytes[(size_t)model->normal_info_index + (size_t)normal_index];
    if (*vertex_bone >= view->header->num_bones || *normal_bone >= view->header->num_bones) return 0;
    out->uv[0] = (float)s / (float)texture->width;
    out->uv[1] = (float)t / (float)texture->height;
    return 1;
}

void gsfm_studio_free_mesh(GsfmStudioMeshData *mesh) {
    if (mesh == NULL) return;
    free(mesh->vertices);
    free(mesh->vertex_bones);
    free(mesh->normal_bones);
    memset(mesh, 0, sizeof(*mesh));
}

int gsfm_studio_decode_mesh(const GsfmStudioView *view,
                            const GsfmStudioModel *model,
                            const GsfmStudioMesh *mesh,
                            int32_t skin_family,
                            GsfmStudioMeshData *out,
                            char *error, size_t error_capacity) {
    GsfmStudioTextureInfo texture;
    int32_t texture_index, triangles = 0;
    size_t cursor;
    size_t capacity;
    if (out == NULL || view == NULL || view->header == NULL || model == NULL || mesh == NULL) {
        fail(error, error_capacity, "Invalid mesh decode arguments");
        return 0;
    }
    memset(out, 0, sizeof(*out));
    if (mesh->num_triangles <= 0 || mesh->num_triangles > GSFM_MAX_MESH_TRIANGLES ||
        mesh->triangle_index < 0 || model->num_vertices <= 0 || model->num_normals <= 0) {
        fail(error, error_capacity, "Mesh limits or offsets are invalid");
        return 0;
    }
    texture_index = gsfm_studio_skin_texture(view, skin_family, mesh->skin_ref);
    if (texture_index < 0 || !gsfm_studio_get_texture(view, texture_index, &texture)) {
        fail(error, error_capacity, "Mesh texture or skin-family reference is invalid");
        return 0;
    }
    if (!read_vec3(view->bytes, view->size, model->vertex_index, 0, (float[3]){0,0,0}) ||
        !read_vec3(view->bytes, view->size, model->normal_index, 0, (float[3]){0,0,0}) ||
        (size_t)model->vertex_index + (size_t)model->num_vertices * 12u > view->size ||
        (size_t)model->normal_index + (size_t)model->num_normals * 12u > view->size ||
        (size_t)model->vertex_info_index + (size_t)model->num_vertices > view->size ||
        (size_t)model->normal_info_index + (size_t)model->num_normals > view->size) {
        fail(error, error_capacity, "Model vertex or normal arrays exceed file bounds");
        return 0;
    }

    capacity = (size_t)mesh->num_triangles * 3u;
    out->vertices = (GsfmRenderVertex *)calloc(capacity, sizeof(GsfmRenderVertex));
    out->vertex_bones = (uint8_t *)calloc(capacity, sizeof(uint8_t));
    out->normal_bones = (uint8_t *)calloc(capacity, sizeof(uint8_t));
    if (out->vertices == NULL || out->vertex_bones == NULL || out->normal_bones == NULL) {
        gsfm_studio_free_mesh(out);
        fail(error, error_capacity, "Not enough memory for decoded mesh");
        return 0;
    }

    cursor = (size_t)mesh->triangle_index;
    if (cursor >= view->size) {
        gsfm_studio_free_mesh(out);
        fail(error, error_capacity, "Triangle command stream starts outside file");
        return 0;
    }
    for (;;) {
        int16_t signed_count;
        int32_t count, i;
        int fan;
        if (!read_i16(view->bytes, view->size, cursor, &signed_count)) break;
        cursor += 2u;
        if (signed_count == 0) break;
        fan = signed_count < 0;
        count = signed_count < 0 ? -(int32_t)signed_count : (int32_t)signed_count;
        if (count < 3 || count > 4096 || (size_t)count > (view->size - cursor) / 8u) {
            gsfm_studio_free_mesh(out);
            fail(error, error_capacity, "Invalid triangle strip/fan command");
            return 0;
        }
        if (triangles + count - 2 > mesh->num_triangles) {
            gsfm_studio_free_mesh(out);
            fail(error, error_capacity, "Triangle stream exceeds declared mesh triangle count");
            return 0;
        }
        {
            int16_t *commands = (int16_t *)malloc((size_t)count * 4u * sizeof(int16_t));
            if (commands == NULL) {
                gsfm_studio_free_mesh(out);
                fail(error, error_capacity, "Not enough memory for triangle commands");
                return 0;
            }
            for (i = 0; i < count * 4; ++i) {
                if (!read_i16(view->bytes, view->size, cursor + (size_t)i * 2u, &commands[i])) {
                    free(commands);
                    gsfm_studio_free_mesh(out);
                    fail(error, error_capacity, "Truncated triangle command");
                    return 0;
                }
            }
            cursor += (size_t)count * 8u;
            for (i = 0; i < count - 2; ++i) {
                int order[3];
                int k;
                if (fan) {
                    order[0] = 0; order[1] = i + 1; order[2] = i + 2;
                } else if ((i & 1) == 0) {
                    order[0] = i; order[1] = i + 1; order[2] = i + 2;
                } else {
                    order[0] = i + 1; order[1] = i; order[2] = i + 2;
                }
                for (k = 0; k < 3; ++k) {
                    const int at = order[k] * 4;
                    const int32_t dst = triangles * 3 + k;
                    if (!read_command_vertex(view, model, &texture,
                            commands[at], commands[at + 1], commands[at + 2], commands[at + 3],
                            &out->vertices[dst], &out->vertex_bones[dst], &out->normal_bones[dst])) {
                        free(commands);
                        gsfm_studio_free_mesh(out);
                        fail(error, error_capacity, "Triangle references an invalid vertex or normal");
                        return 0;
                    }
                }
                ++triangles;
            }
            free(commands);
        }
    }
    if (triangles != mesh->num_triangles) {
        gsfm_studio_free_mesh(out);
        fail(error, error_capacity, "Decoded triangle count does not match MDL mesh header");
        return 0;
    }
    out->vertex_count = triangles * 3;
    out->triangle_count = triangles;
    out->texture_index = texture_index;
    if (error != NULL && error_capacity > 0) error[0] = '\0';
    return 1;
}

int gsfm_studio_skin_mesh(GsfmStudioMeshData *mesh,
                          const float *bone_matrices, int32_t bone_count) {
    int32_t i;
    if (mesh == NULL || bone_matrices == NULL || bone_count <= 0 ||
        mesh->vertices == NULL || mesh->vertex_bones == NULL ||
        mesh->normal_bones == NULL || mesh->vertex_count <= 0) return 0;
    for (i = 0; i < mesh->vertex_count; ++i) {
        GsfmRenderVertex *vertex = &mesh->vertices[i];
        const uint8_t vb = mesh->vertex_bones[i];
        const uint8_t nb = mesh->normal_bones[i];
        const float *vm, *nm;
        float x, y, z, nx, ny, nz, length;
        if (vb >= (uint8_t)bone_count || nb >= (uint8_t)bone_count) return 0;
        vm = bone_matrices + (size_t)vb * 16u;
        nm = bone_matrices + (size_t)nb * 16u;
        x = vertex->position[0]; y = vertex->position[1]; z = vertex->position[2];
        nx = vertex->normal[0]; ny = vertex->normal[1]; nz = vertex->normal[2];
        vertex->position[0] = vm[0] * x + vm[4] * y + vm[8] * z + vm[12];
        vertex->position[1] = vm[1] * x + vm[5] * y + vm[9] * z + vm[13];
        vertex->position[2] = vm[2] * x + vm[6] * y + vm[10] * z + vm[14];
        vertex->normal[0] = nm[0] * nx + nm[4] * ny + nm[8] * nz;
        vertex->normal[1] = nm[1] * nx + nm[5] * ny + nm[9] * nz;
        vertex->normal[2] = nm[2] * nx + nm[6] * ny + nm[10] * nz;
        length = sqrtf(vertex->normal[0] * vertex->normal[0] +
                       vertex->normal[1] * vertex->normal[1] +
                       vertex->normal[2] * vertex->normal[2]);
        if (length > 0.000001f) {
            vertex->normal[0] /= length;
            vertex->normal[1] /= length;
            vertex->normal[2] /= length;
        }
    }
    return 1;
}
