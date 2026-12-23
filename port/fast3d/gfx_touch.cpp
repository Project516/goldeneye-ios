// Draws the touch controls over the finished frame, just before it is shown.
// Everything GL state related is put back, because gfx_opengl.cpp caches it.

#include <stdint.h>
#include <stdio.h>
#include <vector>

#include <SDL.h>

#include "glad/glad.h"
#include "gfx_opengl.h"
#include "system.h"
#include "touch.h"
#include "touch_labels.h"

static const char *const kVertex = R"(
uniform vec4 uRect;   // center and half size, in clip space
uniform float uExtent;
out vec2 vPos;
void main() {
    vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    vPos = corner * uExtent;
    gl_Position = vec4(uRect.xy + corner * uRect.zw, 0.0, 1.0);
}
)";

static const char *const kFragment = R"(
in vec2 vPos;         // points from the center, y up
out vec4 oColor;
uniform float uRadius;
uniform float uPixel;     // size of one pixel in points
uniform vec4 uFill;
uniform vec4 uLine;
uniform float uLabel;     // atlas row, -1 for none, -2 for pause bars
uniform vec3 uLabelSize;  // width and height in points, row count
uniform sampler2D uTex;

vec4 over(vec4 top, vec4 under) {
    float a = top.a + under.a * (1.0 - top.a);
    return vec4((top.rgb * top.a + under.rgb * under.a * (1.0 - top.a)) / max(a, 0.001), a);
}
void main() {
    float d = length(vPos) - uRadius;
    vec4 c = uFill;
    c.a *= clamp(0.5 - d / uPixel, 0.0, 1.0);
    vec4 line = uLine;
    line.a *= clamp(0.5 - (abs(d + 0.8) - 0.8) / uPixel, 0.0, 1.0);
    c = over(line, c);
    if (uLabel >= 0.0) {
        vec2 uv = vPos / uLabelSize.xy + 0.5;
        if (uv.x > 0.0 && uv.x < 1.0 && uv.y > 0.0 && uv.y < 1.0) {
            float cover = texture(uTex, vec2(uv.x, (uLabel + 1.0 - uv.y) / uLabelSize.z)).r;
            c = over(vec4(1.0, 1.0, 1.0, cover), c);
        }
    } else if (uLabel < -1.5) {
        vec2 q = abs(vec2(abs(vPos.x) - 4.5, vPos.y)) - vec2(2.5, 8.0);
        c = over(vec4(1.0, 1.0, 1.0, clamp(0.5 - max(q.x, q.y) / uPixel, 0.0, 1.0)), c);
    }
    oColor = c;
}
)";

static GLuint s_program, s_vao, s_texture;
static GLint s_uRect, s_uExtent, s_uRadius, s_uPixel, s_uFill, s_uLine, s_uLabel;
static bool s_failed;

static GLuint compile(GLenum type, const char *header, const char *body) {
    const char *src[] = { header, body };
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 2, src, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = "";
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        sysLogPrintf(LOG_ERROR, "touch: shader did not compile: %s", log);
        s_failed = true;
    }
    return shader;
}

