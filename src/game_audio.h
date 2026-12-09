#pragma once

#include "simulation.h"
#include <QString>
#include <memory>

class GameAudio {
  public:
    enum class Mode { Silent, Music, Failure, Victory };
    explicit GameAudio(bool outputEnabled = true);
    ~GameAudio();
    void sync(bool game, pulse::RunState state, bool preview, bool paused);
    void reset();
    void setMuted(bool muted);
    void setVolume(float volume);
    void setOutputEnabled(bool enabled);
    void render(qint16 *samples, std::size_t frames);
    Mode mode() const;
    bool paused() const;
    bool assetsReady() const;
    bool outputReady() const;
    QString error() const;
    std::size_t musicStarts() const;
    std::size_t failurePlays() const;
    std::size_t victoryPlays() const;
    std::size_t musicFrames() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> m;
};
