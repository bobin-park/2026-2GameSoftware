#include "stdafx.h"
#include "Environment3D.h"
#include "DrawCallCounter.h"
#include <algorithm>
#include <cstddef>
#include <iostream>

namespace tutorial
{
namespace
{
GLuint Shader(GLenum type, const char* source)
{
    GLuint result = glCreateShader(type);
    glShaderSource(result, 1, &source, nullptr);
    glCompileShader(result);
    GLint ok = 0;
    glGetShaderiv(result, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetShaderInfoLog(result, sizeof(log), nullptr, log);
        std::cerr << "environment_3d_shader_error: " << log << '\n';
        glDeleteShader(result);
        return 0;
    }
    return result;
}
} // namespace

void Environment3D::Triangle(Vec3 a, Vec3 b, Vec3 c, Color color)
{
    Vec3 u = b - a, v = c - a;
    Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length <= .000001f)
        return;
    n = n * (1 / length);
    for (Vec3 p : {a, b, c})
        vertices.push_back({p, n, color});
}

void Environment3D::Box(Vec3 p, Vec3 s, Color color)
{
    const Vec3 h = s * .5f;
    const Vec3 q[] = {p + Vec3{-h.x, -h.y, -h.z},
                      p + Vec3{h.x, -h.y, -h.z},
                      p + Vec3{h.x, h.y, -h.z},
                      p + Vec3{-h.x, h.y, -h.z},
                      p + Vec3{-h.x, -h.y, h.z},
                      p + Vec3{h.x, -h.y, h.z},
                      p + Vec3{h.x, h.y, h.z},
                      p + Vec3{-h.x, h.y, h.z}};
    const int faces[][4] =
        {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 4, 7, 3}, {1, 2, 6, 5}, {3, 7, 6, 2}, {0, 1, 5, 4}};
    for (const auto& f : faces)
    {
        Triangle(q[f[0]], q[f[1]], q[f[2]], color);
        Triangle(q[f[0]], q[f[2]], q[f[3]], color);
    }
}

void Environment3D::Crown(Vec3 p, Vec3 s, Color color)
{
    const Vec3 ring[] = {p + Vec3{s.x, 0, 0},
                         p + Vec3{0, 0, s.z},
                         p + Vec3{-s.x, 0, 0},
                         p + Vec3{0, 0, -s.z}};
    for (int i = 0; i < 4; ++i)
    {
        Triangle(p + Vec3{0, s.y, 0}, ring[(i + 1) % 4], ring[i], color);
        Triangle(p + Vec3{0, -s.y, 0}, ring[i], ring[(i + 1) % 4], color);
    }
}

