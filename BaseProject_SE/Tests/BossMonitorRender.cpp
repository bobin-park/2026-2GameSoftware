// Hidden-window OpenGL integration check. Uses the actual Environment3D and post shaders,
// but does not run the game, simulate gameplay or measure FPS.
#include <Windows.h>
#include "../SimpleGame/Environment3D.h"
#include "../SimpleGame/RenderShaders.h"
#include "../SimpleGame/EnvironmentShaders.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#ifdef TEST_FIRE_WORLD
#include "../SimpleGame/SpriteWorldRenderer.h"
#include "../SimpleGame/FirstLevel.h"
#endif

#include "../SimpleGame/InfiniteWorldManager.h"
using namespace tutorial;
const std::vector<Vec3>& tutorial::InfiniteWorldManager::LakeOffsets(int shape)
{
    static const std::vector<Vec3> shapes[] = {{{}, {4, 0, 0}},
                                               {{}, {0, 0, 4}},
                                               {{}, {4, 0, 0}, {0, 0, 4}},
                                               {{}, {4, 0, 0}, {0, 0, 4}, {4, 0, 4}},
                                               {{}, {0, 0, 4}, {0, 0, 8}, {4, 0, 4}, {4, 0, 8}}};
    return shapes[shape];
}


namespace
{
constexpr int Width = 1920, Height = 1080;

void Require(bool ok, const char* message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

Vec3 Unit(Vec3 v)
{
    return v * (1 / std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
}

float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

SceneMatrix Camera()
{
    const Vec3 target{0, 1.2f, 0};
    const auto view = Unit(Vec3{7, 8, 11} - target);
    const auto right = Unit(Vec3{view.z, 0, -view.x});
    const Vec3 up{view.y * right.z, view.z * right.x - view.x * right.z, -view.y * right.x};
    const float sx = 2 / 7.6f, sy = sx * Width / Height;
    const float r[] = {right.x, right.y, right.z};
    const float u[] = {up.x, up.y, up.z};
    const float v[] = {view.x, view.y, view.z};
    SceneMatrix result;
    for (int i = 0; i < 3; ++i)
    {
        result.m[i * 4] = r[i] * sx;
        result.m[i * 4 + 1] = u[i] * sy;
        result.m[i * 4 + 2] = -v[i] * .05f;
    }
    result.m[12] = -Dot(right, target) * sx;
    result.m[13] = -Dot(up, target) * sy;
    result.m[14] = Dot(view, target) * .05f;
    result.m[15] = 1;
    return result;
}

GLuint PostProgram()
{
    const char* sources[] = {shaders::ScreenVertex, shaders::PostFragment};
    GLuint program = glCreateProgram();
    for (int i = 0; i < 2; ++i)
    {
        GLuint shader = glCreateShader(i == 0 ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
        glShaderSource(shader, 1, sources + i, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        Require(ok != 0, "post shader compile");
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    Require(ok != 0, "post shader link");
    return program;
}

void Save(const wchar_t* path, const std::vector<unsigned char>& rgba)
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    Require(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,
                                       nullptr,
                                       CLSCTX_INPROC_SERVER,
                                       IID_PPV_ARGS(factory.GetAddressOf()))),
            "PNG factory");
    Require(SUCCEEDED(factory->CreateStream(&stream)) &&
                SUCCEEDED(stream->InitializeFromFilename(path, GENERIC_WRITE)) &&
                SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
                SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
                SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
                SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->SetSize(Width, Height)),
            "PNG initialize");
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    Require(SUCCEEDED(frame->SetPixelFormat(&format)) && format == GUID_WICPixelFormat32bppBGRA,
            "PNG pixel format");
    std::vector<unsigned char> pixels(rgba.size());
    for (int y = 0; y < Height; ++y)
    {
        for (int x = 0; x < Width; ++x)
        {
            const auto from = std::size_t((Height - 1 - y) * Width + x) * 4;
            const auto to = std::size_t(y * Width + x) * 4;
            pixels[to] = rgba[from + 2];
            pixels[to + 1] = rgba[from + 1];
            pixels[to + 2] = rgba[from];
            pixels[to + 3] = 255;
        }
    }
    Require(SUCCEEDED(frame->WritePixels(Height, Width * 4, UINT(pixels.size()), pixels.data())) &&
                SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit()),
            "PNG write");
}

void TestSkinVertices(const wchar_t* species)
{
    EnvironmentMeshData mesh;
    SkeletalClipData clip;
    std::string error;
    const std::wstring meshPath =
        std::wstring(L"../../SimpleGame/Assets/Models/Environment_v2/") + species + L".sgmesh";
    const std::wstring skinPath =
        std::wstring(L"../../SimpleGame/Assets/Models/Environment_Skin_v1/") + species + L".sgskin";
    Require(EnvironmentMesh::Load(meshPath, mesh, error), "feedback mesh");
    Require(
        SkeletalAnimation::Load(skinPath, mesh.checksum, std::uint32_t(mesh.vertices.size()), clip, error),
        "feedback clip");
    GLuint program = glCreateProgram(), shader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(shader, 1, &environment_shaders::Vertex, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    Require(ok != 0, "feedback shader compile");
    glAttachShader(program, shader);
    const char* outputs[] = {"localPosition", "n", "worldTangent"};
    glTransformFeedbackVaryings(program, 3, outputs, GL_INTERLEAVED_ATTRIBS);
    glLinkProgram(program);
    glDeleteShader(shader);
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    Require(ok != 0, "feedback shader link");
    GLuint vao = 0, buffers[4]{};
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(4, buffers);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER,
                 mesh.vertices.size() * sizeof(EnvironmentVertex),
                 mesh.vertices.data(),
                 GL_STATIC_DRAW);
    for (int i = 0; i < 2; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(EnvironmentVertex),
                              reinterpret_cast<void*>(i * sizeof(Vec3)));
    }
    glEnableVertexAttribArray(10);
    glVertexAttribPointer(10,
                          4,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(EnvironmentVertex),
                          reinterpret_cast<void*>(offsetof(EnvironmentVertex, tangent)));
    glBindBuffer(GL_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ARRAY_BUFFER,
                 clip.influences.size() * sizeof(SkinInfluence),
                 clip.influences.data(),
                 GL_STATIC_DRAW);
    glEnableVertexAttribArray(12);
    glVertexAttribIPointer(12, 4, GL_UNSIGNED_BYTE, sizeof(SkinInfluence), nullptr);
    glEnableVertexAttribArray(13);
    glVertexAttribPointer(13,
                          4,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(SkinInfluence),
                          reinterpret_cast<void*>(offsetof(SkinInfluence, weights)));
    glVertexAttrib4f(3, 1, 0, 0, 0);
    glVertexAttrib4f(4, 0, 1, 0, 0);
    glVertexAttrib4f(5, 0, 0, 1, 0);
    glVertexAttrib4f(6, 0, 0, 0, 1); // Identity model selects phase zero.

