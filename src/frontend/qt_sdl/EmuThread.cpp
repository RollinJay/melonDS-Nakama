/*
    Copyright 2016-2026 melonDS team

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

#include <stdlib.h>
#include <time.h>
#include <stdio.h>
#include <string.h>

#include <optional>
#include <vector>
#include <string>
#include <algorithm>

#include <SDL2/SDL.h>

#include "main.h"

#include "types.h"
#include "version.h"

#include "ScreenLayout.h"

#include "Args.h"
#include "NDS.h"
#include "NDSCart.h"
#include "GBACart.h"
#include "GPU.h"
#include "SPU.h"
#include "Wifi.h"
#include "Platform.h"
#include "LocalMP.h"
#include "Config.h"
#include "RTC.h"
#include "DSi.h"
#include "DSi_I2C.h"
#include "GPU_Soft.h"
#include "GPU_OpenGL.h"

#include "Savestate.h"

#include "EmuInstance.h"

#include "OnlineSession.h"
#include "P2PLink.h"
#include "NetplayInput.h"

#include <QDateTime>

using namespace melonDS;


EmuThread::EmuThread(EmuInstance* inst, QObject* parent) : QThread(parent)
{
    emuInstance = inst;

    emuStatus = emuStatus_Paused;
    emuPauseStack = emuPauseStackRunning;
    emuActive = false;
}

EmuThread::~EmuThread() = default;

void EmuThread::attachWindow(MainWindow* window)
{
    if (window->getWindowID() == 0)
        mainWindow = window;

    connect(this, SIGNAL(windowTitleChange(QString)), window, SLOT(onTitleUpdate(QString)));
    connect(this, SIGNAL(windowEmuStart()), window, SLOT(onEmuStart()));
    connect(this, SIGNAL(windowEmuStop()), window, SLOT(onEmuStop()));
    connect(this, SIGNAL(windowEmuPause(bool)), window, SLOT(onEmuPause(bool)));
    connect(this, SIGNAL(windowEmuReset()), window, SLOT(onEmuReset()));
    connect(this, SIGNAL(autoScreenSizingChange(int)), window->panel, SLOT(onAutoScreenSizingChanged(int)));
    connect(this, SIGNAL(windowFullscreenToggle()), window, SLOT(onFullscreenToggled()));
    connect(this, SIGNAL(windowSetDisplayMode(int,int,int)), window, SLOT(onSetDisplayMode(int,int,int)));
    connect(this, SIGNAL(screenEmphasisToggle()), window, SLOT(onScreenEmphasisToggled()));
    connect(this, SIGNAL(netplayGameStarted()), window, SLOT(onNetplayStarted()));
    connect(this, SIGNAL(netplayEnded(QString,bool)), window, SLOT(onNetplayEnded(QString)));

    if (window->winHasMenu())
    {
        connect(this, SIGNAL(windowLimitFPSChange()), window->actLimitFramerate, SLOT(trigger()));
        connect(this, SIGNAL(swapScreensToggle()), window->actScreenSwap, SLOT(trigger()));
    }

    if (window->getWindowID() == 0)
    {
        connect(this, SIGNAL(windowStartBgmMusic(quint16, quint8, bool, quint32, QString)), window, SLOT(asyncStartBgmMusic(quint16, quint8, bool, quint32, QString)));
        connect(this, SIGNAL(windowStopBgmMusic(quint16, bool, quint32)), window, SLOT(asyncStopBgmMusic(quint16, bool, quint32)));
        connect(this, SIGNAL(windowPauseBgmMusic()), window, SLOT(asyncPauseBgmMusic()));
        connect(this, SIGNAL(windowUnpauseBgmMusic()), window, SLOT(asyncUnpauseBgmMusic()));
        connect(this, SIGNAL(windowUpdateBgmMusicVolume(quint8)), window, SLOT(asyncUpdateBgmMusicVolume(quint8)));
        connect(this, SIGNAL(windowStopAllBgm()), window, SLOT(asyncStopAllBgm()));

        connect(this, SIGNAL(windowStartVideo(QString,QString)), window, SLOT(asyncStartVideo(QString,QString)));
        connect(this, SIGNAL(windowStopVideo()), window, SLOT(asyncStopVideo()));
        connect(this, SIGNAL(windowPauseVideo()), window, SLOT(asyncPauseVideo()));
        connect(this, SIGNAL(windowUnpauseVideo()), window, SLOT(asyncUnpauseVideo()));

        connect(this, SIGNAL(windowShowCutscenePauseMenu(int)), window, SLOT(asyncShowCutscenePauseMenu(int)));
        connect(this, SIGNAL(windowUpdateCutscenePauseMenu(int)), window, SLOT(asyncUpdateCutscenePauseMenu(int)));
        connect(this, SIGNAL(windowHideCutscenePauseMenu()), window, SLOT(asyncHideCutscenePauseMenu()));

        connect(this, SIGNAL(windowPlayMenuSound(int)), window, SLOT(asyncPlayMenuSound(int)));

        connect(this, SIGNAL(windowShowGamePauseMenu()), window, SLOT(onShowGamePauseMenu()));
        connect(this, SIGNAL(windowUpdateGamePauseMenu(int)), window, SLOT(onUpdateGamePauseMenu(int)));
        connect(this, SIGNAL(windowHideGamePauseMenu()), window, SLOT(onHideGamePauseMenu()));
        connect(this, SIGNAL(windowRefreshGamePauseMenuContent()), window, SLOT(onRefreshGamePauseMenuContent()));

        connect(this, SIGNAL(windowOpenSettings()), window, SLOT(onOpenSettingsOverlay()));
        connect(this, SIGNAL(windowCloseSettings()), window, SLOT(onSettingsClosed()));
    }
}

void EmuThread::detachWindow(MainWindow* window)
{
    disconnect(this, SIGNAL(windowTitleChange(QString)), window, SLOT(onTitleUpdate(QString)));
    disconnect(this, SIGNAL(windowEmuStart()), window, SLOT(onEmuStart()));
    disconnect(this, SIGNAL(windowEmuStop()), window, SLOT(onEmuStop()));
    disconnect(this, SIGNAL(windowEmuPause(bool)), window, SLOT(onEmuPause(bool)));
    disconnect(this, SIGNAL(windowEmuReset()), window, SLOT(onEmuReset()));
    disconnect(this, SIGNAL(autoScreenSizingChange(int)), window->panel, SLOT(onAutoScreenSizingChanged(int)));
    disconnect(this, SIGNAL(windowFullscreenToggle()), window, SLOT(onFullscreenToggled()));
    disconnect(this, SIGNAL(windowSetDisplayMode(int,int,int)), window, SLOT(onSetDisplayMode(int,int,int)));
    disconnect(this, SIGNAL(screenEmphasisToggle()), window, SLOT(onScreenEmphasisToggled()));
    disconnect(this, SIGNAL(netplayGameStarted()), window, SLOT(onNetplayStarted()));
    disconnect(this, SIGNAL(netplayEnded(QString,bool)), window, SLOT(onNetplayEnded(QString)));

    if (window->winHasMenu())
    {
        disconnect(this, SIGNAL(windowLimitFPSChange()), window->actLimitFramerate, SLOT(trigger()));
        disconnect(this, SIGNAL(swapScreensToggle()), window->actScreenSwap, SLOT(trigger()));
    }

    if (window->getWindowID() == 0)
    {
        disconnect(this, SIGNAL(windowStartBgmMusic(quint16, quint8, bool, quint32, QString)), window, SLOT(asyncStartBgmMusic(quint16, quint8, bool, quint32, QString)));
        disconnect(this, SIGNAL(windowStopBgmMusic(quint16, bool, quint32)), window, SLOT(asyncStopBgmMusic(quint16, bool, quint32)));
        disconnect(this, SIGNAL(windowPauseBgmMusic()), window, SLOT(asyncPauseBgmMusic()));
        disconnect(this, SIGNAL(windowUnpauseBgmMusic()), window, SLOT(asyncUnpauseBgmMusic()));
        disconnect(this, SIGNAL(windowUpdateBgmMusicVolume(quint8)), window, SLOT(asyncUpdateBgmMusicVolume(quint8)));
        disconnect(this, SIGNAL(windowStopAllBgm()), window, SLOT(asyncStopAllBgm()));

        disconnect(this, SIGNAL(windowStartVideo(QString,QString)), window, SLOT(asyncStartVideo(QString,QString)));
        disconnect(this, SIGNAL(windowStopVideo()), window, SLOT(asyncStopVideo()));
        disconnect(this, SIGNAL(windowPauseVideo()), window, SLOT(asyncPauseVideo()));
        disconnect(this, SIGNAL(windowUnpauseVideo()), window, SLOT(asyncUnpauseVideo()));

        disconnect(this, SIGNAL(windowShowCutscenePauseMenu(int)), window, SLOT(asyncShowCutscenePauseMenu(int)));
        disconnect(this, SIGNAL(windowUpdateCutscenePauseMenu(int)), window, SLOT(asyncUpdateCutscenePauseMenu(int)));
        disconnect(this, SIGNAL(windowHideCutscenePauseMenu()), window, SLOT(asyncHideCutscenePauseMenu()));

        disconnect(this, SIGNAL(windowPlayMenuSound(int)), window, SLOT(asyncPlayMenuSound(int)));

        disconnect(this, SIGNAL(windowShowGamePauseMenu()), window, SLOT(onShowGamePauseMenu()));
        disconnect(this, SIGNAL(windowUpdateGamePauseMenu(int)), window, SLOT(onUpdateGamePauseMenu(int)));
        disconnect(this, SIGNAL(windowHideGamePauseMenu()), window, SLOT(onHideGamePauseMenu()));
        disconnect(this, SIGNAL(windowRefreshGamePauseMenuContent()), window, SLOT(onRefreshGamePauseMenuContent()));

        disconnect(this, SIGNAL(windowOpenSettings()), window, SLOT(onOpenSettingsOverlay()));
        disconnect(this, SIGNAL(windowCloseSettings()), window, SLOT(onSettingsClosed()));
    }
}

void EmuThread::run()
{
    Config::Table& globalCfg = emuInstance->getGlobalConfig();
    u32 mainScreenPos[3];

    //emuInstance->updateConsole();
    // No carts are inserted when melonDS first boots

    mainScreenPos[0] = 0;
    mainScreenPos[1] = 0;
    mainScreenPos[2] = 0;
    autoScreenSizing = 0;

    //videoSettingsDirty = false;

    if (emuInstance->usesOpenGL())
    {
        emuInstance->initOpenGL(0);

        useOpenGL = true;
        videoRenderer = globalCfg.GetInt("3D.Renderer");
    }
    else
    {
        useOpenGL = false;
        videoRenderer = 0;
    }

    //updateRenderer();
    videoSettingsDirty = true;

    u32 nframes = 0;
    double perfCountsSec = 1.0 / SDL_GetPerformanceFrequency();
    double lastTime = SDL_GetPerformanceCounter() * perfCountsSec;
    double frameLimitError = 0.0;
    double lastMeasureTime = lastTime;

    u32 winUpdateCount = 0, winUpdateFreq = 1;
    u8 dsiVolumeLevel = 0x1F;

    char melontitle[100];

    bool fastforward = false;
    bool slowmo = false;
    emuInstance->fastForwardToggled = false;
    emuInstance->slowmoToggled = false;

    while (emuStatus != emuStatus_Exit)
    {
        if (emuInstance->instanceID == 0)
            MPInterface::Get().Process();

        // while a plugin's settings are open over the game, the keys are theirs
        // (an online session closes them)
        if (netSession || !emuInstance->settingsViewOpen)
            emuInstance->inputProcess();

        if (netSession)
        {
            // an online session has the emulation to itself: no pause, reset,
            // fast forward or savestates, which the other player's game would not follow
            if (emuInstance->hotkeyPressed(HK_FullscreenToggle)) emit windowFullscreenToggle();
            if (emuInstance->hotkeyPressed(HK_SwapScreens)) emit swapScreensToggle();
            if (emuInstance->hotkeyPressed(HK_SwapScreenEmphasis)) emit screenEmphasisToggle();
            if (emuInstance->hotkeyPressed(HK_AudioMuteToggle)) emuInstance->toggleAudioMute();

            netplayStep();
            handleMessages();
            continue;
        }

        if (!emuInstance->settingsViewOpen)
        {
        updatePlugin();

        if (emuInstance->hotkeyPressed(HK_FrameLimitToggle)) emit windowLimitFPSChange();

        if (emuInstance->hotkeyPressed(HK_Pause)) emuTogglePause();
        if (emuInstance->hotkeyPressed(HK_Reset)) emuReset();
        if (emuInstance->hotkeyPressed(HK_FrameStep)) emuFrameStep();

        if (emuInstance->hotkeyPressed(HK_FullscreenToggle)) emit windowFullscreenToggle();

        if (emuInstance->hotkeyPressed(HK_SwapScreens)) emit swapScreensToggle();
        if (emuInstance->hotkeyPressed(HK_SwapScreenEmphasis)) emit screenEmphasisToggle();

        Plugins::Plugin* plugin = emuInstance->plugin;
        if (!plugin->isStock() && plugin->isReady())
        {
            int openSettingsIndex = plugin->customKeyIndexByName("HK_OpenSettings");
            if (openSettingsIndex != -1 && (emuInstance->pluginPressed(openSettingsIndex) || openSettingsRequested.exchange(false)))
            {
                if (plugin->shouldOpenKHExtendedSettings())
                {
                    emuInstance->settingsViewOpen = true;
                    emit windowOpenSettings();
                }
            }
        }
        }

        if (emuStatus == emuStatus_Running || emuStatus == emuStatus_FrameStep)
        {
            if (emuStatus == emuStatus_FrameStep) emuStatus = emuStatus_Paused;

            if (emuInstance->hotkeyPressed(HK_SolarSensorDecrease))
            {
                int level = emuInstance->nds->GBACartSlot.SetInput(GBACart::Input_SolarSensorDown, true);
                if (level != -1)
                {
                    emuInstance->osdAddMessage(0, "Solar sensor level: %d", level);
                }
            }
            if (emuInstance->hotkeyPressed(HK_SolarSensorIncrease))
            {
                int level = emuInstance->nds->GBACartSlot.SetInput(GBACart::Input_SolarSensorUp, true);
                if (level != -1)
                {
                    emuInstance->osdAddMessage(0, "Solar sensor level: %d", level);
                }
            }

            if (emuInstance->nds->ConsoleType == 1)
            {
                DSi* dsi = static_cast<DSi*>(emuInstance->nds);
                double currentTime = SDL_GetPerformanceCounter() * perfCountsSec;

                // Handle power button
                if (emuInstance->hotkeyDown(HK_PowerButton))
                {
                    dsi->I2C.GetBPTWL()->SetPowerButtonHeld(currentTime);
                }
                else if (emuInstance->hotkeyReleased(HK_PowerButton))
                {
                    dsi->I2C.GetBPTWL()->SetPowerButtonReleased(currentTime);
                }

                // Handle volume buttons
                if (emuInstance->hotkeyDown(HK_VolumeUp))
                {
                    dsi->I2C.GetBPTWL()->SetVolumeSwitchHeld(DSi_BPTWL::volumeKey_Up);
                }
                else if (emuInstance->hotkeyReleased(HK_VolumeUp))
                {
                    dsi->I2C.GetBPTWL()->SetVolumeSwitchReleased(DSi_BPTWL::volumeKey_Up);
                }

                if (emuInstance->hotkeyDown(HK_VolumeDown))
                {
                    dsi->I2C.GetBPTWL()->SetVolumeSwitchHeld(DSi_BPTWL::volumeKey_Down);
                }
                else if (emuInstance->hotkeyReleased(HK_VolumeDown))
                {
                    dsi->I2C.GetBPTWL()->SetVolumeSwitchReleased(DSi_BPTWL::volumeKey_Down);
                }

                dsi->I2C.GetBPTWL()->ProcessVolumeSwitchInput(currentTime);
            }

            if (useOpenGL)
                emuInstance->makeCurrentGL();

            // update render settings if needed
            if (videoSettingsDirty)
            {
                emuInstance->renderLock.lock();
                if (useOpenGL)
                {
                    emuInstance->setVSyncGL(true);
                    videoRenderer = globalCfg.GetInt("3D.Renderer");
                }
#ifdef OGLRENDERER_ENABLED
                else
#endif
                {
                    videoRenderer = 0;
                }

                updateRenderer();

                videoSettingsDirty = false;
                screenBlankFrames = 3;
                emuInstance->renderLock.unlock();
            }

            if (emuInstance->settingsViewOpen)
                emuInstance->plugin->applyGameSettingsKeepAliveToInputMask(&emuInstance->inputMask);

            // process input and hotkeys
            emuInstance->nds->SetKeyMask(emuInstance->inputMask);

            if (emuInstance->isTouching)
                emuInstance->nds->TouchScreen(emuInstance->touchX, emuInstance->touchY);
            else
                emuInstance->nds->ReleaseScreen();

            if (emuInstance->hotkeyPressed(HK_Lid))
            {
                bool lid = !emuInstance->nds->IsLidClosed();
                emuInstance->nds->SetLidClosed(lid);
                emuInstance->osdAddMessage(0, lid ? "Lid closed" : "Lid opened");
            }

            // the game's plugin, if it has one
            Plugins::Plugin* plugin = emuInstance->plugin->isStock() ? nullptr : emuInstance->plugin;
            bool shouldRenderFrame = true;
            if (plugin)
            {
                refreshPluginGameScene();
                shouldRenderFrame = plugin->shouldRenderFrame();
            }

            // auto screen layout
            {
                mainScreenPos[2] = mainScreenPos[1];
                mainScreenPos[1] = mainScreenPos[0];
                mainScreenPos[0] = emuInstance->nds->PowerControl9 >> 15;

                int guess;
                if (mainScreenPos[0] == mainScreenPos[2] &&
                    mainScreenPos[0] != mainScreenPos[1])
                {
                    // constant flickering, likely displaying 3D on both screens
                    // TODO: when both screens are used for 2D only...???
                    guess = screenSizing_Even;
                }
                else
                {
                    if (mainScreenPos[0] == 1)
                        guess = screenSizing_EmphTop;
                    else
                        guess = screenSizing_EmphBot;
                }

                if (guess != autoScreenSizing)
                {
                    autoScreenSizing = guess;
                    emit autoScreenSizingChange(autoScreenSizing);
                }
            }

            // RTC sync
            emuInstance->syncRTC();


            // emulate
            u32 nlines;
            if (emuInstance->nds->GPU.GetRenderer().NeedsShaderCompile())
            {
                compileShaders();
                nlines = 1;
            }
            else
            {
                nlines = emuInstance->nds->RunFrame();
            }

            if (plugin) refreshPluginState();

            if (emuInstance->ndsSave)
                emuInstance->ndsSave->CheckFlush();

            if (emuInstance->gbaSave)
                emuInstance->gbaSave->CheckFlush();

            if (emuInstance->firmwareSave)
                emuInstance->firmwareSave->CheckFlush();

            if (shouldRenderFrame)
            {
                if (plugin) plugin->buildShapes();
                emuInstance->drawScreen();
            }

#ifdef MELONCAP
            MelonCap::Update();
#endif // MELONCAP

            winUpdateCount++;
            if (winUpdateCount >= winUpdateFreq && !useOpenGL)
            {
                emit windowUpdate();
                winUpdateCount = 0;
            }
            
            if (emuInstance->hotkeyPressed(HK_FastForwardToggle)) emuInstance->fastForwardToggled = !emuInstance->fastForwardToggled;
            if (emuInstance->hotkeyPressed(HK_SlowMoToggle)) emuInstance->slowmoToggled = !emuInstance->slowmoToggled;

            if (emuInstance->hotkeyPressed(HK_AudioMuteToggle)) emuInstance->toggleAudioMute();

            bool enablefastforward = (emuInstance->hotkeyDown(HK_FastForward) | emuInstance->fastForwardToggled) || pluginShouldFastForward();
            bool enableslowmo = emuInstance->hotkeyDown(HK_SlowMo) | emuInstance->slowmoToggled;

            if (useOpenGL)
            {
                // when using OpenGL: when toggling fast-forward or slowmo, change the vsync interval
                if ((enablefastforward || enableslowmo) && !(fastforward || slowmo))
                {
                    emuInstance->setVSyncGL(false);
                }
                else if (!(enablefastforward || enableslowmo) && (fastforward || slowmo))
                {
                    emuInstance->setVSyncGL(true);
                }
            }

            fastforward = enablefastforward;
            slowmo = enableslowmo;
            emuInstance->updateFastForwardMute(fastforward);

            if (slowmo) emuInstance->curFPS = emuInstance->slowmoFPS;
            else if (fastforward) emuInstance->curFPS = emuInstance->fastForwardFPS;
            else if (!emuInstance->doLimitFPS && !emuInstance->doAudioSync) emuInstance->curFPS = 1000.0;
            else emuInstance->curFPS = emuInstance->targetFPS;

            if (emuInstance->audioDSiVolumeSync && emuInstance->nds->ConsoleType == 1)
            {
                DSi* dsi = static_cast<DSi*>(emuInstance->nds);
                u8 volumeLevel = dsi->I2C.GetBPTWL()->GetVolumeLevel();
                if (volumeLevel != dsiVolumeLevel)
                {
                    dsiVolumeLevel = volumeLevel;
                    emit syncVolumeLevel();
                }

                emuInstance->audioVolume = volumeLevel * (256.0 / 31.0);
            }

            if (emuInstance->doAudioSync && !(fastforward || slowmo))
                emuInstance->audioSync();

            double frametimeStep = nlines / (emuInstance->curFPS * 263.0);

            if (frametimeStep < 0.001) frametimeStep = 0.001;

            if (emuInstance->doLimitFPS)
            {
                double curtime = SDL_GetPerformanceCounter() * perfCountsSec;

                frameLimitError += frametimeStep - (curtime - lastTime);
                if (frameLimitError < -frametimeStep)
                    frameLimitError = -frametimeStep;
                if (frameLimitError > frametimeStep)
                    frameLimitError = frametimeStep;

                if (round(frameLimitError * 1000.0) > 0.0)
                {
                    SDL_Delay(round(frameLimitError * 1000.0));
                    double timeBeforeSleep = curtime;
                    curtime = SDL_GetPerformanceCounter() * perfCountsSec;
                    frameLimitError -= curtime - timeBeforeSleep;
                }

                lastTime = curtime;
            }

            nframes++;
            if (nframes >= 30)
            {
                double time = SDL_GetPerformanceCounter() * perfCountsSec;
                double dt = time - lastMeasureTime;
                lastMeasureTime = time;

                u32 fps = round(nframes / dt);
                nframes = 0;

                float fpstarget = 1.0/frametimeStep;

                winUpdateFreq = fps / (u32)round(fpstarget);
                if (winUpdateFreq < 1)
                    winUpdateFreq = 1;
                    
                double actualfps = (59.8261 * 263.0) / nlines;
                snprintf(melontitle, sizeof(melontitle), "[%d/%.0f] melonDS " MELONDS_VERSION, fps, actualfps);
                changeWindowTitle(melontitle);
            }
        }
        else
        {
            // paused
            nframes = 0;
            lastTime = SDL_GetPerformanceCounter() * perfCountsSec;
            lastMeasureTime = lastTime;

            emit windowUpdate();

            snprintf(melontitle, sizeof(melontitle), "melonDS " MELONDS_VERSION);
            changeWindowTitle(melontitle);

            SDL_Delay(75);

            emuInstance->drawScreen();

            if (!emuInstance->plugin->isStock())
                refreshPluginState();
        }

        if (screenBlankFrames > 0)
            screenBlankFrames--;

        handleMessages();

        // Lua scripts (for now happens at the end of each frame regardless of emuStatus)
        emit signalLuaUpdate();
    }

    // quitting during an online session: end it, and give the instance its own
    // console back before the instance deletes it
    if (netSession)
    {
        netSession->Leave("melonDS was closed.");
        netplayFinish();
    }
}

void EmuThread::sendMessage(Message msg)
{
    msgMutex.lock();
    msgQueue.enqueue(msg);
    msgMutex.unlock();
}

void EmuThread::waitMessage(int num)
{
    if (QThread::currentThread() == this) return;
    msgSemaphore.acquire(num);
}

void EmuThread::waitAllMessages()
{
    if (QThread::currentThread() == this) return;
    while (!msgQueue.empty())
        msgSemaphore.acquire();
}

void EmuThread::handleMessages()
{
    bool glborrow = false;

    msgMutex.lock();
    while (!msgQueue.empty())
    {
        Message msg = msgQueue.dequeue();

        // during an online session, nothing may change the emulation but the session
        if (netSession)
        {
            switch (msg.type)
            {
            case msg_EmuRun: case msg_EmuPause: case msg_EmuUnpause: case msg_EmuStop:
            case msg_EmuFrameStep: case msg_EmuReset:
            case msg_BootROM: case msg_BootFirmware: case msg_InsertCart: case msg_EjectCart:
            case msg_InsertGBACart: case msg_InsertGBAAddon: case msg_EjectGBACart:
            case msg_LoadState: case msg_SaveState: case msg_UndoStateLoad:
            case msg_ImportSavefile: case msg_EnableCheats:
                msgResult = 0;
                msgError = "Not during an online session.";
                msgSemaphore.release();
                continue;
            default:
                break;
            }
        }

        switch (msg.type)
        {
        case msg_Exit:
            emuStatus = emuStatus_Exit;
            emuPauseStack = emuPauseStackRunning;

            emuInstance->audioDisable();
            MPInterface::Get().End(emuInstance->instanceID);
            break;

        case msg_EmuRun:
            emuStatus = emuStatus_Running;
            emuPauseStack = emuPauseStackRunning;
            emuActive = true;

            emuInstance->audioEnable();
            emit windowEmuStart();
            break;

        case msg_EmuPause:
            emuPauseStack++;
            if (emuPauseStack > emuPauseStackPauseThreshold) break;

            prevEmuStatus = emuStatus;
            emuStatus = emuStatus_Paused;

            if (prevEmuStatus != emuStatus_Paused)
            {
                emuInstance->audioDisable();
                emit windowEmuPause(true);
                emuInstance->osdAddMessage(0, "Paused");
            }
            break;

        case msg_EmuUnpause:
            if (emuPauseStack < emuPauseStackPauseThreshold) break;

            emuPauseStack--;
            if (emuPauseStack >= emuPauseStackPauseThreshold) break;

            emuStatus = prevEmuStatus;

            if (emuStatus != emuStatus_Paused)
            {
                emuInstance->audioEnable();
                emit windowEmuPause(false);
                emuInstance->osdAddMessage(0, "Resumed");
            }
            break;

        case msg_EmuStop:
            if (msg.param.value<bool>())
                emuInstance->nds->Stop();
            emuStatus = emuStatus_Paused;
            emuActive = false;

            emuInstance->audioDisable();
            emit windowEmuStop();
            break;

        case msg_EmuFrameStep:
            emuStatus = emuStatus_FrameStep;
            break;

        case msg_EmuReset:
            emuInstance->reset();

            emuStatus = emuStatus_Running;
            emuPauseStack = emuPauseStackRunning;
            emuActive = true;

            emuInstance->audioEnable();
            emit windowEmuReset();
            emuInstance->osdAddMessage(0, "Reset");
            break;

        case msg_InitGL:
            emuInstance->initOpenGL(msg.param.value<int>());
            useOpenGL = true;
            break;

        case msg_DeInitGL:
            if (netSession && msg.param.value<int>() == 0)
                netplayRemoveMirror();
            emuInstance->deinitOpenGL(msg.param.value<int>());
            if (msg.param.value<int>() == 0)
                useOpenGL = false;
            break;

        case msg_BorrowGL:
            emuInstance->releaseGL();
            glborrow = true;
            break;

        case msg_BootROM:
            msgResult = 0;
            if (!emuInstance->loadROM(msg.param.value<QStringList>(), true, msgError))
                break;

            assert(emuInstance->nds != nullptr);
            emuInstance->nds->Start();
            msgResult = 1;
            break;

        case msg_BootFirmware:
            msgResult = 0;
            if (!emuInstance->bootToMenu(msgError))
                break;

            assert(emuInstance->nds != nullptr);
            emuInstance->nds->Start();
            msgResult = 1;
            break;

        case msg_InsertCart:
            msgResult = 0;
            if (!emuInstance->loadROM(msg.param.value<QStringList>(), false, msgError))
                break;

            msgResult = 1;
            break;

        case msg_EjectCart:
            emuInstance->ejectCart();
            break;

        case msg_InsertGBACart:
            msgResult = 0;
            if (!emuInstance->loadGBAROM(msg.param.value<QStringList>(), msgError))
                break;

            msgResult = 1;
            break;

        case msg_InsertGBAAddon:
            msgResult = 0;
            emuInstance->loadGBAAddon(msg.param.value<int>(), msgError);
            msgResult = 1;
            break;

        case msg_EjectGBACart:
            emuInstance->ejectGBACart();
            break;

        case msg_SaveState:
            msgResult = emuInstance->saveState(msg.param.value<QString>().toStdString());
            break;

        case msg_LoadState:
            msgResult = emuInstance->loadState(msg.param.value<QString>().toStdString());
            break;

        case msg_UndoStateLoad:
            emuInstance->undoStateLoad();
            msgResult = 1;
            break;

        case msg_ImportSavefile:
            {
                msgResult = 0;
                auto f = Platform::OpenFile(msg.param.value<QString>().toStdString(), Platform::FileMode::Read);
                if (!f) break;

                u32 len = FileLength(f);

                std::unique_ptr<u8[]> data = std::make_unique<u8[]>(len);
                Platform::FileRewind(f);
                Platform::FileRead(data.get(), len, 1, f);

                assert(emuInstance->nds != nullptr);
                emuInstance->nds->SetNDSSave(data.get(), len);

                CloseFile(f);
                msgResult = 1;
            }
            break;

        case msg_EnableCheats:
            emuInstance->enableCheats(msg.param.value<bool>());
            break;

        case msg_NetplayStart:
            netplayBegin(msg.param.value<std::shared_ptr<NetplayStartRequest>>());
            break;

        case msg_NetplayLeave:
            if (netSession)
            {
                NetplayLeaveRequest req = msg.param.value<NetplayLeaveRequest>();
                if (req.Failed)
                    netSession->Abort(req.Reason.toStdString());
                else
                    netSession->Leave(req.Reason.toStdString());
            }
            break;

        case msg_NetplayChat:
            if (netSession)
                netSession->SendChat(msg.param.value<QString>().toStdString());
            break;
        }

        msgSemaphore.release();
    }
    msgMutex.unlock();

    if (glborrow)
    {
        glBorrowMutex.lock();
        glBorrowCond.wait(&glBorrowMutex);
        glBorrowMutex.unlock();
    }
}

void EmuThread::updatePlugin()
{
    auto nds = emuInstance->nds;
    auto cart = nds ? nds->NDSCartSlot.GetCart() : nullptr;
    u32 gamecode = cart ? cart->GetHeader().GameCodeAsU32() : 0;

    if (emuInstance->pluginReloadRequested || emuInstance->plugin->getGameCode() != gamecode)
    {
        emuInstance->loadPlugin(gamecode);
        emuInstance->plugin->setOnline(netSession != nullptr, nds);
        if (cart) emuInstance->plugin->onLoadROM();
    }

    Plugins::Plugin* plugin = emuInstance->plugin;
    plugin->setOnline(netSession != nullptr, nds);

    if (plugin->startReplacementCutscene == nullptr)
    {
        // what the plugin asks of the window: cutscenes and their pause menu, the game's own
        plugin->startReplacementCutscene = [this](const std::string& videoPath, const std::string& subtitlesPath) {
            startReplacementCutscene(videoPath, subtitlesPath);
        };
        plugin->showCutscenePauseMenuOverlay = [this](int selection) {
            emit windowPauseVideo();
            emit windowShowCutscenePauseMenu(selection);
        };
        plugin->updateCutscenePauseMenuOverlaySelection = [this](int selection) {
            emit windowUpdateCutscenePauseMenu(selection);
        };
        plugin->hideCutscenePauseMenuOverlay = [this]() {
            emit windowUnpauseVideo();
            emit windowHideCutscenePauseMenu();
        };
        plugin->stopReplacementCutsceneAndResumeEmulator = [this]() {
            emit windowStopVideo();
            emuStatus = emuStatus_Running;
        };
        plugin->resumeHiddenEmulatorAfterReplacementCutsceneStopped = [this]() {
            emuStatus = emuStatus_Running;
        };
        plugin->pauseEmulatorAfterIngamePrerenderedCutsceneEndedBeforeReplacementCutscene = [this]() {
            emuStatus = emuStatus_Paused;
        };
        plugin->resumeEmulatorAfterBothIngamePrerenderedCutsceneAndReplacementCutsceneEnded = [this]() {
            resumeEmulatorAfterBothIngamePrerenderedCutsceneAndReplacementCutsceneEnded();
        };
        plugin->postMessageToOsd = [this](const std::string& message) {
            emuInstance->osdAddMessage(0, "%s", message.c_str());
        };
        plugin->showGamePauseMenuOverlay = [this]() {
            emit windowShowGamePauseMenu();
        };
        plugin->hideGamePauseMenuOverlay = [this]() {
            emit windowHideGamePauseMenu();
        };
        plugin->updateGamePauseMenuOverlaySelection = [this](int selection) {
            emit windowUpdateGamePauseMenu(selection);
        };
        plugin->refreshGamePauseMenuOverlayContent = [this]() {
            emit windowRefreshGamePauseMenuContent();
        };
    }

    if (plugin->shouldStartPlugin)
    {
        plugin->shouldStartPlugin = false;
        Log(LogLevel::Info, "Plugin for the game code %u: %s\n", gamecode, typeid(*plugin).name());

        emit windowStopAllBgm();
        emuInstance->inputLoadConfig();

        // the window as the plugin's settings ask (0 = fullscreen, 1 = borderless,
        // 2 = windowed at its size; -1 = as it is)
        if (!plugin->isStock() && !netSession)
        {
            Plugins::StartupWindowConfig windowConfig = plugin->startupWindowConfig();
            if (windowConfig.mode >= 0)
                emit windowSetDisplayMode(windowConfig.mode, windowConfig.width, windowConfig.height);
        }
    }
    if (plugin->shouldInvalidateConfigs)
        emuInstance->loadPluginConfigs();

    if (nds && !netSession && pluginForRenderer() != rendererPlugin)
    {
        // the renderer asks for the plugin's shaders when it starts
        lastVideoRenderer = -1;
        videoSettingsDirty = true;
    }

    plugin->applyTouchKeyMaskToTouchControls(&emuInstance->touchX, &emuInstance->touchY,
        &emuInstance->isTouching, emuInstance->touchInputMask);

    if (!plugin->isStock())
    {
        plugin->applyHotkeyToInputMaskOrTouchControls(&emuInstance->inputMask, &emuInstance->touchX,
            &emuInstance->touchY, &emuInstance->isTouching, &emuInstance->hotkeyMask, &emuInstance->hotkeyPress);
        plugin->applyAddonKeysToInputMaskOrTouchControls(&emuInstance->inputMask, &emuInstance->touchX,
            &emuInstance->touchY, &emuInstance->isTouching, &emuInstance->pluginMask, &emuInstance->pluginPress);

        if (!emuInstance->isRumbling && plugin->shouldRumble())
        {
            emuInstance->inputRumbleStart(1000); // duration in ms
            emuInstance->isPluginRumbling = true;
        }
    }
    if (emuInstance->isPluginRumbling && !plugin->shouldRumble())
    {
        emuInstance->inputRumbleStop();
        emuInstance->isPluginRumbling = false;
    }
}

Plugins::Plugin* EmuThread::pluginForRenderer()
{
    return emuInstance->plugin->needsRenderer() ? emuInstance->plugin : nullptr;
}

// A replacement cutscene is paused instead of the game, which is already: in
// that case, nothing else has to be done.
bool EmuThread::pluginTogglePause()
{
    Plugins::Plugin* plugin = emuInstance->plugin;
    if (netActive || plugin->isStock() || !plugin->isReady()) return false;
    return plugin->togglePause();
}

bool EmuThread::pluginShouldFastForward()
{
    return emuInstance->plugin->IsIngamePrerenderedCutsceneRunning() && emuInstance->plugin->IsReplacementCutsceneRunning();
}

void EmuThread::refreshPluginGameScene()
{
    bool updated = emuInstance->plugin->refreshGameScene();
    if (updated && SHOW_GAME_SCENE)
    {
        emuInstance->osdAddMessage(0, emuInstance->plugin->getGameSceneName());
    }
}

void EmuThread::startReplacementCutscene(const std::string& videoPath, const std::string& subtitlesPath)
{
    // disabling fast-foward, otherwise it will affect the cutscenes
    emuInstance->setVSyncGL(true);

    emuStatus = emuStatus_Paused;
    QString filePath = QString::fromUtf8(videoPath.c_str());
    QString subtitlesFilePath = QString::fromUtf8(subtitlesPath.c_str());
    emit windowStartVideo(filePath, subtitlesFilePath);

    emuStatus = emuStatus_Running;

    // enable mute fast mode
    emuInstance->audioVolume = 0;

    emuInstance->targetFPS = 1000.0;

    int newVideoRenderer = renderer3D_Software;

    emuInstance->renderLock.lock();
    if (videoRenderer != newVideoRenderer) {
        videoRenderer = newVideoRenderer;
        updateRenderer();
        screenBlankFrames = 3;
    }
    emuInstance->renderLock.unlock();
}

void EmuThread::resumeEmulatorAfterBothIngamePrerenderedCutsceneAndReplacementCutsceneEnded()
{
    emuStatus = emuStatus_Running;

    // disable mute fast mode
    Config::Table& globalCfg = emuInstance->getGlobalConfig();

    auto& instcfg = emuInstance->getLocalConfig();
    emuInstance->audioVolume = instcfg.GetInt("Audio.Volume");

    emuInstance->targetFPS = globalCfg.GetDouble("TargetFPS");

    int newVideoRenderer = globalCfg.GetInt("3D.Renderer");

    if (videoRenderer != newVideoRenderer) {
        videoRenderer = newVideoRenderer;
        videoSettingsDirty = true;
    }
}

void EmuThread::refreshPluginState()
{
    bool enableInvisibleFastMode = false;
    bool disableInvisibleFastMode = false;

     // Background music replacement
    {
        auto* plugin = emuInstance->plugin;

        if (!plugin->muteBGMs) {
            if (plugin->shouldStopBackgroundMusic()) {
                u16 bgm = plugin->getBackgroundMusicToStop();
                bool bShouldStoreResumePos = plugin->getStoreBackgroundMusicPosition();
                u32 fadeOutDuration = plugin->getBackgroundMusicFadeOutToApply();
                emit windowStopBgmMusic(bgm, bShouldStoreResumePos, fadeOutDuration);
            }

            if (plugin->shouldStartBackgroundMusic()) {
                u16 bgm = plugin->getCurrentBackgroundMusic();
                const std::string& path = plugin->getCurrentBackgroundMusicFilePath();

                bool bShouldStoreResumePos = plugin->getResumeFromPositionBackgroundMusic();
                u8 volume = plugin->getCurrentBgmMusicVolume();
                u32 delayAtStart = plugin->getBgmDelayAtStart();

                QString filePath = QString::fromUtf8(path.c_str());
                emit windowStartBgmMusic(bgm, volume, bShouldStoreResumePos, delayAtStart, filePath);
            }

            if (plugin->shouldPauseBackgroundMusic()) {
                emit windowPauseBgmMusic();
            }

            if (plugin->shouldResumeBackgroundMusic()) {
                emit windowUnpauseBgmMusic();
            }

            if (plugin->shouldUpdateBackgroundMusicVolume()) {
                u8 volume = plugin->getCurrentBgmMusicVolume();
                emit windowUpdateBgmMusicVolume(volume);
            }
        }
    }

    refreshPluginMouse();

    if (int menuSound = emuInstance->plugin->CutsceneMenuSoundToPlay()) {
        emit windowPlayMenuSound(menuSound);
    }
}

void EmuThread::refreshPluginMouse()
{
    if (emuInstance->plugin->isMouseCursorGrabbed()) {
        QPoint point = mainWindow->panel->mapToGlobal(mainWindow->panel->rect().center());
        QCursor::setPos(point);
    }
    if (emuInstance->plugin->ShouldGrabMouseCursor()) {
        mainWindow->panel->setMouseTracking(true);
        mainWindow->panel->grabMouse();
        mainWindow->panel->setCursor(Qt::BlankCursor);
    }
    if (emuInstance->plugin->ShouldReleaseMouseCursor()) {
        mainWindow->panel->unsetCursor();
        mainWindow->panel->releaseMouse();
    }
}

void EmuThread::changeWindowTitle(char* title)
{
    emit windowTitleChange(QString(title));
}

void EmuThread::initContext(int win)
{
    sendMessage({.type = msg_InitGL, .param = win});
    waitMessage();
}

void EmuThread::deinitContext(int win)
{
    sendMessage({.type = msg_DeInitGL, .param = win});
    waitMessage();
}

void EmuThread::borrowGL()
{
    sendMessage(msg_BorrowGL);
    waitMessage();
}

void EmuThread::returnGL()
{
    glBorrowMutex.lock();
    glBorrowCond.wakeAll();
    glBorrowMutex.unlock();
}

void EmuThread::emuRun()
{
    sendMessage(msg_EmuRun);
    waitMessage();
}

void EmuThread::emuPause(bool broadcast)
{
    if (pluginTogglePause()) return;

    sendMessage(msg_EmuPause);
    waitMessage();

    if (broadcast)
        emuInstance->broadcastCommand(InstCmd_Pause);
}

void EmuThread::emuUnpause(bool broadcast)
{
    if (pluginTogglePause()) return;

    sendMessage(msg_EmuUnpause);
    waitMessage();

    if (broadcast)
        emuInstance->broadcastCommand(InstCmd_Unpause);
}

void EmuThread::emuTogglePause(bool broadcast)
{
    if (emuStatus == emuStatus_Paused)
        emuUnpause(broadcast);
    else
        emuPause(broadcast);
}

void EmuThread::emuStop(bool external)
{
    sendMessage({.type = msg_EmuStop, .param = external});
    waitMessage();
}

void EmuThread::emuExit()
{
    sendMessage(msg_Exit);
    waitAllMessages();
}

void EmuThread::emuFrameStep()
{
    if (emuPauseStack < emuPauseStackPauseThreshold)
        sendMessage(msg_EmuPause);
    sendMessage(msg_EmuFrameStep);
    waitAllMessages();
}

void EmuThread::emuReset()
{
    sendMessage(msg_EmuReset);
    waitMessage();
}

bool EmuThread::emuIsRunning()
{
    return emuStatus == emuStatus_Running;
}

bool EmuThread::emuIsActive()
{
    return emuActive;
}

int EmuThread::bootROM(const QStringList& filename, QString& errorstr)
{
    sendMessage({.type = msg_BootROM, .param = filename});
    waitMessage();
    if (!msgResult)
    {
        errorstr = msgError;
        return msgResult;
    }

    sendMessage(msg_EmuRun);
    waitMessage();
    errorstr = "";
    return msgResult;
}

int EmuThread::bootFirmware(QString& errorstr)
{
    sendMessage(msg_BootFirmware);
    waitMessage();
    if (!msgResult)
    {
        errorstr = msgError;
        return msgResult;
    }

    sendMessage(msg_EmuRun);
    waitMessage();
    errorstr = "";
    return msgResult;
}

int EmuThread::insertCart(const QStringList& filename, bool gba, QString& errorstr)
{
    MessageType msgtype = gba ? msg_InsertGBACart : msg_InsertCart;

    sendMessage({.type = msgtype, .param = filename});
    waitMessage();
    errorstr = msgResult ? "" : msgError;
    return msgResult;
}

void EmuThread::ejectCart(bool gba)
{
    sendMessage(gba ? msg_EjectGBACart : msg_EjectCart);
    waitMessage();
}

int EmuThread::insertGBAAddon(int type, QString& errorstr)
{
    sendMessage({.type = msg_InsertGBAAddon, .param = type});
    waitMessage();
    errorstr = msgResult ? "" : msgError;
    return msgResult;
}

int EmuThread::saveState(const QString& filename)
{
    sendMessage({.type = msg_SaveState, .param = filename});
    waitMessage();
    return msgResult;
}

int EmuThread::loadState(const QString& filename)
{
    sendMessage({.type = msg_LoadState, .param = filename});
    waitMessage();
    return msgResult;
}

int EmuThread::undoStateLoad()
{
    sendMessage(msg_UndoStateLoad);
    waitMessage();
    return msgResult;
}

int EmuThread::importSavefile(const QString& filename)
{
    sendMessage(msg_EmuReset);
    sendMessage({.type = msg_ImportSavefile, .param = filename});
    waitMessage(2);
    return msgResult;
}

void EmuThread::enableCheats(bool enable)
{
    sendMessage({.type = msg_EnableCheats, .param = enable});
    waitMessage();
}

void EmuThread::updateRenderer()
{
    auto nds = emuInstance->nds;

    Plugins::Plugin* plugin = pluginForRenderer();
    rendererPlugin = plugin;

    if (videoRenderer != lastVideoRenderer)
    {
        switch (videoRenderer)
        {
            case renderer3D_Software:
                nds->SetRenderer(std::make_unique<SoftRenderer>(*nds));
                break;
            case renderer3D_OpenGL:
                nds->SetRenderer(std::make_unique<GLRenderer>(*nds, plugin, false));
                break;
            case renderer3D_OpenGLCompute:
                nds->SetRenderer(std::make_unique<GLRenderer>(*nds, plugin, true));
                break;
            default: __builtin_unreachable();
        }
    }
    lastVideoRenderer = videoRenderer;

    melonDS::RendererSettings settings = renderSettings();
    nds->GetRenderer().SetRenderSettings(settings);
}

melonDS::RendererSettings EmuThread::renderSettings()
{
    auto& cfg = emuInstance->getGlobalConfig();
    return {
        .ScaleFactor = cfg.GetInt("3D.GL.ScaleFactor"),
        .Threaded = cfg.GetBool("3D.Soft.Threaded"),
        .HiresCoordinates = cfg.GetBool("3D.GL.HiresCoordinates"),
        .BetterPolygons = cfg.GetBool("3D.GL.BetterPolygons")
    };
}

void EmuThread::compileShaders()
{
    auto& renderer = emuInstance->nds->GPU.GetRenderer();
    int currentShader, shadersCount;
    u64 startTime = SDL_GetPerformanceCounter();
    // kind of hacky to look at the wallclock, though it is easier than
    // than disabling vsync
    do
    {
        renderer.ShaderCompileStep(currentShader, shadersCount);
    }
    while (renderer.NeedsShaderCompile() &&
             (SDL_GetPerformanceCounter() - startTime) * perfCountsSec < 1.0 / 6.0);
    emuInstance->osdAddMessage(0, "Compiling shader %d/%d", currentShader+1, shadersCount);
}

// ---- online sessions -------------------------------------------------------------
//
// An online session (melonDS::RollbackNet::OnlineSession) runs its own machine:
// one console per player, the local player's shown and heard, the others
// headless. While it runs, emuInstance->nds points to the local player's
// console so that the screens and the audio output show that console; the
// game that was loaded before stays paused underneath and comes back after.

void EmuThread::netplayStart(std::shared_ptr<NetplayStartRequest> req)
{
    sendMessage({.type = msg_NetplayStart, .param = QVariant::fromValue(req)});
    waitMessage();
}

void EmuThread::netplayLeave(const QString& reason, bool failed)
{
    sendMessage({.type = msg_NetplayLeave, .param = QVariant::fromValue(NetplayLeaveRequest {reason, failed})});
    waitMessage();
}

void EmuThread::netplaySendChat(const QString& text)
{
    sendMessage({.type = msg_NetplayChat, .param = text});
    waitMessage();
}

void EmuThread::netplayBegin(std::shared_ptr<NetplayStartRequest> req)
{
    using namespace melonDS::RollbackNet;

    if (!req || !req->Link)
        return;
    if (netSession)
    {
        req->Link->Close();
        emit netplayEnded("An online session is already running.", true);
        return;
    }

    LocalSetup local;
    if (!emuInstance->readLastROM(local.ROM, local.ROMName))
    {
        req->Link->Close();
        emit netplayEnded("Open the game you want to play online first (File > Open ROM...).", true);
        return;
    }

    // this player's save: what the loaded game has now
    if (emuInstance->nds && emuInstance->cartInserted())
    {
        const u8* save = emuInstance->nds->GetNDSSave();
        u32 len = emuInstance->nds->GetNDSSaveLength();
        if (save && len)
            local.Save.assign(save, save + len);
    }

    // the console settings the other players' copies of this console get
    Config::Table fw = emuInstance->localCfg.GetTable("Firmware");
    // the online name, which the consoles show as the DS nickname (its first 10
    // characters) and the session as the player's name
    local.Profile.Name = req->PlayerName.empty() ? fw.GetString("Username") : req->PlayerName;
    if (local.Profile.Name.empty())
        local.Profile.Name = "melonDS";
    local.Profile.Message = fw.GetString("Message");
    int lang = fw.GetInt("Language");
    local.Profile.Language = (lang >= 0 && lang <= 5) ? lang : 1;
    local.Profile.BirthdayMonth = std::clamp(fw.GetInt("BirthdayMonth"), 1, 12);
    local.Profile.BirthdayDay = std::clamp(fw.GetInt("BirthdayDay"), 1, 31);
    int color = fw.GetInt("FavouriteColour");
    local.Profile.FavoriteColor = (color >= 0 && color <= 15) ? color : 0;

    local.InputDelay = req->InputDelay;
    local.MaxPrediction = req->MaxPrediction;
    local.AudioSampleRate = emuInstance->audioFreq;
    // threads running the session's consoles (0: one per console, up to the cores)
    local.Threads = emuInstance->getGlobalConfig().GetInt("Netplay.Threads");
    local.Version = MELONDS_VERSION;
    // the host's clock is the one used
    QDateTime now = QDateTime::currentDateTime();
    local.Year = now.date().year();
    local.Month = now.date().month();
    local.Day = now.date().day();
    local.Hour = now.time().hour();
    local.Minute = now.time().minute();
    local.Second = now.time().second();

    // the game loaded before stays paused under the session
    if (emuStatus == emuStatus_Running || emuStatus == emuStatus_FrameStep)
    {
        emuPauseStack++;
        prevEmuStatus = emuStatus_Running;
        emuStatus = emuStatus_Paused;
        emit windowEmuPause(true);
    }
    emuInstance->audioDisable();

    // What the game's plugin plays stops, until the game does it again after the
    // session. The plugin itself goes on with the session's game (netplayStep()),
    // which it can't change: the other players' computers have to run the same one.
    if (!emuInstance->plugin->isStock())
    {
        if (emuInstance->settingsViewOpen)
            emit windowCloseSettings();
        emit windowStopAllBgm();
        if (emuInstance->plugin->IsReplacementCutsceneRunning())
            emit windowStopVideo();
    }
    if (emuInstance->isPluginRumbling)
    {
        emuInstance->inputRumbleStop();
        emuInstance->isPluginRumbling = false;
    }

    netRequest = req;
    netSession = std::make_unique<OnlineSession>(req->Link, req->Host, std::move(local));
    netShowing = false;
    netLastStatus.clear();
    netActive = true;
}

void EmuThread::netplayShow()
{
    emuInstance->audioDisable();
    emuInstance->renderLock.lock();
    netSavedNDS = emuInstance->nds;
    emuInstance->nds = netSession->Machine()->Console(netSession->LocalPlayer());
    emuInstance->renderLock.unlock();
    netSavedActive = emuActive;
    emuActive = true;
    netShowing = true;
    netHotkeyPress = netPluginPress = 0;
    netInputReady = false;
    updatePlugin();
    netplayUpdateMirror();
    // (a session that starts with melonDS: nothing counts these down any more)
    screenBlankFrames = 0;
    emuInstance->audioEnable();

    double now = SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
    netNextFrame = now;
    netMeasureStart = now;
    netFrames = 0;
    emit netplayGameStarted();
}

// The session's consoles use the software renderer, which draws the same picture on
// every computer: games can capture it to their memory. With an OpenGL renderer in
// the video settings, this player's console also gets that one, to draw what is
// shown, as it does out of a session: upscaled, and with the plugin's changes.
void EmuThread::netplayUpdateMirror()
{
    melonDS::GPU& gpu = emuInstance->nds->GPU;

    int renderer = renderer3D_Software;
    if (useOpenGL)
    {
        emuInstance->makeCurrentGL();
        renderer = emuInstance->getGlobalConfig().GetInt("3D.Renderer");
    }
    Plugins::Plugin* plugin = pluginForRenderer();

    bool changed = renderer != netMirrorRenderer || plugin != netMirrorPlugin;
    if (changed)
    {
        std::unique_ptr<melonDS::Renderer> mirror;
        if (renderer != renderer3D_Software)
            mirror = std::make_unique<GLRenderer>(*emuInstance->nds, plugin, renderer == renderer3D_OpenGLCompute);
        if (!gpu.SetMirror(std::move(mirror)) && renderer != renderer3D_Software)
            Log(LogLevel::Error, "netplay: the OpenGL renderer did not start, showing the software renderer's picture\n");
        netMirrorRenderer = renderer;
        netMirrorPlugin = plugin;
    }
    if (changed || videoSettingsDirty)
    {
        if (useOpenGL) emuInstance->setVSyncGL(true);
        if (gpu.GetMirror())
        {
            melonDS::RendererSettings settings = renderSettings();
            gpu.GetMirror()->SetRenderSettings(settings);
        }
        videoSettingsDirty = false;
    }

    // one a frame: until they are ready, the software renderer's picture is shown
    if (gpu.GetMirror() && gpu.GetMirror()->NeedsShaderCompile())
    {
        int current, count;
        gpu.GetMirror()->ShaderCompileStep(current, count);
    }
}

void EmuThread::netplayRemoveMirror()
{
    if (netShowing && netMirrorRenderer != renderer3D_Software)
    {
        emuInstance->makeCurrentGL();
        emuInstance->nds->GPU.SetMirror(nullptr);
    }
    netMirrorRenderer = renderer3D_Software;
    netMirrorPlugin = nullptr;
}

void EmuThread::netplayStep()
{
    using namespace melonDS::RollbackNet;
    OnlineSession& s = *netSession;

    s.Poll();

    QString status = QString::fromStdString(s.StatusText());
    if (status != netLastStatus)
    {
        netLastStatus = status;
        emit netplayStatus(status);
        if (s.GetPhase() != OnlineSession::Phase::Running && s.GetPhase() != OnlineSession::Phase::Ended)
            emuInstance->osdAddMessage(0, "%s", status.toUtf8().constData());
    }
    for (const ChatLine& line : s.TakeChat())
    {
        QString text = QString::fromStdString(line.Text);
        if (line.Player < 0)
        {
            emit netplayChat(QString(), text, true);
            emuInstance->osdAddMessage(0, "%s", text.toUtf8().constData());
        }
        else
        {
            QString name = QString::fromStdString(s.PlayerName(line.Player));
            emit netplayChat(name, text, false);
            emuInstance->osdAddMessage(0, "%s: %s", name.toUtf8().constData(), text.toUtf8().constData());
        }
    }

    if (s.GetPhase() == OnlineSession::Phase::Ended)
    {
        netplayFinish();
        return;
    }
    if (s.GetPhase() != OnlineSession::Phase::Running)
    {
        SDL_Delay(4);
        return;
    }
    if (!netShowing)
        netplayShow();

    netHotkeyPress |= emuInstance->hotkeyPress;
    netPluginPress |= emuInstance->pluginPress;

    const double freq = (double)SDL_GetPerformanceFrequency();
    double now = SDL_GetPerformanceCounter() / freq;
    if (now < netNextFrame)
    {
        // not time for the next frame yet
        if (netNextFrame - now > 0.0015)
            SDL_Delay(1);
        return;
    }

    // The plugin may change this player's input, which the session then sends to the
    // others like any other: once a frame, though a frame can take several tries.
    Plugins::Plugin* plugin = nullptr;
    if (!netInputReady)
    {
        emuInstance->hotkeyPress = netHotkeyPress;
        emuInstance->pluginPress = netPluginPress;
        netHotkeyPress = netPluginPress = 0;
        updatePlugin();
        netplayUpdateMirror();
        if (!emuInstance->plugin->isStock())
            refreshPluginGameScene();
        netInput = PlayerInput::FromFrontend(emuInstance->inputMask, emuInstance->isTouching,
                                             emuInstance->touchX, emuInstance->touchY);
        netInputReady = true;
    }
    if (!emuInstance->plugin->isStock())
        plugin = emuInstance->plugin;

    if (useOpenGL)
        emuInstance->makeCurrentGL();
    RollbackSession::FrameResult res = s.RunFrame(netInput);
    if (res == RollbackSession::FrameResult::Ran)
    {
        netInputReady = false;
        if (plugin)
        {
            refreshPluginMouse();
            plugin->buildShapes();
        }
        emuInstance->drawScreen();
        if (!useOpenGL)
            emit windowUpdate();
        emit signalLuaUpdate();

        const double frameTime = 1.0 / 59.8261;
        netNextFrame += frameTime * (1.0 + s.TakeFrameWait());
        if (now - netNextFrame > 0.1)
            netNextFrame = now + frameTime;     // fell behind: do not race to catch up

        netFrames++;
        if (now - netMeasureStart >= 1.0)
        {
            SessionStats st = s.Stats();
            char title[160];
            snprintf(title, sizeof(title), "[%.0f] melonDS online - %s vs %s - ping %d ms, delay %d, rollback %d",
                     netFrames / (now - netMeasureStart),
                     s.PlayerName(0).c_str(), s.PlayerName(1).c_str(),
                     st.Ping, s.InputDelay(), st.LastRollbackDepth);
            changeWindowTitle(title);
            netFrames = 0;
            netMeasureStart = now;
        }
    }
    else if (res == RollbackSession::FrameResult::Waiting)
    {
        // waiting for the other player's inputs
        netNextFrame = std::max(netNextFrame, now);
        SDL_Delay(1);
    }
}

void EmuThread::netplayFinish()
{
    std::string reason = netSession->EndReason();
    bool failed = netSession->HowEnded() == melonDS::RollbackNet::OnlineSession::EndKind::Failed;

    std::vector<u8> save;
    if (netRequest && netRequest->KeepSave && netShowing)
        save = netSession->LocalSave();

    if (netShowing)
    {
        emuInstance->audioDisable();
        netplayRemoveMirror();
        videoSettingsDirty = true;  // they may have changed for the renderer used now
        emuInstance->renderLock.lock();
        emuInstance->nds = netSavedNDS;
        emuInstance->renderLock.unlock();
        emuActive = netSavedActive;
        netShowing = false;
    }
    netSavedNDS = nullptr;
    emuInstance->plugin->setOnline(false, emuInstance->nds);

    netSession.reset();
    if (netRequest && netRequest->Link)
        netRequest->Link->Close();
    netRequest.reset();
    netActive = false;

    if (emuInstance->nds)
    {
        emuInstance->plugin->onLoadState();
    }

    if (!save.empty() && emuInstance->nds && emuInstance->cartInserted())
    {
        emuInstance->nds->SetNDSSave(save.data(), (u32)save.size());
        reason += " Your save file now has what the game saved during the session.";
    }

    char title[100];
    snprintf(title, sizeof(title), "melonDS " MELONDS_VERSION);
    changeWindowTitle(title);
    emit netplayEnded(QString::fromStdString(reason), failed);
}