bool Environment3D::Initialize()
{
    Shutdown();
    const Color wood{.42f, .24f, .1f}, leaf{.43f, .51f, .15f}, cream{.86f, .76f, .5f};
    for (size_t model = 0; model < ModelCount; ++model)
    {
        first[model] = GLint(vertices.size());
        switch (EnvironmentModel(model))
        {
        case EnvironmentModel::House:
            Box({0, .27f, 0}, {.7f, .54f, .62f}, cream);
            // A gabled volume roof, not a camera-facing card.
            for (float z : {-.38f, .38f})
            {
                const Vec3 a{-.45f, .54f, z}, b{.45f, .54f, z}, c{0, .95f, z};
                if (z > 0)
                    Triangle(a, b, c, {.67f, .24f, .09f});
                else
                    Triangle(a, c, b, {.67f, .24f, .09f});
            }
            for (float side : {-1.f, 1.f})
            {
                const Vec3 a{side * .45f, .54f, -.38f}, b{side * .45f, .54f, .38f}, c{0, .95f, .38f},
                    d{0, .95f, -.38f};
                if (side < 0)
                {
                    Triangle(a, b, c, {.63f, .23f, .08f});
                    Triangle(a, c, d, {.63f, .23f, .08f});
                }
                else
                {
                    Triangle(a, c, b, {.63f, .23f, .08f});
                    Triangle(a, d, c, {.63f, .23f, .08f});
                }
            }
            Box({0, .17f, .32f}, {.17f, .34f, .025f}, wood);
            Box({-.23f, .32f, .32f}, {.12f, .15f, .03f}, {.9f, .58f, .12f});
            Box({.23f, .32f, .32f}, {.12f, .15f, .03f}, {.9f, .58f, .12f});
            Box({.23f, .81f, -.12f}, {.1f, .43f, .12f}, cream);
            break;
        case EnvironmentModel::Tree:
            Box({0, .34f, 0}, {.09f, .68f, .1f}, wood);
            Crown({0, .73f, 0}, {.32f, .29f, .30f}, leaf);
            Crown({-.18f, .61f, .04f}, {.23f, .22f, .23f}, {.38f, .45f, .12f});
            Crown({.19f, .64f, -.04f}, {.23f, .24f, .23f}, {.5f, .56f, .19f});
            break;
        case EnvironmentModel::Rock:
            Crown({0, .24f, 0}, {.4f, .24f, .35f}, {.43f, .44f, .42f});
            Crown({.15f, .3f, -.08f}, {.24f, .3f, .24f}, {.53f, .52f, .48f});
            Crown({.12f, .48f, -.08f}, {.18f, .035f, .16f}, {.43f, .49f, .24f});
            break;
        case EnvironmentModel::Bush:
            Crown({0, .2f, 0}, {.34f, .2f, .3f}, leaf);
            break;
        case EnvironmentModel::Chest:
            Box({0, .28f, 0}, {.8f, .56f, .5f}, wood);
            Box({0, .49f, 0}, {.84f, .16f, .54f}, {.6f, .36f, .14f});
            for (float x : {-.28f, .28f})
                Box({x, .29f, .26f}, {.055f, .55f, .035f}, {.2f, .17f, .1f});
            Box({0, .32f, .28f}, {.09f, .1f, .03f}, {.82f, .6f, .18f});
            break;
        case EnvironmentModel::Cooking:
            for (float x : {-.32f, .32f})
                for (float z : {-.2f, .2f})
                    Box({x, .25f, z}, {.1f, .5f, .1f}, wood);
            Box({0, .53f, 0}, {.9f, .12f, .65f}, wood);
            Box({-.2f, .63f, 0}, {.3f, .12f, .3f}, {.24f, .23f, .2f});
            Crown({-.2f, .77f, 0}, {.17f, .12f, .17f}, {.49f, .48f, .4f});
            break;
        case EnvironmentModel::Garden:
            Box({0, .035f, 0}, {1, .07f, 1}, {.32f, .2f, .08f});
            for (float x : {-.47f, .47f})
                Box({x, .07f, 0}, {.055f, .12f, 1}, wood);
            for (float z : {-.47f, .47f})
                Box({0, .07f, z}, {1, .12f, .055f}, wood);
            break;
        case EnvironmentModel::Lantern:
            Box({0, .36f, 0}, {.07f, .72f, .07f}, wood);
            Box({0, .77f, 0}, {.24f, .27f, .24f}, {.96f, .7f, .19f});
            Crown({0, .99f, 0}, {.22f, .13f, .22f}, {.4f, .22f, .08f});
            break;
        default:
            break;
        }
        count[model] = GLsizei(vertices.size()) - first[model];
    }
    const char* vs = R"(#version 330 core
layout(location=0) in vec3 p; layout(location=1) in vec3 normal; layout(location=2) in vec3 color;
layout(location=3) in mat4 model; layout(location=7) in vec4 tint;
uniform mat4 viewProjection; out vec3 n; out vec4 albedo;
void main(){gl_Position=viewProjection*model*vec4(p,1); n=mat3(transpose(inverse(model)))*normal; albedo=vec4(color,1)*tint;})";
    const char* fs = R"(#version 330 core
in vec3 n; in vec4 albedo; uniform vec3 lightDirection; uniform float daylight; out vec4 color;
void main(){float diffuse=max(dot(normalize(n),normalize(lightDirection)),0.);
vec3 lit=albedo.rgb*(.55+.45*diffuse)*mix(vec3(.48,.52,.65),vec3(1),daylight);
color=vec4(pow(max(lit,vec3(0)),vec3(2.2)),albedo.a);})";
    GLuint v = Shader(GL_VERTEX_SHADER, vs), f = Shader(GL_FRAGMENT_SHADER, fs);
    if (!v || !f)
    {
        glDeleteShader(v);
        glDeleteShader(f);
        Shutdown();
        return false;
    }
    program = glCreateProgram();
    glAttachShader(program, v);
    glAttachShader(program, f);
    glLinkProgram(program);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "environment_3d_link_error: " << log << '\n';
        Shutdown();
        return false;
    }
    matrixLocation = glGetUniformLocation(program, "viewProjection");
    lightLocation = glGetUniformLocation(program, "lightDirection");
    daylightLocation = glGetUniformLocation(program, "daylight");
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &mesh);
    glBindBuffer(GL_ARRAY_BUFFER, mesh);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                vertices.size() * sizeof(Vertex),
                                vertices.data(),
                                GL_STATIC_DRAW);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glGenBuffers(1, &instances);
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    for (int i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(3 + i);
        glVertexAttribPointer(3 + i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(i * 4 * sizeof(float)));
        glVertexAttribDivisor(3 + i, 1);
    }
    glBindVertexArray(0);
    return true;
}

