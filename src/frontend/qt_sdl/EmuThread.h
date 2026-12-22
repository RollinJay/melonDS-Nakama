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

#ifndef EMUTHREAD_H
#define EMUTHREAD_H

#include <QThread>
#include <QMutex>
#include <QSemaphore>
#include <QWaitCondition>
#include <QQueue>
#include <QVariant>

#include <atomic>
#include <variant>
#include <optional>
#include <list>
#include <memory>
#include <string>

#include "NDSCart.h"
#include "GBACart.h"
#include "plugins/Plugin.h"
#include "NetplayInput.h"

namespace melonDS
{
class NDS;
namespace RollbackNet
{
class OnlineSession;
class P2PLink;
}
}

// What the UI hands the emulation thread to start an online session: the
// connection to the other player (it may still be opening) and the
// preferences; the emulation thread adds the game, the save and the
// firmware settings.
struct NetplayStartRequest
{
    std::shared_ptr<melonDS::RollbackNet::P2PLink> Link;
    bool Host = false;
    int InputDelay = -1;        // -1: from the round trip
    int MaxPrediction = 8;
    bool KeepSave = false;      // write the save this player's console ends with
    std::string PlayerName;     // the online name (also the DS nickname); empty: the firmware nickname
};
Q_DECLARE_METATYPE(std::shared_ptr<NetplayStartRequest>)

// Why the UI ends an online session: empty when the player leaves; Failed
// when the UI found that the session cannot go on.
struct NetplayLeaveRequest
{
    QString Reason;
    bool Failed = false;
};
Q_DECLARE_METATYPE(NetplayLeaveRequest)

class EmuInstance;
class MainWindow;
class ScreenPanelGL;

class EmuThread : public QThread
{
    Q_OBJECT
    void run() override;

public:
    explicit EmuThread(EmuInstance* inst, QObject* parent = nullptr);
    ~EmuThread() override;     // defined where OnlineSession is complete

    void attachWindow(MainWindow* window);
    void detachWindow(MainWindow* window);

    enum MessageType
    {
        msg_Exit,

        msg_EmuRun,
        msg_EmuPause,
        msg_EmuUnpause,
        msg_EmuStop,
        msg_EmuFrameStep,
        msg_EmuReset,

        msg_InitGL,
        msg_DeInitGL,
        msg_BorrowGL,

        msg_BootROM,
        msg_BootFirmware,
        msg_InsertCart,
        msg_EjectCart,
        msg_InsertGBACart,
        msg_InsertGBAAddon,
        msg_EjectGBACart,

        msg_LoadState,
        msg_SaveState,
        msg_UndoStateLoad,

        msg_ImportSavefile,

        msg_EnableCheats,

        msg_NetplayStart,
        msg_NetplayLeave,
        msg_NetplayChat,
    };

    struct Message
    {
        MessageType type;
        QVariant param;
    };

    void sendMessage(Message msg);
    void waitMessage(int num = 1);
    void waitAllMessages();

    void sendMessage(MessageType type)
    {
        return sendMessage({.type = type});
    }

    void changeWindowTitle(char* title);

    // to be called from the UI thread
    void emuRun();
    void emuPause(bool broadcast = true);
    void emuUnpause(bool broadcast = true);
    void emuTogglePause(bool broadcast = true);
    void emuStop(bool external);
    void emuExit();
    void emuFrameStep();
    void emuReset();

    int bootROM(const QStringList& filename, QString& errorstr);
    int bootFirmware(QString& errorstr);
    int insertCart(const QStringList& filename, bool gba, QString& errorstr);
    void ejectCart(bool gba);
    int insertGBAAddon(int type, QString& errorstr);

    int saveState(const QString& filename);
    int loadState(const QString& filename);
    int undoStateLoad();

    int importSavefile(const QString& filename);

    void enableCheats(bool enable);

    // online rollback sessions (to be called from the UI thread)
    void netplayStart(std::shared_ptr<NetplayStartRequest> req);
    // ends the session: the player leaves, or (failed) the session fails for that reason
    void netplayLeave(const QString& reason = QString(), bool failed = false);
    void netplaySendChat(const QString& text);
    bool netplayActive() const { return netActive.load(); }
    // whether the game's plugin runs: always but while an online session starts
    bool pluginRuns() const { return !netActive.load() || netShowing.load(); }

    bool emuIsRunning();
    bool emuIsActive();

    // Request opening the settings overlay from the UI thread (e.g. the Game Settings menu
    // action). Picked up in run() so the same pause bookkeeping as the HK_OpenSettings hotkey runs.
    void requestOpenSettings() { openSettingsRequested = true; }

    void initContext(int win);
    void deinitContext(int win);
    void borrowGL();
    void returnGL();
    void updateVideoSettings() { videoSettingsDirty = true; }
    void updateVideoRenderer() { videoSettingsDirty = true; lastVideoRenderer = -1; }

