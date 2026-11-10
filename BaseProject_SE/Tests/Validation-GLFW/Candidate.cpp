/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/

#include "stdafx.h"
#include <iostream>
#include "Dependencies\glew.h"
#define GLFW_INCLUDE_NONE
#include "../ThirdParty/GLFW/glfw-3.4/include/GLFW/glfw3.h"

#include "TutorialWorld.h"
#include "GameManager.h"
#include "Renderer.h"
#include "DrawCallCounter.h"
#include "GpuProfiler.h"
#include "GameMonitor.h"
#include <chrono>
#include <algorithm>
#include <memory>
#include <exception>
#ifdef _WIN32
#include <Windows.h>
#endif

namespace
{
GLFWwindow* window = nullptr;
tutorial::World* world = nullptr; // Non-owning; GameManager owns the gameplay world.
std::unique_ptr<tutorial::Renderer> view;
tutorial::Input input;
tutorial::GameMonitor monitor;
using Clock = std::chrono::steady_clock;
Clock::time_point previous;
double accumulator = 0;
bool closing = false;
int clickX = 0, clickY = 0;
int pointerX = 0, pointerY = 0, viewportWidth = 1280, viewportHeight = 800;
bool pointerKnown = false;

void Close()
{
    closing = true;
    monitor.Stop();
    if (view)
        view->Shutdown();
    input.Clear();
    tutorial::Profiler::Shutdown();
}

void Resize(int w, int h)
{
    viewportWidth = std::max(1, w);
    viewportHeight = std::max(1, h);
    if (view)
        view->Resize(w, h);
}

void Key(GLFWwindow*, int key, int, int action, int)
{
    if (action == GLFW_REPEAT)
        return;
    int code = key >= GLFW_KEY_A && key <= GLFW_KEY_Z              ? key - GLFW_KEY_A + 'a'
               : key >= GLFW_KEY_0 && key <= GLFW_KEY_9            ? key - GLFW_KEY_0 + '0'
               : key == GLFW_KEY_ESCAPE                            ? 27
               : key == GLFW_KEY_TAB                               ? '\t'
               : key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER ? '\r'
               : key == GLFW_KEY_SPACE                             ? ' '
                                                                   : -1;
    if (code >= 0)
        input.Key(static_cast<unsigned char>(code), action == GLFW_PRESS);
}

void Focus(GLFWwindow*, int focused)
{
    input.Clear();
    pointerKnown = false;
    accumulator = 0;
    previous = Clock::now();
    if (!focused && world)
    {
        world->giraffe.Cancel();
        world->neckAction.Reset();
        world->paused = true;
    }
}

void Pointer(GLFWwindow* handle, double x, double y)
{
    int width, height;
    glfwGetWindowSize(handle, &width, &height);
    pointerX = static_cast<int>(x * viewportWidth / std::max(1, width));
    pointerY = static_cast<int>(y * viewportHeight / std::max(1, height));
    pointerKnown = true;
}

void Mouse(GLFWwindow* handle, int button, int action, int)
{
    double x, y;
    glfwGetCursorPos(handle, &x, &y);
    Pointer(handle, x, y);
    if (button == GLFW_MOUSE_BUTTON_LEFT)
    {
        input.leftHeld = action == GLFW_PRESS;
        input.leftReleased = action == GLFW_RELEASE;
        if (action == GLFW_PRESS)
        {
            clickX = pointerX;
            clickY = pointerY;
            input.moveClicked = true;
        }
    }
}

void Wheel(GLFWwindow*, double, double direction)
{
    if (world)
        world->zoom = std::max(8.f, std::min(30.f, world->zoom - static_cast<float>(direction) * 1.5f));
}
} // namespace

void RenderScene(void)
{
    if (!closing && view && world)
    {
        tutorial::DrawCallCounter::BeginFrame();
        tutorial::GpuProfiler::Poll();
        {
            tutorial::CpuScope scope(tutorial::CpuMetric::Render);
            view->Render(*world);
        }
        {
            tutorial::CpuScope scope(tutorial::CpuMetric::Present);
            glfwSwapBuffers(window);
        }
        tutorial::DrawCallCounter::EndFrame();
        static int validationFrames = 0;
        if (++validationFrames >= 360) glfwSetWindowShouldClose(window, GLFW_TRUE);
    }
}