static void create(void) {
    int profile = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
    const char *header = profile == SDL_GL_CONTEXT_PROFILE_ES
        ? "#version 300 es\nprecision highp float;\n"
        : profile == SDL_GL_CONTEXT_PROFILE_CORE ? "#version 150\n" : "#version 130\n";

    GLuint vs = compile(GL_VERTEX_SHADER, header, kVertex);
    GLuint fs = compile(GL_FRAGMENT_SHADER, header, kFragment);
    s_program = glCreateProgram();
    glAttachShader(s_program, vs);
    glAttachShader(s_program, fs);
    glLinkProgram(s_program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(s_program, GL_LINK_STATUS, &ok);
    if (!ok) {
        sysLogPrintf(LOG_ERROR, "touch: shader did not link");
        s_failed = true;
        return;
    }

    glUseProgram(s_program);
    s_uRect = glGetUniformLocation(s_program, "uRect");
    s_uExtent = glGetUniformLocation(s_program, "uExtent");
    s_uRadius = glGetUniformLocation(s_program, "uRadius");
    s_uPixel = glGetUniformLocation(s_program, "uPixel");
    s_uFill = glGetUniformLocation(s_program, "uFill");
    s_uLine = glGetUniformLocation(s_program, "uLine");
    s_uLabel = glGetUniformLocation(s_program, "uLabel");
    glUniform1i(glGetUniformLocation(s_program, "uTex"), 0);
    glUniform3f(glGetUniformLocation(s_program, "uLabelSize"),
                TOUCH_LABEL_PT_W, TOUCH_LABEL_PT_H, (float)TOUCH_LABEL_ROWS);

    std::vector<uint8_t> px(TOUCH_LABEL_W * TOUCH_LABEL_H * TOUCH_LABEL_ROWS);
    for (size_t i = 0; i < px.size(); i++) {
        const char ch = kTouchLabels[i];
        px[i] = (uint8_t)((ch <= '9' ? ch - '0' : ch - 'a' + 10) * 17);
    }
    glGenTextures(1, &s_texture);
    glBindTexture(GL_TEXTURE_2D, s_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, TOUCH_LABEL_W, TOUCH_LABEL_H * TOUCH_LABEL_ROWS, 0,
                 GL_RED, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenVertexArrays(1, &s_vao);
}

static void drawShape(const TouchShape &s, float screenW) {
    const float line = s.lit ? 1.0f : 0.8f;
    float fill[4] = { 0.0f, 0.0f, 0.0f, 0.38f };
    if (s.kind == TOUCH_SHAPE_KNOB) {
        fill[0] = fill[1] = fill[2] = 1.0f;
        fill[3] = 0.55f;
    } else if (s.kind == TOUCH_SHAPE_RING) {
        fill[3] = 0.22f;
    } else if (s.lit) {
        fill[0] = fill[1] = fill[2] = 0.55f;
        fill[3] = 0.6f;
    }
    if (s.button == TOUCH_FIRE) {
        fill[0] = s.lit ? 0.85f : 0.59f;
        fill[1] = 0.09f;
        fill[2] = 0.06f;
        fill[3] = 0.62f;
    }

    const float extent = s.r + 1.0f;
    glUniform4f(s_uRect, s.x / screenW * 2.0f - 1.0f, 1.0f - s.y / TOUCH_H * 2.0f,
                extent / screenW * 2.0f, extent / TOUCH_H * 2.0f);
    glUniform1f(s_uExtent, extent);
    glUniform1f(s_uRadius, s.r);
    glUniform4fv(s_uFill, 1, fill);
    glUniform4f(s_uLine, 1.0f, 1.0f, 1.0f, s.kind == TOUCH_SHAPE_KNOB ? 0.0f : line);
    glUniform1f(s_uLabel, s.button == TOUCH_PAUSE ? -2.0f : (float)s.button);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void setEnabled(GLenum cap, GLboolean on) {
    if (on) glEnable(cap); else glDisable(cap);
}

void gfx_touch_draw(int width, int height) {
    TouchShape shapes[TOUCH_MAX_SHAPES];
    const int n = touchFrameShapes(shapes, width, height);
    if (n == 0 || s_failed) return;

    GLint program, vao, texture, unit, drawFbo, unpack, viewport[4];
    GLint srcRgb, dstRgb, srcAlpha, dstAlpha;
    GLboolean mask[4];
    const GLboolean blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), cull = glIsEnabled(GL_CULL_FACE);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);

    if (!s_program) create();
    if (!s_failed) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gfx_opengl_window_fbo());
        glViewport(0, 0, width, height);
        glEnable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(s_program);
        glBindVertexArray(s_vao);
        glBindTexture(GL_TEXTURE_2D, s_texture);
        glUniform1f(s_uPixel, TOUCH_H / (float)height);
        const float screenW = TOUCH_H * (float)width / (float)height;
        for (int i = 0; i < n; i++) drawShape(shapes[i], screenW);
    }

    glUseProgram(program);
    glBindVertexArray(vao);
    glBindTexture(GL_TEXTURE_2D, texture);
    glActiveTexture(unit);
    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    setEnabled(GL_BLEND, blend);
    setEnabled(GL_DEPTH_TEST, depth);
    setEnabled(GL_SCISSOR_TEST, scissor);
    setEnabled(GL_CULL_FACE, cull);
}