    // frames to leave the screen blank for, after a replacement cutscene
    std::atomic<int> screenBlankFrames {0};

    QWaitCondition glBorrowCond;
    QMutex glBorrowMutex;

signals:
    void windowUpdate();
    void windowTitleChange(QString title);

    void windowEmuStart();
    void windowEmuStop();
    void windowEmuPause(bool pause);
    void windowEmuReset();

    void windowLimitFPSChange();

    void autoScreenSizingChange(int sizing);

    void windowFullscreenToggle();
    void windowSetDisplayMode(int mode, int width, int height);

    void swapScreensToggle();
    void screenEmphasisToggle();

    void syncVolumeLevel();

    void netplayStatus(QString text);
    void netplayChat(QString name, QString text, bool notice);
    void netplayGameStarted();
    // failed: the session did not end by a player leaving it (no connection,
    // different games, a desync, ...)
    void netplayEnded(QString reason, bool failed);

    void signalLuaUpdate();

    void windowStartBgmMusic(quint16 bgmId, quint8 volume, bool bStoreResumePos, quint32 delayAtStart, QString filePath);
    void windowStopBgmMusic(quint16 bgmId, bool bStoreResumePos, quint32 fadeOutDuration);
    void windowPauseBgmMusic();
    void windowUnpauseBgmMusic();
    void windowUpdateBgmMusicVolume(quint8 volume);
    void windowStopAllBgm();

    void windowStartVideo(QString videoFilePath, QString subtitlesFilePath);
    void windowStopVideo();
    void windowPauseVideo();
    void windowUnpauseVideo();

    void windowShowCutscenePauseMenu(int selection);
    void windowUpdateCutscenePauseMenu(int selection);
    void windowHideCutscenePauseMenu();
    void windowPlayMenuSound(int kind);

    void windowShowGamePauseMenu();
    void windowHideGamePauseMenu();
    void windowUpdateGamePauseMenu(int selection);
    void windowRefreshGamePauseMenuContent();

    void windowOpenSettings();
    void windowCloseSettings();

private:
    MainWindow* mainWindow = nullptr;

    std::atomic<bool> openSettingsRequested {false};

    void handleMessages();

    void updateRenderer();
    void compileShaders();
    melonDS::RendererSettings renderSettings();

    void netplayBegin(std::shared_ptr<NetplayStartRequest> req);
    void netplayStep();
    void netplayShow();
    void netplayFinish();
    void netplayUpdateMirror();
    void netplayRemoveMirror();

    enum EmuStatusKind
    {
        emuStatus_Exit,
        emuStatus_Running,
        emuStatus_Paused,
        emuStatus_FrameStep,
    };

    EmuStatusKind prevEmuStatus;
    EmuStatusKind emuStatus;
    bool emuActive;

    constexpr static int emuPauseStackRunning = 0;
    constexpr static int emuPauseStackPauseThreshold = 1;
    int emuPauseStack;

    int msgResult = 0;
    QString msgError;

    QMutex msgMutex;
    QSemaphore msgSemaphore;
    QQueue<Message> msgQueue;

    EmuInstance* emuInstance;

    int autoScreenSizing;

    // online session (see netplayStep)
    std::unique_ptr<melonDS::RollbackNet::OnlineSession> netSession;
    std::shared_ptr<NetplayStartRequest> netRequest;
    std::atomic<bool> netActive {false};
    melonDS::NDS* netSavedNDS = nullptr;
    std::atomic<bool> netShowing {false};  // the session's game is the one on screen
    bool netSavedActive = false;
    int netSavedStatus = 0;
    QString netLastStatus;
    double netNextFrame = 0;
    double netMeasureStart = 0;
    unsigned netFrames = 0;
    // keys pressed since the last frame, and that frame's input once the plugin had it
    melonDS::u32 netHotkeyPress = 0, netPluginPress = 0;
    melonDS::RollbackNet::PlayerInput netInput;
    bool netInputReady = false;
    // the session's OpenGL picture (GPU::SetMirror): the renderer and plugin it has
    int netMirrorRenderer = 0;
    Plugins::Plugin* netMirrorPlugin = nullptr;

    void updatePlugin();
    Plugins::Plugin* pluginForRenderer();
    Plugins::Plugin* rendererPlugin = nullptr; // what the current renderer was given
    bool pluginTogglePause();
    bool pluginShouldFastForward();
    void refreshPluginGameScene();
    void refreshPluginState();
    void refreshPluginMouse();
    void startReplacementCutscene(const std::string& videoPath, const std::string& subtitlesPath);
    void resumeEmulatorAfterBothIngamePrerenderedCutsceneAndReplacementCutsceneEnded();

    int lastVideoRenderer = -1;

    double perfCountsSec;

    bool useOpenGL;
    int videoRenderer;
    bool videoSettingsDirty;
};

#endif // EMUTHREAD_H