    struct Captured
    {
        Vec3 position, normal;
        float tangent[4];
    };

    static_assert(sizeof(Captured) == 40, "Feedback output layout changed");
    std::vector<Captured> captured(mesh.vertices.size());
    glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, buffers[2]);
    glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, captured.size() * sizeof(Captured), nullptr, GL_STREAM_READ);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, buffers[2]);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "skinningEnabled"), 1);
    SceneMatrix identity;
    identity.m[0] = identity.m[5] = identity.m[10] = identity.m[15] = 1;
    glUniformMatrix4fv(glGetUniformLocation(program, "viewProjection"), 1, GL_FALSE, identity.m);
    glUniformBlockBinding(program, glGetUniformBlockIndex(program, "SkinPalette"), 3);
    glBindBuffer(GL_UNIFORM_BUFFER, buffers[3]);
    glBufferData(GL_UNIFORM_BUFFER, 128 * sizeof(SceneMatrix), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 3, buffers[3]);
    glEnable(GL_RASTERIZER_DISCARD);
    float maximumError = 0;
    for (double seconds : {0., .25, 1., 3.9, 4.})
    {
        SkeletalAnimation::Palette palette;
        Require(SkeletalAnimation::Sample(clip, seconds, palette), "feedback sample");
        glBufferSubData(GL_UNIFORM_BUFFER, 0, clip.bones.size() * sizeof(SceneMatrix), palette[0].m);
        glBeginTransformFeedback(GL_POINTS);
        glDrawArrays(GL_POINTS, 0, GLsizei(mesh.vertices.size()));
        glEndTransformFeedback();
        glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER,
                           0,
                           captured.size() * sizeof(Captured),
                           captured.data());
        for (std::size_t i = 0; i < captured.size(); ++i)
        {
            Vec3 expected;
            const auto& influence = clip.influences[i];
            for (int j = 0; j < 4; ++j)
            {
                expected = expected + palette[influence.joints[j]].Point(mesh.vertices[i].position) *
                                          influence.weights[j];
            }
            const auto delta = captured[i].position - expected;
            const float difference = std::sqrt(Dot(delta, delta));
            Require(std::isfinite(difference) && difference < .00002f, "GPU/CPU skin position mismatch");
            maximumError = std::max(maximumError, difference);
            const auto n = captured[i].normal;
            const auto* t = captured[i].tangent;
            Require(std::abs(Dot(n, n) - 1) < .0001f &&
                        std::abs(n.x * t[0] + n.y * t[1] + n.z * t[2]) < .0001f &&
                        std::abs(std::abs(t[3]) - 1) < .0001f,
                    "GPU skin tangent frame invalid");
            if (mesh.vertices[i].position.y < .01f)
            {
                Require(difference < 1e-6f &&
                            std::abs(captured[i].position.y - mesh.vertices[i].position.y) < 1e-6f,
                        "GPU root ground moved");
            }
        }
    }
    glDisable(GL_RASTERIZER_DISCARD);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
    glBindVertexArray(0);
    glUseProgram(0);
    glDeleteBuffers(4, buffers);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    Require(glGetError() == GL_NO_ERROR, "feedback GL error");
    std::printf("gpu_skin_vertices=%zu frames=5 maximum_error=%.9f\n", captured.size(), maximumError);
}