void Idle(void)
{
    if (closing)
        return;

    auto now = Clock::now();
    double dt = std::chrono::duration<double>(now - previous).count();
    previous = now;

    accumulator += std::min(dt, .1);
    input.sprintHeld = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                       glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

    constexpr double step = 1.0 / 60.0;

    while (accumulator >= step)
    {
        input.pointerValid = pointerKnown && pointerX >= 0 && pointerX < viewportWidth && pointerY >= 0 &&
                             pointerY < viewportHeight;
        if (input.pointerValid)
        {
            input.pointerUIX = pointerX * 1280.f / viewportWidth;
            input.pointerUIY = pointerY * 800.f / viewportHeight;
            input.cursorWorld = tutorial::GiraffeController::GroundPoint(pointerX,
                                                                         pointerY,
                                                                         viewportWidth,
                                                                         viewportHeight,
                                                                         world->camera,
                                                                         world->ViewZoom());
            if (input.moveClicked)
            {
                input.clickUIX = clickX * 1280.f / viewportWidth;
                input.clickUIY = clickY * 800.f / viewportHeight;
                input.moveTarget = tutorial::GiraffeController::GroundPoint(clickX,
                                                                            clickY,
                                                                            viewportWidth,
                                                                            viewportHeight,
                                                                            world->camera,
                                                                            world->ViewZoom());
            }
        }
        tutorial::GameManager::Instance().Update(static_cast<float>(step), input);
        // Loading commits a new World only after complete validation.
        world = &tutorial::GameManager::Instance().GetWorld();
        accumulator -= step;
    }

    if (world->QuitRequested())
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }

    monitor.Update(*world);
}

int main()
{
    glfwSetErrorCallback(
        [](int code, const char* message)
        {
            std::cerr << "GLFW " << code << ": " << message << '\n';
        });
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    // Existing HUD needs compatibility arrays; core-profile conversion is separate.
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_SAMPLES, 0);
    window = glfwCreateWindow(1280, 800, u8"가시울 — 생활 RPG 프로토타입", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    struct WindowLifetime
    {
        ~WindowLifetime()
        {
            Close();
            view.reset();
            tutorial::GameManager::Instance().Shutdown();
            glfwDestroyWindow(window);
            glfwTerminate();
        }
    } lifetime;

    glfwMakeContextCurrent(window);
    glfwSwapInterval(0); // Explicit CPU 60 Hz pacing; uncapped profiling remains unrestricted.
    SetConsoleOutputCP(CP_UTF8);

    const GLenum glewResult = glewInit();
    if (glewResult != GLEW_OK)
    {
        std::cerr << "그래픽 초기화 실패: " << glewGetErrorString(glewResult) << "\n";
        return 1;
    }

    if (!glewIsSupported("GL_VERSION_3_3"))
    {
        std::cerr << "OpenGL 3.3 이상을 지원하는 그래픽 환경이 필요합니다.\n";
        return 1;
    }

    std::string graphics = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    graphics += " / ";
    graphics += reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    graphics += " / ";
    graphics += reinterpret_cast<const char*>(glGetString(GL_VERSION));
    tutorial::Profiler::Initialize(graphics);

    tutorial::GameManager::Instance().Initialize(42);
    world = &tutorial::GameManager::Instance().GetWorld();
    view.reset(new tutorial::Renderer());
    if (!view->Initialize(*world))
    {
        std::cerr << "튜토리얼 렌더러 초기화에 실패했습니다.\n";
        view.reset();
        tutorial::Profiler::Shutdown();
        return 1;
    }
    view->Resize(1280, 800);
    try
    {
        monitor.Start();
    }
    catch (const std::exception& error)
    {
        monitor.Stop();
        std::cerr << "[monitor] Startup disabled: " << error.what() << '\n';
    }
    monitor.Update(*world);
    previous = Clock::now();
    glfwSetKeyCallback(window, Key);
    glfwSetWindowFocusCallback(window, Focus);
    glfwSetCursorEnterCallback(window,
                               [](GLFWwindow*, int entered)
                               {
                                   if (!entered)
                                   {
                                       pointerKnown = false;
                                       input.Clear();
                                   }
                               });
    glfwSetMouseButtonCallback(window, Mouse);
    glfwSetScrollCallback(window, Wheel);
    glfwSetCursorPosCallback(window, Pointer);
    glfwSetFramebufferSizeCallback(window,
                                   [](GLFWwindow*, int w, int h)
                                   {
                                       Resize(w, h);
                                   });
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    Resize(width, height);
    const bool uncapped = tutorial::Profiler::Uncapped();
    auto deadline = Clock::now();
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (glfwWindowShouldClose(window))
            break;
        if (!glfwGetWindowAttrib(window, GLFW_FOCUSED) || glfwGetWindowAttrib(window, GLFW_ICONIFIED))
        {
            Focus(window, GLFW_FALSE);
            glfwWaitEventsTimeout(.1);
            deadline = Clock::now();
            continue;
        }
        if (!uncapped)
        {
            const double wait = std::chrono::duration<double>(deadline - Clock::now()).count();
            if (wait > 0)
            {
                glfwWaitEventsTimeout(wait);
                continue;
            }
        }
        if (pointerKnown)
        {
            double x, y;
            glfwGetCursorPos(window, &x, &y);
            Pointer(window, x, y);
        }
        Idle();
        RenderScene();
        deadline += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / 60.0));
        if (deadline < Clock::now())
            deadline = Clock::now();
    }
    return 0;
}
