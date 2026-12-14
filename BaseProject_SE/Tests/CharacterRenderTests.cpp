// Hidden-window check of the actual player renderer and post shaders,
// but does not run the game, simulate gameplay or measure FPS.
#include <Windows.h>
#include "../SimpleGame/PlayerModelRenderer.h"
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

using namespace tutorial;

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

GLuint ShaderProgram(const char* vertex, const char* fragment)
{
    const char* sources[] = {vertex, fragment};
    GLuint program = glCreateProgram();
    for (int i = 0; i < 2; ++i)
    {
        GLuint shader = glCreateShader(i == 0 ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
        glShaderSource(shader, 1, sources + i, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        Require(ok != 0, "shader compile");
        glAttachShader(program, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    Require(ok != 0, "shader link");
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

void Test()
{
    PlayerModelRenderer player;
    Require(player.Initialize(), "player initialize");
    PlayerModelRenderer::ToolMotion raised, contact;
    Require(player.SampleToolMotion(.22f, raised) && player.SampleToolMotion(.46f, contact),
            "resident harvest uses an available ToolUse clip");
    Require(std::isfinite(raised.grip) && std::isfinite(contact.grip) &&
                std::abs(raised.arm - contact.arm) > .2f,
            "resident tool swing reaches distinct windup and contact poses");
    Require(glGetError() == GL_NO_ERROR, "player initialization GL error");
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
    const GLuint post = ShaderProgram(shaders::ScreenVertex, shaders::PostFragment);
    const GLuint resident = ShaderProgram(environment_shaders::Vertex, environment_shaders::Fragment);
    glDeleteProgram(resident);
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

    std::array<std::array<float, 4>, 17> fires{};
    std::vector<unsigned char> previous;
    unsigned revision = 1;
    for (unsigned clip = 0; clip < 3; ++clip)
    {
        for (unsigned view = 0; view < 3; ++view)
        {
            Transform actor;
            actor.yaw = view * 2.0943951f;
            player.Prepare(SceneMatrix::FromTransform(actor), 0, revision++, false, false, false, 0.f);
            for (int step = 1; step <= 30; ++step)
            {
                actor.position.z += clip ? (clip == 1 ? 5.f : 6.5f) / 60 : 0;
                player.Prepare(SceneMatrix::FromTransform(actor),
                               step / 60.,
                               revision - 1,
                               false,
                               clip != 0,
                               clip == 2,
                               step * .21f);
            }
            Transform follow;
            follow.position = actor.position * -1;
            const auto vp = camera * SceneMatrix::FromTransform(follow);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glViewport(0, 0, Width, Height);
            glDepthMask(GL_TRUE);
            glClearColor(.19f, .23f, .09f, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            player.Render(vp.m, {-1, 1, 1}, 1, fires, 0);
            Require(glGetError() == GL_NO_ERROR, "player render GL error");
            glBindFramebuffer(GL_FRAMEBUFFER, resolve);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glUseProgram(post);
            glBindVertexArray(screen);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, scene);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            std::vector<unsigned char> pixels(std::size_t(Width) * Height * 4);
            glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            Require(glGetError() == GL_NO_ERROR, "capture GL error");
            Require(previous.empty() || previous != pixels, "different clip/view produced identical pixels");
            previous = pixels;
            const auto path = std::wstring(L"../../Art/Blender/MonkeyRuntime_v01/") + std::to_wstring(clip) +
                              L"-" + std::to_wstring(view) + L".png";
            Save(path.c_str(), pixels);
        }
    }
    std::vector<unsigned char> neutralFace;
    for (unsigned state = 0; state < 2; ++state)
    {
        player.Prepare(SceneMatrix::Identity(),
                       0,
                       100 + state,
                       false,
                       false,
                       false,
                       0.f,
                       0,
                       0,
                       {},
                       0,
                       CharacterTool::None,
                       false,
                       state == 1);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, Width, Height);
        glDepthMask(GL_TRUE);
        glClearColor(.19f, .23f, .09f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        player.Render(camera.m, {-1, 1, 1}, 1, fires, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, resolve);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glUseProgram(post);
        glBindVertexArray(screen);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, scene);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        std::vector<unsigned char> pixels(std::size_t(Width) * Height * 4);
        glReadPixels(0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        Require(glGetError() == GL_NO_ERROR, "face render GL error");
        if (state == 0)
        {
            neutralFace = pixels;
        }
        else
        {
            Require(pixels != neutralFace, "happy face texture did not change identical-pose pixels");
        }
    }
    player.Shutdown();
    Require(!player.Ready(), "shutdown state");
    Require(player.Initialize(), "reinitialize");
    player.Shutdown();
    Require(glGetError() == GL_NO_ERROR, "resource lifetime GL error");
    glDeleteTextures(1, &black);
    glDeleteTextures(1, &scene);
    glDeleteTextures(1, &output);
    glDeleteRenderbuffers(1, &depth);
    glDeleteFramebuffers(1, &fbo);
    glDeleteFramebuffers(1, &resolve);
    glDeleteProgram(post);
    glDeleteVertexArrays(1, &screen);
}
} // namespace

int main()
{
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"CharacterHiddenTest";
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
        Test();
#ifdef TEST_FIRE_WORLD
        TestFireWorld();
#endif
        std::puts(
            "PASS: player GPU skinning, textures, locomotion frames and resource lifetime; no gameplay/FPS test.");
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