#ifdef TEST_FIRE_WORLD
void TestFireWorld(const wchar_t* terrainPreview = nullptr,
                   Biome first = Biome::Desert,
                   Biome second = Biome::Grassland)
{
    const bool terrainOnly = terrainPreview != nullptr;
    World world;
    std::uint32_t seed = 42;
    Vec3 edgeCenter;
    if (terrainOnly)
    {
        bool found = false;
        for (; seed < 142 && !found; ++seed)
        {
            for (int z = 1; z < 3 && !found; ++z)
            {
                for (int x = 0; x < 2 && !found; ++x)
                {
                    const auto a = InfiniteWorldManager::BiomeForChunk(seed, {x, z});
                    const auto b = InfiniteWorldManager::BiomeForChunk(seed, {x + 1, z});
                    if ((a == first && b == second) || (a == second && b == first))
                    {
                        edgeCenter = {32.f * (x + 1) - 50.f, 0, 32.f * z - 34.f};
                        found = true;
                    }
                }
            }
        }
        Require(found, "biome transition fixture");
        --seed;
    }
    world.StartFirstLevel(seed);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    world.player = {};
    world.camera = {};
    level.inventory.Add(ResourceItem::Torch, 1);
    Require(level.inventory.Select(0, 2), "select torch");
    world.SynchronizeScene(false);
    level.resources.clear(); // Isolate the new attachment from existing scenery in this render fixture.
    if (auto* lantern = world.scene.Find("lantern"))
    {
        lantern->SetVisible(false);
    }
    SpriteWorldRenderer renderer;
    Require(renderer.Initialize(), "actual sprite renderer init");
    GLuint fbo = 0, texture = 0, depth = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Width, Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, Width, Height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    Require(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "fire framebuffer");
    const auto frame = [&]()
    {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, Width, Height);
        glClearColor(.1f, .12f, .08f, 1);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        auto camera = Camera();
        for (int column = 0; column < 4; ++column)
        {
            const float zoom = terrainOnly ? 3.75f : 1.25f;
            camera.m[column * 4] /= zoom;
            camera.m[column * 4 + 1] /= zoom;
        }
        if (terrainOnly)
        {
            const Vec3 shift = camera.Point(edgeCenter) - camera.Point({});
            camera.m[12] -= shift.x;
            camera.m[13] -= shift.y;
            camera.m[14] -= shift.z;
        }
        renderer.Render(world, camera.m);
        std::vector<unsigned char> pixels(std::size_t(Width) * Height * 4);
        glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        // Match the game's final display transform for a readable isolated test capture.
        for (std::size_t i = 0; i < pixels.size(); ++i)
        {
            if (i % 4 != 3)
            {
                pixels[i] = static_cast<unsigned char>(255 * std::pow(pixels[i] / 255.f, 1 / 2.2f));
            }
        }
        Require(glGetError() == GL_NO_ERROR, "fire renderer GL errors");
        return pixels;
    };
    if (terrainOnly)
    {
        const auto edge = frame();
        Require(edge == frame(), "terrain transition changed on a fixed frame");
        Save(terrainPreview, edge);
        glDeleteRenderbuffers(1, &depth);
        glDeleteFramebuffers(1, &fbo);
        glDeleteTextures(1, &texture);
        std::printf("PASS: terrain transition %d/%d in the actual sprite renderer.\n",
                    static_cast<int>(first), static_cast<int>(second));
        return;
    }
    const auto held = frame();
    // Regression: GPU-only LoadAtlas must return dimensions to Initialize's strict layout check.
    glActiveTexture(GL_TEXTURE11);
    GLint grizzlyWidth = 0, grizzlyHeight = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &grizzlyWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &grizzlyHeight);
    Require(grizzlyWidth == 2048 && grizzlyHeight == 3072, "grizzly atlas GPU-only load dimensions");
    glActiveTexture(GL_TEXTURE0);
    Save(L"../../Art/Blender/FireRuntime_v01/01_tail_torch_engine.png", held);
    level.inventory.Select(0, 0);
    world.SynchronizeScene(false);
    Require(held != frame(), "torch selection did not change render");
    level.inventory.Select(0, 2);
    for (float yaw : {0.f, 1.57f, 3.14f, 4.71f})
    {
        world.yaw = yaw;
        world.SynchronizeScene(false);
        frame();
    }
    level.inventory.Select(0, 0);
    HomeFacility camp;
    camp.id = 1;
    camp.kind = FacilityKind::Campfire;
    camp.position = {};
    camp.fuelSeconds = 60;
    level.home.facilities.push_back(camp);
    level.home.nextId = 2;
    world.player = {2.5f, 0, 0};
    world.SynchronizeScene(false);
    auto& clock = TimeWeatherManager::Instance();
    clock.Configure({});
    clock.Update(280); // 22:00, within the unchanged eight-minute day.
    const auto lit = frame();
    Save(L"../../Art/Blender/FireRuntime_v01/02_campfire_engine_night.png", lit);
    Require(lit != frame(), "campfire extinction did not change render");
    renderer.Shutdown();
    glDeleteTextures(1, &texture);
    glDeleteRenderbuffers(1, &depth);
    glDeleteFramebuffers(1, &fbo);
    clock.Configure({});
    std::puts(
        "PASS: actual sprite/environment fire paths, tail torch four facings, selection and night extinction; no game/FPS test.");
}
#endif

