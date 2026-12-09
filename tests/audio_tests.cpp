#include "game_audio.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    try {
        auto require = [](bool passed, const char *message) { if (!passed) throw std::runtime_error(message); };
        using State = pulse::RunState;
        using Mode = GameAudio::Mode;
        GameAudio audio(false);
        require(audio.assetsReady() && audio.error().isEmpty(), "embedded audio assets did not load");
        require(audio.musicFrames() > 44100 * 20, "music loop is unexpectedly short");
        std::vector<qint16> buffer(4410 * 2);
        audio.sync(true, State::Ready, false, false);
        audio.sync(true, State::Ready, true, false);
        audio.render(buffer.data(), 4410);
        require(audio.mode() == Mode::Silent && std::all_of(buffer.begin(), buffer.end(), [](auto x) { return x == 0; }),
                "preview or ready state produced music");
        audio.sync(true, State::Playing, false, false);
        audio.render(buffer.data(), 4410);
        const auto beginning = buffer;
        require(audio.musicStarts() == 1 && std::any_of(buffer.begin(), buffer.end(), [](auto x) { return x != 0; }),
                "music did not start with the ball");
        audio.sync(true, State::Playing, false, true);
        audio.render(buffer.data(), 4410);
        require(audio.paused() && std::all_of(buffer.begin(), buffer.end(), [](auto x) { return x == 0; }), "pause was audible");
        audio.sync(true, State::Playing, false, false);
        audio.render(buffer.data(), 4410);
        require(!audio.paused() && audio.musicStarts() == 1 && buffer != beginning, "resume restarted the music");
        audio.sync(true, State::Failed, false, false);
        audio.sync(true, State::Failed, false, false);
        require(audio.mode() == Mode::Failure && audio.failurePlays() == 1, "failure sound repeated or music continued");
        for (int i = 0; i < 12; ++i) audio.render(buffer.data(), 4410);
        require(audio.mode() == Mode::Silent, "failure sound did not finish");
        audio.reset();
        audio.sync(true, State::Playing, false, false);
        audio.render(buffer.data(), 4410);
        require(buffer == beginning, "retry did not start the music from the beginning");
        audio.reset();
        audio.sync(true, State::Playing, false, false);
        std::vector<qint16> loop(audio.musicFrames() * 2);
        audio.render(loop.data(), audio.musicFrames());
        audio.render(buffer.data(), 4410);
        require(buffer == beginning, "music did not loop seamlessly at the asset boundary");
        audio.setMuted(true);
        audio.render(buffer.data(), 4410);
        require(std::all_of(buffer.begin(), buffer.end(), [](auto x) { return x == 0; }), "mute produced sound");
        audio.setMuted(false);
        audio.setVolume(0);
        audio.render(buffer.data(), 4410);
        require(std::all_of(buffer.begin(), buffer.end(), [](auto x) { return x == 0; }), "zero volume produced sound");
        audio.sync(true, State::Complete, false, false);
        audio.sync(true, State::Complete, false, false);
        require(audio.mode() == Mode::Victory && audio.victoryPlays() == 1, "completion did not play one victory cue");
        audio.setVolume(.65f);
        audio.render(buffer.data(), 4410);
        require(std::any_of(buffer.begin(), buffer.end(), [](auto x) { return x != 0; }), "victory cue is silent");
        for (int i = 0; i < 40; ++i) audio.render(buffer.data(), 4410);
        audio.sync(true, State::Complete, false, false);
        require(audio.mode() == Mode::Silent && audio.victoryPlays() == 1, "victory cue repeated or failed to expire");
        audio.reset();
        require(audio.mode() == Mode::Silent, "restart did not stop the victory cue");
        audio.sync(false, State::Playing, false, false);
        require(audio.mode() == Mode::Silent, "a demonstration started game music");
        std::cout << "PASS audio assets, preview, start, pause, resume, failure-once, retry, looping, mute, volume, victory-once and demos\n";

        if (app.arguments().contains("--play")) {
            GameAudio audible;
            audible.sync(true, State::Playing, false, false);
            require(audible.outputReady() && audible.error().isEmpty(), "native audio output failed to open");
            QElapsedTimer timer; timer.start();
            while (timer.elapsed() < 4000) { app.processEvents(); QThread::msleep(3); }
            audible.sync(true, State::Failed, false, false);
            timer.restart();
            while (timer.elapsed() < 1000) { app.processEvents(); QThread::msleep(3); }
            audible.reset();
            audible.sync(true, State::Playing, false, false);
            audible.sync(true, State::Complete, false, false);
            timer.restart();
            while (timer.elapsed() < 4000) { app.processEvents(); QThread::msleep(3); }
            require(audible.error().isEmpty(), "native audio output reported an error");
            std::cout << "PASS native output: music, failure sound and victory cue\n";
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
