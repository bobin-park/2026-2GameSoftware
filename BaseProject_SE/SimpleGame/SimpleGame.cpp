/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)

This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.zz
*/

#include "stdafx.h"
#include <iostream>
#include "Dependencies\glew.h"
#include <Windows.h>
#include <mmsystem.h>
#define GLFW_INCLUDE_NONE
#include "../ThirdParty/GLFW/glfw-3.4/include/GLFW/glfw3.h"

#include "TutorialWorld.h"
#include "GameManager.h"
#include "SaveSystem.h"
#include "TimeWeatherManager.h"
#include "FirstLevel.h"
#include "Renderer.h"
#include "DrawCallCounter.h"
#include "GpuProfiler.h"
#include "GameMonitor.h"
#include <chrono>
#include <vector>
#include <algorithm>
#include <memory>
#include <exception>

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
constexpr double newGameRevealSeconds = 1.25;
float newGameReveal = 1.f;
bool closing = false;
bool startMenuOpen = true;
bool hasEnteredGame = false;
bool audioInitialized = false;
bool soundEnabled = true;
bool hasSavedGame = false;
std::string startMenuError;
int clickX = 0, clickY = 0;
int pointerX = 0, pointerY = 0, viewportWidth = 1280, viewportHeight = 800;
bool pointerKnown = false;

struct SoundEffect
{
    const wchar_t* filename;
    const wchar_t* alias;
    bool ready;
};

SoundEffect playerHitEffect{L"player-hit.wav", L"player_hit", false};
SoundEffect playerFootstepEffect{L"player-footstep.wav", L"player_footstep", false};
SoundEffect residentGreetingEffect{L"resident-greeting.wav", L"resident_greeting", false};
SoundEffect questCompleteEffect{L"quest-complete.wav", L"quest_complete", false};
SoundEffect monsterEffects[] = {{L"bee-attack.wav", L"bee_attack", false},
                               {L"scorpion-sting.wav", L"scorpion_sting", false},
                               {L"pillbug-roll.wav", L"pillbug_roll", false},
                               {L"pillbug-impact.wav", L"pillbug_impact", false}};

SoundEffect effects[] = {{L"harvest.wav", L"harvest_fx", false},
                         {L"stone-hit.wav", L"stone_hit", false},
                         {L"stone-break.wav", L"stone_break", false},
                         {L"wood-chop.wav", L"wood_chop", false},
                         {L"wood-split.wav", L"wood_split", false},
                         {L"carrot-pull.wav", L"carrot_pull", false},
                         {L"bucket-fill.wav", L"bucket_fill", false},
                         {L"furniture-place.wav", L"furniture_place", false},
                         {L"tile-place.wav", L"tile_place", false}};

std::wstring musicDirectory;
bool selectedNightMusic = false;
bool musicSelected = false;

void UpdateVillageMusic()
{
    const bool night = tutorial::TimeWeatherManager::Instance().State().isNight;
    if (!soundEnabled || musicDirectory.empty() || (musicSelected && selectedNightMusic == night))
    {
        return;
    }
    selectedNightMusic = night;
    musicSelected = true;
    const std::wstring track = musicDirectory + (night ? L"village-night.wav" : L"village-afternoon.wav");
    if (!PlaySoundW(track.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_LOOP | SND_NODEFAULT))
    {
        std::wcerr << L"Cannot start village music: " << track << L'\n';
    }
}

struct WeatherLoop
{
    HWAVEOUT device = nullptr;
    WAVEHDR header{};
    std::vector<char> samples;
    bool playing = false;
};

WeatherLoop rainAudio;
WeatherLoop snowAudio;
WeatherLoop dustAudio;

