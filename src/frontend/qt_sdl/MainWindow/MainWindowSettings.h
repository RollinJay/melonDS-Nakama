/*
    Copyright 2016-2023 melonDS team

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

#ifndef MAINWINDOWSETTINGS_H
#define MAINWINDOWSETTINGS_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QMediaPlayer>
#include <QVideoWidget>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QAudioDevice>
#include <QTimer>

#include "Config.h"

class EmuInstance;

namespace melonMix {
class AudioPlayer;
}

// The base of the main windows: the game's screen, with a plugin's replacement
// cutscenes shown in its place, and the replacement background music.
class MainWindowSettings : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindowSettings(EmuInstance* inst, QWidget* parent);
    ~MainWindowSettings();

public slots:
    void asyncStartBgmMusic(quint16 bgmId, quint8 volume, bool bResumePos, quint32 delayAtStart, QString bgmMusicFilePath);
    void asyncStopBgmMusic(quint16 bgmId, bool bStoreResumePos, quint32 fadeOutDuration);
    void asyncPauseBgmMusic();
    void asyncUnpauseBgmMusic();
    void asyncUpdateBgmMusicVolume(quint8 ramVolume);
    void asyncStopAllBgm();

    void startBgmMusic(quint16 bgmId, quint8 volume, bool bResumePos, QString bgmMusicFilePath);
    void stopBgmMusic(quint16 bgmId, bool bStoreResumePos, quint32 fadeOutDuration);
    void pauseBgmMusic();
    void unpauseBgmMusic();
    void stopAllBgm();

    void updateBgmMusicVolume(quint8 ramVolume);

    void asyncStartVideo(QString videoFilePath);
    void asyncStopVideo();
    void asyncPauseVideo();
    void asyncUnpauseVideo();

    void startVideo(QString videoFilePath);
    void stopVideo();
    void pauseVideo();
    void unpauseVideo();

private slots:
    void onBgmFadeOutCompleted(melonMix::AudioPlayer* playerStopped);
    void startBgmMusicDelayed(quint16 bgmId, quint8 volume, bool bResumePos, QString bgmMusicFilePath);

protected:
    void onAudioOutputsChanged();

    virtual void showGame() = 0;

private:
    Config::Table& localCfg;
    EmuInstance* emuInstance;

    QScopedPointer<QMediaDevices> mediaDevices;
    QAudioDevice currentOutputDevice;

    // made when they are first needed: most games never do
    QVideoWidget* playerWidget = nullptr;
    QScopedPointer<QAudioOutput> playerAudioOutput;
    QMediaPlayer* player = nullptr;

    QList<melonMix::AudioPlayer*> bgmPlayers;
    QScopedPointer<QTimer> delayedBgmStart;
    quint16 bgmToResumeId = 0;
    quint64 bgmToResumePosition = 0;

    void createMediaDevices();
    void createVideoPlayer();
    qreal getBgmMusicVolume(quint8 ramVolume);
};

#endif // MAINWINDOWSETTINGS_H