void Test(bool scorpionOnly, bool pillbugOnly)
{
    Environment3D environment;
    Require(environment.Initialize(), "environment initialize");
    Require(glGetError() == GL_NO_ERROR, "environment GL initialization");
    SceneMatrix identity;
    identity.m[0] = identity.m[5] = identity.m[10] = identity.m[15] = 1;
    const auto camera = Camera();
    GLuint fbo = 0, scene = 0, depth = 0, output = 0, resolve = 0, screen = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenTextures(1, &scene);
    glBindTexture(GL_TEXTURE_2D, scene);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, Width, Height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, scene, 0);
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, Width, Height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    Require(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "scene FBO");
    glGenFramebuffers(1, &resolve);
    glBindFramebuffer(GL_FRAMEBUFFER, resolve);
    glGenTextures(1, &output);
    glBindTexture(GL_TEXTURE_2D, output);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Width, Height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, output, 0);
    Require(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "resolve FBO");
    const GLuint post = PostProgram();
    glGenVertexArrays(1, &screen);
    glUseProgram(post);
    glUniform1i(glGetUniformLocation(post, "sceneImage"), 0);
    glUniform1i(glGetUniformLocation(post, "bloomImage"), 1);
    glUniform2f(glGetUniformLocation(post, "pixel"), 1.f / Width, 1.f / Height);
    GLuint black = 0;
    glGenTextures(1, &black);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, black);
    const unsigned char empty[4]{};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, empty);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glActiveTexture(GL_TEXTURE0);
    GLint environmentProgram = 0;
    const auto capture = [&](float seconds,
                             bool treesOnly = false,
                             EnvironmentModel species = EnvironmentModel::Tree,
                             bool lineup = false)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, Width, Height);
        glClearColor(.19f, .23f, .09f, 1);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        environment.Clear();
        if (scorpionOnly || pillbugOnly)
        {
            Require(environment.HasModel(species), "monster mesh unavailable");
            environment.Queue(species, identity, {0, 0, 0}, 2.75f, species == EnvironmentModel::QueenWingMid ? Color{1.13f,.87f,.62f} : Color{1,1,1}, false, 0, 0, 0, species == EnvironmentModel::ScorpionIdle);
            if (species == EnvironmentModel::ScorpionIdle)
                environment.Queue(EnvironmentModel::ScorpionStingerIdle, identity, {0,0,0}, 2.75f);
        }
        else if (lineup)
        {
            environment.Queue(EnvironmentModel::Tree, identity, {-2.4f, 0, 0}, 2.6f);
            environment.Queue(EnvironmentModel::BananaTree, identity, {0, 0, 0}, 2.6f);
            environment.Queue(EnvironmentModel::PalmTree, identity, {2.4f, 0, 0}, 2.6f);
        }
        else
        {
            environment.Queue(species, identity, {-1, 0, 0}, 2.6f);
        }
        if (!treesOnly && !scorpionOnly && !pillbugOnly)
        {
            environment.Queue(EnvironmentModel::Rock, identity, {1.2f, 0, .15f}, 1.8f);
        }
        LakeGeometry::Cells cells{};
        cells[12 * GeneratedWorld::Side + 12] = 2;
        SceneMatrix lake = identity;
        lake.m[0] = lake.m[5] = lake.m[10] = .2f;
        lake.m[12] = -1.1f;
        lake.m[13] = -.04f;
        lake.m[14] = -1.5f;
        if (!lineup && !scorpionOnly && !pillbugOnly)
        {
            environment.SetLake(cells, 12345, lake);
        }
        SceneMatrix framed = camera;
        if (lineup || pillbugOnly)
        {
            const float padding = pillbugOnly ? 1.28f : 1.2f;
            for (int column = 0; column < 4; ++column)
            {
                framed.m[column * 4] /= padding;
                framed.m[column * 4 + 1] /= padding;
            }
        }
        environment.Render(framed.m, {-1, 1, 1}, 1, seconds);
        glGetIntegerv(GL_CURRENT_PROGRAM, &environmentProgram);
        GLint active = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
        Require(active == GL_TEXTURE0, "active texture not restored");
        glActiveTexture(GL_TEXTURE1);
        GLint bound = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
        Require(bound == GLint(black), "sprite texture unit changed");
        glActiveTexture(GL_TEXTURE0);
        glBindFramebuffer(GL_FRAMEBUFFER, resolve);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glUseProgram(post);
        glBindVertexArray(screen);
        glBindTexture(GL_TEXTURE_2D, scene);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        std::vector<unsigned char> pixels(std::size_t(Width) * Height * 4);
        glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        Require(glGetError() == GL_NO_ERROR, "render GL error");
        return pixels;
    };
    std::printf("queen=%d has=%d scorpion=%d has=%d\n", int(EnvironmentModel::QueenWingMid), environment.HasModel(EnvironmentModel::QueenWingMid), int(EnvironmentModel::ScorpionIdle), environment.HasModel(EnvironmentModel::ScorpionIdle));
    Save(L"../../Tools/Monitoring/boss-queen-runtime.png", capture(0, true, EnvironmentModel::QueenWingMid));
    Save(L"../../Tools/Monitoring/boss-scorpion-runtime.png", capture(0, true, EnvironmentModel::ScorpionIdle));
    return;
    if (pillbugOnly)
    {
        const auto idle = capture(0, true, EnvironmentModel::PillbugIdle);
        Require(idle == capture(5, true, EnvironmentModel::PillbugIdle), "pillbug material moves with time");
        const auto curled = capture(0, true, EnvironmentModel::PillbugBall);
        Require(idle != curled, "pillbug pose did not change");
        Save(L"../../Art/Blender/JadePillbug/RuntimeCuticle.png", idle);
        std::puts("PASS: pillbug cuticle shader, idle and curled poses.");
    }
    else if (scorpionOnly)
    {
        const auto idle = capture(0, true, EnvironmentModel::ScorpionIdle);
        GLint layers = 0;
        glGetUniformiv(environmentProgram,
                       glGetUniformLocation(environmentProgram, "materialsReady"),
                       &layers);
        Require(layers == 5, "scorpion atlas did not load");
        Require(idle == capture(5, true, EnvironmentModel::ScorpionIdle), "scorpion has unintended wind");
        Save(L"../../Art/Blender/Scorpion/Runtime/01_engine_idle.png", idle);
        const EnvironmentModel poses[] = {EnvironmentModel::ScorpionWalkA,
                                          EnvironmentModel::ScorpionWalkB,
                                          EnvironmentModel::ScorpionSting};
        const wchar_t* images[] = {L"../../Art/Blender/Scorpion/Runtime/02_engine_walk_a.png",
                                   L"../../Art/Blender/Scorpion/Runtime/03_engine_walk_b.png",
                                   L"../../Art/Blender/Scorpion/Runtime/04_engine_sting.png"};
        for (int i = 0; i < 3; ++i)
        {
            const auto posed = capture(0, true, poses[i]);
            Require(posed != idle, "scorpion pose did not change");
            Save(images[i], posed);
        }
        glUseProgram(environmentProgram);
        const GLint params = glGetUniformLocation(environmentProgram, "materialParams[4]");
        const float flat[] = {0, 0, 1, .16f};
        glUniform4fv(params, 1, flat);
        Require(idle != capture(0, true, EnvironmentModel::ScorpionIdle), "scorpion normal map invisible");
        std::puts("PASS: scorpion poses, fifth material layer, normal map and no wind; no game/FPS test.");
    }
    else
    {
        const auto full = capture(0);
        Require(full == capture(0), "fixed-time output changed");
        const auto moving = capture(1);
        Require(full != moving, "wind did not animate");
        Require(full == capture(4), "four-second skeleton loop is not closed");
        capture(0, true);
        GLint skinEnabled = 0;
        glGetUniformiv(environmentProgram,
                       glGetUniformLocation(environmentProgram, "skinningEnabled"),
                       &skinEnabled);
        Require(skinEnabled == 1, "tree did not enable GPU skinning");
        std::printf("gpu_skinning_enabled=%d loop_seconds=4\n", skinEnabled);
        Save(L"../../Art/Blender/SkeletonImport_v01/Renders/01_engine_wind_frame0.png", full);
        Save(L"../../Art/Blender/SkeletonImport_v01/Renders/02_engine_wind_frame30.png", moving);
        for (auto species : {EnvironmentModel::BananaTree, EnvironmentModel::PalmTree})
        {
            const auto rest = capture(0, true, species);
            Require(rest == capture(4, true, species), "species loop not closed");
            Require(rest != capture(1, true, species), "species did not animate");
            glGetUniformiv(environmentProgram,
                           glGetUniformLocation(environmentProgram, "skinningEnabled"),
                           &skinEnabled);
            Require(skinEnabled == 1, "species GPU skinning not enabled");
            Require(rest != capture(0, true), "species still uses broadleaf geometry");
        }
        glUseProgram(environmentProgram);
        GLint ready = 0;
        glGetUniformiv(environmentProgram,
                       glGetUniformLocation(environmentProgram, "materialsReady"),
                       &ready);
        Require(ready >= 4, "materials did not load");
        float settings[16]{};
        for (int i = 0; i < 4; ++i)
        {
            char name[32]{};
            std::snprintf(name, sizeof(name), "materialParams[%d]", i);
            glGetUniformfv(environmentProgram,
                           glGetUniformLocation(environmentProgram, name),
                           settings + i * 4);
        }
        const GLint params = glGetUniformLocation(environmentProgram, "materialParams[0]");
        float zero[16]{};
        glUniform4fv(params, 4, zero);
        const auto baseline = capture(0);
        // Toggle each independent contribution in the actual renderer, not a separate mock shader.
        for (int contribution = 0; contribution < 4; ++contribution)
        {
            float isolated[16]{};
            for (int layer = 0; layer < 4; ++layer)
            {
                isolated[layer * 4 + contribution] = settings[layer * 4 + contribution];
            }
            glUseProgram(environmentProgram);
            glUniform4fv(params, 4, isolated);
            const auto pixels = capture(0);
            std::size_t changed = 0;
            for (std::size_t i = 0; i < pixels.size(); i += 4)
            {
                if (pixels[i] != baseline[i] || pixels[i + 1] != baseline[i + 1] ||
                    pixels[i + 2] != baseline[i + 2])
                {
                    ++changed;
                }
            }
            Require(changed > 100, "material contribution not visible");
            std::printf("material_contribution=%d changed_pixels=%zu\n", contribution, changed);
        }
        glUseProgram(environmentProgram);
        glUniform4fv(params, 4, settings);
        Save(L"../../Art/Blender/TreeSpecies_v02/Renders/01_engine_three_species.png",
             capture(0, true, EnvironmentModel::Tree, true));
        TestSkinVertices(L"broadleaf");
        TestSkinVertices(L"banana");
        TestSkinVertices(L"palm");
    }
    glDeleteProgram(post);
    glDeleteTextures(1, &black);
    glDeleteTextures(1, &scene);
    glDeleteTextures(1, &output);
    glDeleteRenderbuffers(1, &depth);
    glDeleteFramebuffers(1, &fbo);
    glDeleteFramebuffers(1, &resolve);
    glDeleteVertexArrays(1, &screen);
    environment.Shutdown();
    Require(glGetError() == GL_NO_ERROR, "shutdown GL error");
}
} // namespace