void Environment3D::SetLake(const LakeGeometry::Cells& cells,
                            std::uint32_t seed,
                            const SceneMatrix& transform)
{
    lakeTransform = transform;
    lakeVisible = true;
    if (lakeReady && lakeSeed == seed && lakeCells == cells)
        return;
    const auto data = LakeGeometry::Build(cells, seed);
    if (!lakeVao)
        glGenVertexArrays(1, &lakeVao);
    if (!lakeBuffer)
        glGenBuffers(1, &lakeBuffer);
    glBindVertexArray(lakeVao);
    glBindBuffer(GL_ARRAY_BUFFER, lakeBuffer);
    DrawCallCounter::BufferData(GL_ARRAY_BUFFER, data.size() * sizeof(Vertex), data.data(), GL_STATIC_DRAW);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glBindBuffer(GL_ARRAY_BUFFER, instances);
    for (int i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(3 + i);
        glVertexAttribPointer(3 + i,
                              4,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<void*>(i * 4 * sizeof(float)));
        glVertexAttribDivisor(3 + i, 1);
    }
    glBindVertexArray(0);
    lakeVertexCount = GLsizei(data.size());
    lakeCells = cells;
    lakeSeed = seed;
    lakeReady = true;
}

void Environment3D::Clear()
{
    lakeVisible = false;
    for (auto& batch : batches)
        batch.clear();
    queued = 0;
}

void Environment3D::Queue(EnvironmentModel kind,
                          const SceneMatrix& actor,
                          Vec3 position,
                          float scale,
                          Color tint,
                          bool preview)
{
    if (queued >= 8192 || scale <= 0 || size_t(kind) >= ModelCount)
        return;
    Instance instance{};
    std::copy(actor.m, actor.m + 16, instance.matrix);
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 3; ++row)
            instance.matrix[col * 4 + row] *= scale;
    instance.matrix[12] = position.x;
    instance.matrix[13] = position.y;
    instance.matrix[14] = position.z;
    instance.tint[0] = tint.r;
    instance.tint[1] = tint.g;
    instance.tint[2] = tint.b;
    instance.tint[3] = preview ? .6f : 1;
    batches[size_t(kind) + (preview ? ModelCount : 0)].push_back(instance);
    ++queued;
}

void Environment3D::Render(const float* matrix, Vec3 light, float daylight)
{
    glUseProgram(program);
    glBindVertexArray(vao);
    glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, matrix);
    glUniform3f(lightLocation, light.x, light.y, light.z);
    glUniform1f(daylightLocation, daylight);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    if (lakeVisible && lakeVertexCount > 0)
    {
        Instance identity{};
        std::copy(lakeTransform.m, lakeTransform.m + 16, identity.matrix);
        for (float& c : identity.tint)
            c = 1;
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glBindVertexArray(lakeVao);
        glBindBuffer(GL_ARRAY_BUFFER, instances);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER, sizeof(identity), &identity, GL_STREAM_DRAW);
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES, 0, lakeVertexCount, 1);
        glBindVertexArray(vao);
    }
    for (size_t i = 0; i < batches.size(); ++i)
    {
        if (batches[i].empty())
            continue;
        const bool preview = i >= ModelCount;
        if (preview)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else
            glDisable(GL_BLEND);
        glDepthMask(preview ? GL_FALSE : GL_TRUE);
        glBindBuffer(GL_ARRAY_BUFFER, instances);
        DrawCallCounter::BufferData(GL_ARRAY_BUFFER,
                                    batches[i].size() * sizeof(Instance),
                                    batches[i].data(),
                                    GL_STREAM_DRAW);
        DrawCallCounter::DrawArraysInstanced(GL_TRIANGLES,
                                             first[i % ModelCount],
                                             count[i % ModelCount],
                                             GLsizei(batches[i].size()));
    }
    Profiler::Set(PerfCounter::ModelCount, ModelCount + (lakeVertexCount > 0 ? 1 : 0));
    Profiler::Set(PerfCounter::StaticVertices, vertices.size() + lakeVertexCount);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
}

Environment3D::~Environment3D()
{
    Shutdown();
}

void Environment3D::Shutdown()
{
    if (lakeVao)
        glDeleteVertexArrays(1, &lakeVao);
    if (lakeBuffer)
        glDeleteBuffers(1, &lakeBuffer);
    lakeVao = lakeBuffer = 0;
    lakeVertexCount = 0;
    lakeReady = false;
    if (instances)
        glDeleteBuffers(1, &instances);
    if (mesh)
        glDeleteBuffers(1, &mesh);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    instances = mesh = vao = program = 0;
    vertices.clear();
    Clear();
}
} // namespace tutorial