bool LoadWeatherAudio(WeatherLoop& audio, std::wstring path)
{
    HMMIO file = mmioOpenW(&path[0], nullptr, MMIO_READ | MMIO_ALLOCBUF);
    if (!file)
    {
        return false;
    }

    MMCKINFO riff{};
    riff.fccType = mmioFOURCC('W', 'A', 'V', 'E');
    MMCKINFO formatChunk{};
    formatChunk.ckid = mmioFOURCC('f', 'm', 't', ' ');
    MMCKINFO dataChunk{};
    dataChunk.ckid = mmioFOURCC('d', 'a', 't', 'a');
    PCMWAVEFORMAT pcm{};
    const bool valid = mmioDescend(file, &riff, nullptr, MMIO_FINDRIFF) == 0 &&
                       mmioDescend(file, &formatChunk, &riff, MMIO_FINDCHUNK) == 0 &&
                       formatChunk.cksize >= sizeof(pcm) &&
                       mmioRead(file, reinterpret_cast<char*>(&pcm), sizeof(pcm)) == sizeof(pcm) &&
                       pcm.wf.wFormatTag == WAVE_FORMAT_PCM &&
                       mmioAscend(file, &formatChunk, 0) == 0 &&
                       mmioDescend(file, &dataChunk, &riff, MMIO_FINDCHUNK) == 0 &&
                       dataChunk.cksize > 0 && dataChunk.cksize <= 8u * 1024u * 1024u;
    if (valid)
    {
        audio.samples.resize(dataChunk.cksize);
        if (mmioRead(file, audio.samples.data(), static_cast<LONG>(audio.samples.size())) !=
            static_cast<LONG>(audio.samples.size()))
        {
            audio.samples.clear();
        }
    }
    mmioClose(file, 0);
    if (audio.samples.empty())
    {
        return false;
    }

    const WAVEFORMATEX format{pcm.wf.wFormatTag, pcm.wf.nChannels, pcm.wf.nSamplesPerSec,
                              pcm.wf.nAvgBytesPerSec, pcm.wf.nBlockAlign, pcm.wBitsPerSample, 0};
    if (waveOutOpen(&audio.device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
    {
        audio.device = nullptr;
        return false;
    }
    audio.header.lpData = audio.samples.data();
    audio.header.dwBufferLength = static_cast<DWORD>(audio.samples.size());
    audio.header.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
    audio.header.dwLoops = MAXDWORD;
    if (waveOutPrepareHeader(audio.device, &audio.header, sizeof(audio.header)) != MMSYSERR_NOERROR)
    {
        waveOutClose(audio.device);
        audio.device = nullptr;
        return false;
    }
    return true;
}

void SetWeatherAudioActive(WeatherLoop& audio, bool active)
{
    if (!audio.device || audio.playing == active)
    {
        return;
    }

    audio.playing = active;
    if (active)
    {
        if (waveOutWrite(audio.device, &audio.header, sizeof(audio.header)) != MMSYSERR_NOERROR)
        {
            std::cerr << "Cannot play weather ambience.\n";
        }
    }
    else
    {
        waveOutReset(audio.device);
    }
}

void UpdateWeatherAudio()
{
    SetWeatherAudioActive(dustAudio, !startMenuOpen && soundEnabled && view && view->ShowsYellowDust());
    SetWeatherAudioActive(snowAudio, !startMenuOpen && soundEnabled && view && view->ShowsSnow());
    SetWeatherAudioActive(rainAudio, !startMenuOpen && soundEnabled && view && view->ShowsRain());
}

void CloseWeatherAudio(WeatherLoop& audio)
{
    if (!audio.device)
    {
        return;
    }
    waveOutReset(audio.device);
    waveOutUnprepareHeader(audio.device, &audio.header, sizeof(audio.header));
    waveOutClose(audio.device);
    audio.device = nullptr;
}

std::wstring AudioDirectory()
{
    wchar_t executable[32768];
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    if (length == 0 || length >= 32768)
    {
        std::cerr << "Cannot locate the executable for village music.\n";
        return {};
    }

    std::wstring track(executable, length);
    track.resize(track.find_last_of(L"\\/") + 1);
    return track + L"Assets\\Audio\\";
}

void StartGameAudio()
{
    const auto& track = musicDirectory;
    if (!soundEnabled || track.empty() || audioInitialized)
    {
        return;
    }
    audioInitialized = true;
    const auto openEffect = [&](SoundEffect& effect)
    {
        const std::wstring command = L"open \"" + track + effect.filename
                                     + L"\" type waveaudio alias " + effect.alias;
        effect.ready = mciSendStringW(command.c_str(), nullptr, 0, nullptr) == 0;
        if (!effect.ready)
        {
            std::wcerr << L"Cannot open sound effect: " << effect.filename << L'\n';
        }
    };
    for (auto& effect : effects)
    {
        openEffect(effect);
    }
    for (auto& effect : monsterEffects)
    {
        openEffect(effect);
    }
    openEffect(playerHitEffect);
    openEffect(playerFootstepEffect);
    openEffect(residentGreetingEffect);
    openEffect(questCompleteEffect);

    if (!LoadWeatherAudio(dustAudio, track + L"yellow-dust.wav"))
    {
        std::cerr << "Cannot load yellow dust ambience.\n";
    }
    if (!LoadWeatherAudio(rainAudio, track + L"rain-shower.wav"))
    {
        std::cerr << "Cannot load rain ambience.\n";
    }
    if (!LoadWeatherAudio(snowAudio, track + L"snowfall.wav"))
    {
        std::cerr << "Cannot load snowfall ambience.\n";
    }
    UpdateWeatherAudio();
    UpdateVillageMusic();
}

void Close()
{
    closing = true;
    for (const auto& effect : effects)
    {
        if (effect.ready)
        {
            mciSendStringW((std::wstring(L"close ") + effect.alias).c_str(), nullptr, 0, nullptr);
        }
    }
    if (residentGreetingEffect.ready)
    {
        mciSendStringW(L"close resident_greeting", nullptr, 0, nullptr);
    }
    for (const auto& effect : monsterEffects)
    {
        if (effect.ready)
        {
            mciSendStringW((std::wstring(L"close ") + effect.alias).c_str(), nullptr, 0, nullptr);
        }
    }
    if (playerHitEffect.ready)
    {
        mciSendStringW(L"close player_hit", nullptr, 0, nullptr);
    }
    if (playerFootstepEffect.ready)
    {
        mciSendStringW(L"close player_footstep", nullptr, 0, nullptr);
    }
    if (questCompleteEffect.ready)
    {
        mciSendStringW(L"close quest_complete", nullptr, 0, nullptr);
    }
    CloseWeatherAudio(dustAudio);
    CloseWeatherAudio(rainAudio);
    CloseWeatherAudio(snowAudio);
    PlaySoundW(nullptr, nullptr, 0);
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
#ifndef NDEBUG
    if (!startMenuOpen && key == GLFW_KEY_F7)
    {
        input.Key(tutorial::Input::DebugNextSeason, action == GLFW_PRESS);
        return;
    }
    if (!startMenuOpen && key == GLFW_KEY_F8 && action == GLFW_PRESS && view)
    {
        glfwSetWindowTitle(window, view->CycleWeatherPreview());
        UpdateWeatherAudio();
        return;
    }
#endif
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
    if (world && !startMenuOpen)
    {
        const float zoom = std::min(tutorial::World::MaximumViewZoom, world->zoom);
        world->zoom = std::max(tutorial::World::MinimumViewZoom,
                               std::min(tutorial::World::MaximumViewZoom,
                                        zoom - static_cast<float>(direction) * 1.5f));
    }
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
            if (startMenuOpen)
            {
                const auto hovered = pointerKnown
                    ? tutorial::Renderer::StartButtonAt(pointerX * 1280.f / viewportWidth,
                                                        pointerY * 800.f / viewportHeight)
                    : tutorial::Renderer::StartButton::None;
                view->RenderStartMenu(hovered, hasSavedGame, soundEnabled, startMenuError);
            }
            else
            {
                view->Render(*world, newGameReveal);
            }
        }
        {
            tutorial::CpuScope scope(tutorial::CpuMetric::Present);
            glfwSwapBuffers(window);
        }
        tutorial::DrawCallCounter::EndFrame();
    }
}

