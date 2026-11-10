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
#include "Dependencies\freeglut.h"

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

void KeyDown(unsigned char key, int, int)
{
    input.Key(key, true);
}

void KeyUp(unsigned char key, int, int)
{
    input.Key(key, false);
}

void Entry(int state)
{
    if (state == GLUT_LEFT)
    {
        pointerKnown = false;
        input.Clear();
    }
}

void Pointer(int x, int y)
{
    pointerX = x;
    pointerY = y;
    pointerKnown = true;
}

void Mouse(int button, int state, int x, int y)
{
    Pointer(x, y);
    if (button == GLUT_LEFT_BUTTON)
    {
        input.leftHeld = state == GLUT_DOWN;
        input.leftReleased = state == GLUT_UP;
    }
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
    {
        clickX = x;
        clickY = y;
        input.moveClicked = true;
    }
}

void Wheel(int, int direction, int, int)
{
    if (world)
        world->zoom = std::max(8.f, std::min(30.f, world->zoom - direction * 1.5f));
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
            glutSwapBuffers();
        }
        tutorial::DrawCallCounter::EndFrame();
        static int validationFrames = 0;
        if (++validationFrames >= 360) glutLeaveMainLoop();
    }
}

void Idle(void)
{
    if (closing)
        return;

    auto now = Clock::now();
    double dt = std::chrono::duration<double>(now - previous).count();
    previous = now;

#ifdef _WIN32
    DWORD foregroundProcess = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
    if (foregroundProcess != GetCurrentProcessId())
    {
        input.Clear();
        world->giraffe.Cancel();
        world->neckAction.Reset();
        world->paused = true;
        accumulator = 0;
        monitor.Update(*world);
        glutPostRedisplay();
        return;
    }
#endif

    accumulator += std::min(dt, .1);
    // Poll both Shift keys every tick, including Shift pressed after WASD.
#ifdef _WIN32
    input.sprintHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
#endif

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
        Close();
        glutLeaveMainLoop();
        return;
    }

    monitor.Update(*world);
    glutPostRedisplay();
}

void Tick(int)
{
    Idle();
    if (!closing)
        glutTimerFunc(16, Tick, 0);
}

int main(int argc, char** argv)
{
    // Initialize GL things
    glutInit(&argc, argv);
    glutInitContextVersion(3, 3);
    // World rendering uses shaders; the batched HUD still uses compatibility client arrays.
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
    glutInitWindowPosition(0, 0);
    glutInitWindowSize(1280, 800);
    glutCreateWindow("SimpleGame");
    SetWindowTextW(WindowFromDC(wglGetCurrentDC()), L"가시울 — 생활 RPG 프로토타입");
    SetConsoleOutputCP(CP_UTF8);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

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
    glutIgnoreKeyRepeat(1);

    glutDisplayFunc(RenderScene);
    if (tutorial::Profiler::Uncapped())
        glutIdleFunc(Idle);
    else
        glutTimerFunc(16, Tick, 0);
    glutKeyboardFunc(KeyDown);
    glutKeyboardUpFunc(KeyUp);
    glutEntryFunc(Entry);
    glutMouseWheelFunc(Wheel);
    glutMouseFunc(Mouse);
    glutMotionFunc(Pointer);
    glutPassiveMotionFunc(Pointer);
    glutReshapeFunc(Resize);
    glutCloseFunc(Close);

    glutMainLoop();

    monitor.Stop();
    view.reset();
    world = nullptr;
    tutorial::GameManager::Instance().Shutdown();
    tutorial::Profiler::Shutdown();

    return 0;
}
