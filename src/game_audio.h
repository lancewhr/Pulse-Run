#pragma once

#include "simulation.h"
#include <QString>
#include <memory>

class GameAudio {
  public:
    GameAudio();
    ~GameAudio();
    void sync(bool game, pulse::RunState state, bool preview, bool paused);
    void reset();
    void setMuted(bool muted);
    QString error() const;

  private:
    enum class Mode { Silent, Music, Failure, Victory };
    void render(qint16 *samples, std::size_t frames);
    Mode mode() const;
    bool paused() const;
    struct Impl;
    std::unique_ptr<Impl> m;
};