void Idle(void)
{
    if (closing)
        return;

    auto now = Clock::now();
    double dt = std::chrono::duration<double>(now - previous).count();
    previous = now;

    if (startMenuOpen)
    {
        if (input.moveClicked)
        {
            using Button = tutorial::Renderer::StartButton;
            const auto button = tutorial::Renderer::StartButtonAt(clickX * 1280.f / viewportWidth,
                                                                  clickY * 800.f / viewportHeight);
            if (button == Button::Quit)
            {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
            else if (button == Button::Sound)
            {
                soundEnabled = !soundEnabled;
                if (soundEnabled)
                {
                    UpdateVillageMusic();
                }
                else
                {
                    PlaySoundW(nullptr, nullptr, 0);
                    musicSelected = false;
                }
            }
            else if (button == Button::NewGame ||
                     (button == Button::Continue && hasSavedGame &&
                      tutorial::GameManager::Instance().Load(startMenuError)))
            {
                if (button == Button::NewGame && hasEnteredGame)
                {
                    tutorial::GameManager::Instance().Initialize();
                }
                world = &tutorial::GameManager::Instance().GetWorld();
                hasEnteredGame = true;
                startMenuOpen = false;
                newGameReveal = button == Button::NewGame ? 0.f : 1.f;
                input.Clear();
                StartGameAudio();
                accumulator = 0;
            }
        }
        monitor.Update(*world, startMenuOpen, newGameReveal < 1.f);
        input.Consume();
        return;
    }

    if (newGameReveal < 1.f)
    {
        newGameReveal = std::min(1.f, newGameReveal + static_cast<float>(std::min(dt, .05) / newGameRevealSeconds));
    }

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
        if (world->paused && input.pressed['l'])
        {
            const DWORD attributes = GetFileAttributesW(tutorial::SaveSystem::DefaultPath().c_str());
            hasSavedGame = attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
            startMenuError.clear();
            startMenuOpen = true;
            UpdateWeatherAudio();
            mciSendStringW(L"stop all", nullptr, 0, nullptr);
            input.Clear();
            accumulator = 0;
            return;
        }
        tutorial::GameManager::Instance().Update(static_cast<float>(step), input);
        // Loading commits a new World only after complete validation.
        world = &tutorial::GameManager::Instance().GetWorld();
        UpdateVillageMusic();
        UpdateWeatherAudio();
        if (world->firstLevel && world->firstLevel->playerHitSoundPending)
        {
            world->firstLevel->playerHitSoundPending = false;
            if (soundEnabled && playerHitEffect.ready)
            {
                mciSendStringW(L"play player_hit from 0", nullptr, 0, nullptr);
            }
        }
        if (world->playerFootstepPending)
        {
            world->playerFootstepPending = false;
            if (soundEnabled && playerFootstepEffect.ready)
            {
                mciSendStringW(L"play player_footstep from 0", nullptr, 0, nullptr);
            }
        }
        if (world->residentGreetingPending)
        {
            world->residentGreetingPending = false;
            if (soundEnabled && residentGreetingEffect.ready)
            {
                mciSendStringW(L"play resident_greeting from 0", nullptr, 0, nullptr);
            }
        }
        if (auto* level = world->firstLevel.get())
        {
            if (level->questCompleteSoundPending)
            {
                level->questCompleteSoundPending = false;
                if (soundEnabled && questCompleteEffect.ready)
                {
                    mciSendStringW(L"play quest_complete from 0", nullptr, 0, nullptr);
                }
            }
            bool* pending[] = {&level->beeAttackSoundPending, &level->scorpionAttackSoundPending,
                               &level->pillbugRollSoundPending, &level->pillbugImpactSoundPending};
            for (size_t i = 0; i < sizeof(monsterEffects) / sizeof(monsterEffects[0]); ++i)
            {
                if (!*pending[i])
                    continue;
                *pending[i] = false;
                if (soundEnabled && monsterEffects[i].ready)
                {
                    const auto command = std::wstring(L"play ") + monsterEffects[i].alias + L" from 0";
                    mciSendStringW(command.c_str(), nullptr, 0, nullptr);
                }
            }
        }

        using HarvestSound = tutorial::FirstLevel::HarvestSound;
        if (world->firstLevel && world->firstLevel->pendingHarvestSound != HarvestSound::None)
        {
            const auto sound = world->firstLevel->pendingHarvestSound;
            world->firstLevel->pendingHarvestSound = HarvestSound::None;
            const auto& effect = effects[static_cast<int>(sound) - 1];
            if (soundEnabled && effect.ready)
            {
                const std::wstring command = std::wstring(L"play ") + effect.alias + L" from 0";
                mciSendStringW(command.c_str(), nullptr, 0, nullptr);
            }
        }
        accumulator -= step;
    }

    if (world->QuitRequested())
    {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }

    monitor.Update(*world, startMenuOpen, newGameReveal < 1.f);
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
    const bool uncapped = tutorial::Profiler::Uncapped();
    // Keep gameplay on its fixed 60 Hz update while presenting at the display refresh rate.
    glfwSwapInterval(uncapped ? 0 : 1);

    tutorial::GameManager::Instance().Initialize();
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
    const DWORD saveAttributes = GetFileAttributesW(tutorial::SaveSystem::DefaultPath().c_str());
    hasSavedGame = saveAttributes != INVALID_FILE_ATTRIBUTES && !(saveAttributes & FILE_ATTRIBUTE_DIRECTORY);
    musicDirectory = AudioDirectory();
    UpdateVillageMusic();
    try
    {
        monitor.Start();
    }
    catch (const std::exception& error)
    {
        monitor.Stop();
        std::cerr << "[monitor] Startup disabled: " << error.what() << '\n';
    }
    monitor.Update(*world, startMenuOpen, newGameReveal < 1.f);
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
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        if (glfwWindowShouldClose(window))
            break;
        if (!glfwGetWindowAttrib(window, GLFW_FOCUSED) || glfwGetWindowAttrib(window, GLFW_ICONIFIED))
        {
            Focus(window, GLFW_FALSE);
            glfwWaitEventsTimeout(.1);
            continue;
        }
        if (pointerKnown)
        {
            double x, y;
            glfwGetCursorPos(window, &x, &y);
            Pointer(window, x, y);
        }
        Idle();
        RenderScene();
    }
    return 0;
}