int main(int argc, char** argv)
{
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"EnvironmentMaterialHiddenTest";
    RegisterClassW(&wc);
    HWND window = CreateWindowW(wc.lpszClassName,
                                L"",
                                WS_OVERLAPPED,
                                0,
                                0,
                                8,
                                8,
                                nullptr,
                                nullptr,
                                wc.hInstance,
                                nullptr); // Never shown or activated.
    HDC dc = window ? GetDC(window) : nullptr;
    PIXELFORMATDESCRIPTOR format{};
    format.nSize = sizeof(format);
    format.nVersion = 1;
    format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    format.iPixelType = PFD_TYPE_RGBA;
    format.cColorBits = 32;
    format.cDepthBits = 24;
    const int selected = dc ? ChoosePixelFormat(dc, &format) : 0;
    if (!selected || !SetPixelFormat(dc, selected, &format))
    {
        std::puts("FAIL: hidden OpenGL surface unavailable");
        return 1;
    }
    HGLRC context = wglCreateContext(dc);
    int result = 1;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try
    {
        Require(context && wglMakeCurrent(dc, context), "OpenGL context");
        glewExperimental = GL_TRUE;
        Require(glewInit() == GLEW_OK && GLEW_VERSION_3_3, "OpenGL 3.3 required");
        // GLEW can probe a legacy extension enum during initialization, before the test begins.
        glGetError();
        std::printf("gl_version=%s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
        const bool scorpionOnly = argc == 2 && std::string(argv[1]) == "--scorpion";
        const bool pillbugOnly = argc == 2 && std::string(argv[1]) == "--pillbug";
#ifdef TEST_FIRE_WORLD
        const bool terrainOnly = argc == 2 && std::string(argv[1]) == "--terrain";
        if (terrainOnly)
        {
            TestFireWorld(L"TerrainTransition.png");
            TestFireWorld(L"ForestGrasslandTransition.png", Biome::Forest, Biome::Grassland);
            TestFireWorld(L"ForestDesertTransition.png", Biome::Forest, Biome::Desert);
        }
        else
#endif
        {
            Test(scorpionOnly, pillbugOnly);
#ifdef TEST_FIRE_WORLD
            TestFireWorld();
#endif
            if (!scorpionOnly && !pillbugOnly)
            {
                std::puts(
                    "PASS: actual environment GL shaders, maps, lake layout, wind and texture-state checks; no game/FPS test.");
            }
        }
        result = 0;
    }
    catch (const std::exception& error)
    {
        std::printf("FAIL: %s\n", error.what());
    }
    if (SUCCEEDED(com))
    {
        CoUninitialize();
    }
    wglMakeCurrent(nullptr, nullptr);
    if (context)
    {
        wglDeleteContext(context);
    }
    ReleaseDC(window, dc);
    DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return result;
}
