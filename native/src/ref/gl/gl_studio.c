#include "gsfm/ref_api.h"

#include <GLES2/gl2.h>
#include <stddef.h>

static GLint g_position = -1;
static GLint g_normal = -1;
static GLint g_uv = -1;
static GLint g_mvp = -1;
static GLint g_color = -1;
static GLuint g_program = 0;

static GLuint compile_shader(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    GLint ok = GL_FALSE;
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

static void ensure_program(void) {
    static const char *vs =
        "attribute vec3 aPosition; attribute vec3 aNormal; attribute vec2 aUv;"
        "uniform mat4 uMvp; varying vec3 vNormal;"
        "void main(){vNormal=aNormal;gl_Position=uMvp*vec4(aPosition,1.0);}";
    static const char *fs =
        "precision mediump float; uniform vec4 uColor; varying vec3 vNormal;"
        "void main(){float l=0.45+0.55*max(dot(normalize(vNormal),normalize(vec3(.3,.8,.5))),0.0);"
        "gl_FragColor=vec4(uColor.rgb*l,uColor.a);}";
    GLuint vertex, fragment;
    GLint linked = GL_FALSE;
    if (g_program != 0) return;
    vertex = compile_shader(GL_VERTEX_SHADER, vs);
    fragment = compile_shader(GL_FRAGMENT_SHADER, fs);
    if (vertex == 0 || fragment == 0) return;
    g_program = glCreateProgram();
    glAttachShader(g_program, vertex);
    glAttachShader(g_program, fragment);
    glBindAttribLocation(g_program, 0, "aPosition");
    glBindAttribLocation(g_program, 1, "aNormal");
    glBindAttribLocation(g_program, 2, "aUv");
    glLinkProgram(g_program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    glGetProgramiv(g_program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        glDeleteProgram(g_program);
        g_program = 0;
        return;
    }
    g_position = 0;
    g_normal = 1;
    g_uv = 2;
    g_mvp = glGetUniformLocation(g_program, "uMvp");
    g_color = glGetUniformLocation(g_program, "uColor");
}

static void begin_frame(int width, int height) {
    glViewport(0, 0, width > 0 ? width : 1, height > 0 ? height : 1);
    glEnable(GL_DEPTH_TEST);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

static void draw_studio_mesh(const GsfmRenderVertex *vertices, int vertex_count,
                             const uint16_t *indices, int index_count,
                             const float *mvp, const uint8_t *rgba) {
    if (vertices == NULL || mvp == NULL ||\n        vertex_count <= 0 || index_count <= 0) return;
    ensure_program();
    if (g_program == 0) return;
    glUseProgram(g_program);
    glUniformMatrix4fv(g_mvp, 1, GL_FALSE, mvp);
    glUniform4f(g_color,
        rgba ? (float)rgba[0] / 255.0f : 0.75f,
        rgba ? (float)rgba[1] / 255.0f : 0.78f,
        rgba ? (float)rgba[2] / 255.0f : 0.82f,
        rgba ? (float)rgba[3] / 255.0f : 1.0f);
    glEnableVertexAttribArray((GLuint)g_position);
    glEnableVertexAttribArray((GLuint)g_normal);
    glEnableVertexAttribArray((GLuint)g_uv);
    glVertexAttribPointer((GLuint)g_position, 3, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(GsfmRenderVertex), &vertices[0].position[0]);
    glVertexAttribPointer((GLuint)g_normal, 3, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(GsfmRenderVertex), &vertices[0].normal[0]);
    glVertexAttribPointer((GLuint)g_uv, 2, GL_FLOAT, GL_FALSE,
                          (GLsizei)sizeof(GsfmRenderVertex), &vertices[0].uv[0]);
    if (indices != NULL) glDrawElements(GL_TRIANGLES, index_count, GL_UNSIGNED_SHORT, indices);\n    else glDrawArrays(GL_TRIANGLES, 0, index_count);
    glDisableVertexAttribArray((GLuint)g_position);
    glDisableVertexAttribArray((GLuint)g_normal);
    glDisableVertexAttribArray((GLuint)g_uv);
}

static void end_frame(void) { glFlush(); }

const GsfmRefApi *gsfm_gl_studio_api(void) {
    static const GsfmRefApi api = {
        GSFM_REF_API_VERSION, begin_frame, draw_studio_mesh, end_frame
    };
    return &api;
}
