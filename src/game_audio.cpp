#include "game_audio.h"
#include <QFile>
#include <QTimer>
#include <QtEndian>
#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#elif defined(__APPLE__)
#include <AudioToolbox/AudioToolbox.h>
#endif

namespace {
constexpr int sampleRate = 44100, channels = 2, bufferFrames = 1024;

std::vector<qint16> loadWave(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QByteArray data = file.readAll();
    if (data.size() < 44 || data.first(4) != "RIFF" || data.mid(8, 4) != "WAVE") return {};
    bool validFormat = false;
    for (qsizetype offset = 12; offset + 8 <= data.size();) {
        const auto length = qFromLittleEndian<quint32>(data.constData() + offset + 4);
        const qsizetype start = offset + 8;
        if (length > data.size() - start) return {};
        if (data.mid(offset, 4) == "fmt " && length >= 16)
            validFormat = qFromLittleEndian<quint16>(data.constData() + start) == 1 &&
                qFromLittleEndian<quint16>(data.constData() + start + 2) == channels &&
                qFromLittleEndian<quint32>(data.constData() + start + 4) == sampleRate &&
                qFromLittleEndian<quint16>(data.constData() + start + 14) == 16;
        if (data.mid(offset, 4) == "data" && validFormat && length % 4 == 0) {
            std::vector<qint16> result(length / 2);
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = qFromLittleEndian<qint16>(data.constData() + start + i * 2);
            return result;
        }
        offset = start + length + (length & 1);
    }
    return {};
}
}

struct GameAudio::Impl {
    GameAudio *owner;
    mutable std::mutex mutex;
    std::vector<qint16> music = loadWave(":/resources/audio/cyber_pulse.wav");
    std::vector<qint16> failure = loadWave(":/resources/audio/failure.wav");
    std::vector<qint16> victory = loadWave(":/resources/audio/victory.wav");
    Mode mode = Mode::Silent;
    pulse::RunState previous = pulse::RunState::Ready;
    bool paused = false, muted = false, enabled = true, ready = false;
    float volume = .65f;
    std::size_t cursor = 0, starts = 0, failures = 0, victories = 0;
    QString error;
#ifdef _WIN32
    HWAVEOUT device = nullptr;
    struct Buffer { WAVEHDR header{}; std::array<qint16, bufferFrames * channels> samples{}; };
    std::array<Buffer, 3> buffers{};
    QTimer timer;
#elif defined(__APPLE__)
    AudioQueueRef device = nullptr;
    std::array<AudioQueueBufferRef, 3> buffers{};
    static void callback(void *context, AudioQueueRef queue, AudioQueueBufferRef buffer) {
        auto *self = static_cast<Impl *>(context);
        if (self->owner->mode() == Mode::Silent) { AudioQueueStop(queue, false); return; }
        self->owner->render(static_cast<qint16 *>(buffer->mAudioData), bufferFrames);
        buffer->mAudioDataByteSize = bufferFrames * channels * sizeof(qint16);
        AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr);
    }
#endif

    explicit Impl(GameAudio *audio, bool output) : owner(audio), enabled(output) {
        if (music.empty() || failure.empty() || victory.empty()) error = "Game audio resources could not be loaded.";
#ifdef _WIN32
        timer.setInterval(5);
        timer.setTimerType(Qt::PreciseTimer);
        QObject::connect(&timer, &QTimer::timeout, [&] {
            for (auto &buffer : buffers)
                if ((buffer.header.dwFlags & WHDR_DONE) && owner->mode() != Mode::Silent) submit(buffer);
            if (owner->mode() == Mode::Silent && std::all_of(buffers.begin(), buffers.end(),
                [](const auto &buffer) { return buffer.header.dwFlags & WHDR_DONE; })) timer.stop();
        });
#endif
    }

    bool open() {
        if (ready) return true;
        if (!enabled || music.empty() || failure.empty() || victory.empty() || !error.isEmpty()) return false;
#ifdef _WIN32
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = channels;
        format.nSamplesPerSec = sampleRate;
        format.wBitsPerSample = 16;
        format.nBlockAlign = channels * sizeof(qint16);
        format.nAvgBytesPerSec = sampleRate * format.nBlockAlign;
        const auto result = waveOutOpen(&device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
        if (result != MMSYSERR_NOERROR) { error = "Audio output device could not be opened."; return false; }
        for (auto &buffer : buffers) {
            buffer.header.lpData = reinterpret_cast<char *>(buffer.samples.data());
            buffer.header.dwBufferLength = sizeof(buffer.samples);
            if (waveOutPrepareHeader(device, &buffer.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
                error = "Audio output buffer could not be prepared.";
                close();
                return false;
            }
        }
#elif defined(__APPLE__)
        AudioStreamBasicDescription format{};
        format.mSampleRate = sampleRate;
        format.mFormatID = kAudioFormatLinearPCM;
        format.mFormatFlags = kLinearPCMFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        format.mBytesPerPacket = format.mBytesPerFrame = channels * sizeof(qint16);
        format.mFramesPerPacket = 1;
        format.mChannelsPerFrame = channels;
        format.mBitsPerChannel = 16;
        if (AudioQueueNewOutput(&format, callback, this, nullptr, nullptr, 0, &device) != noErr) {
            error = "Audio output device could not be opened.";
            return false;
        }
        for (auto &buffer : buffers)
            if (AudioQueueAllocateBuffer(device, bufferFrames * channels * sizeof(qint16), &buffer) != noErr) {
                error = "Audio output buffer could not be prepared.";
                close();
                return false;
            }
#else
        error = "Game audio output currently supports Windows and macOS.";
        return false;
#endif
        ready = true;
        return true;
    }

#ifdef _WIN32
    void submit(Buffer &buffer) {
        owner->render(buffer.samples.data(), bufferFrames);
        if (waveOutWrite(device, &buffer.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
            error = "Audio buffer submission failed.";
    }
#endif

    void halt() {
#ifdef _WIN32
        timer.stop();
        if (device) waveOutReset(device);
#elif defined(__APPLE__)
        if (device) { AudioQueueStop(device, true); AudioQueueReset(device); }
#endif
    }

    void restart() {
        if (!open()) return;
        halt();
#ifdef _WIN32
        for (auto &buffer : buffers) submit(buffer);
        waveOutRestart(device);
        timer.start();
#elif defined(__APPLE__)
        for (auto buffer : buffers) callback(this, device, buffer);
        AudioQueueStart(device, nullptr);
#endif
    }

    void pauseOutput(bool value) {
        if (!ready) return;
#ifdef _WIN32
        if (value) { timer.stop(); waveOutPause(device); }
        else { waveOutRestart(device); timer.start(); }
#elif defined(__APPLE__)
        if (value) AudioQueuePause(device);
        else AudioQueueStart(device, nullptr);
#endif
    }

    void close() {
        halt();
#ifdef _WIN32
        if (device) {
            for (auto &buffer : buffers)
                if (buffer.header.dwFlags & WHDR_PREPARED)
                    waveOutUnprepareHeader(device, &buffer.header, sizeof(WAVEHDR));
            waveOutClose(device);
            device = nullptr;
        }
#elif defined(__APPLE__)
        if (device) { AudioQueueDispose(device, true); device = nullptr; }
#endif
        ready = false;
    }

    void play(Mode next) {
        halt();
        {
            std::lock_guard lock(mutex);
            mode = next;
            cursor = 0;
            paused = false;
            if (next == Mode::Music) ++starts;
            if (next == Mode::Failure) ++failures;
            if (next == Mode::Victory) ++victories;
        }
        if (next != Mode::Silent) restart();
    }
};

GameAudio::GameAudio(bool outputEnabled) {
    static const bool resourcesReady = [] { Q_INIT_RESOURCE(Audio); return true; }();
    Q_UNUSED(resourcesReady);
    m = std::make_unique<Impl>(this, outputEnabled);
}
GameAudio::~GameAudio() { m->close(); }

void GameAudio::sync(bool game, pulse::RunState state, bool preview, bool pause) {
    if (!game || preview || state == pulse::RunState::Ready) {
        if (mode() != Mode::Silent) reset();
        m->previous = state;
        return;
    }
    if (state == pulse::RunState::Playing) {
        if (m->previous != pulse::RunState::Playing || mode() != Mode::Music) m->play(Mode::Music);
        if (paused() != pause) {
            { std::lock_guard lock(m->mutex); m->paused = pause; }
            m->pauseOutput(pause);
        }
    } else if (state == pulse::RunState::Failed && m->previous == pulse::RunState::Playing) {
        m->play(Mode::Failure);
    } else if (state == pulse::RunState::Complete && m->previous == pulse::RunState::Playing) {
        m->play(Mode::Victory);
    }
    m->previous = state;
}

void GameAudio::reset() { m->play(Mode::Silent); m->previous = pulse::RunState::Ready; }
void GameAudio::setMuted(bool value) { std::lock_guard lock(m->mutex); m->muted = value; }
void GameAudio::setVolume(float value) { std::lock_guard lock(m->mutex); m->volume = std::clamp(value, 0.f, 1.f); }
void GameAudio::setOutputEnabled(bool value) {
    if (!value) m->close();
    m->enabled = value;
}

void GameAudio::render(qint16 *samples, std::size_t frames) {
    std::lock_guard lock(m->mutex);
    std::fill_n(samples, frames * channels, 0);
    if (m->paused || m->mode == Mode::Silent) return;
    const auto &source = m->mode == Mode::Music ? m->music : m->mode == Mode::Failure ? m->failure : m->victory;
    if (source.empty()) return;
    const float gain = m->muted ? 0.f : m->volume * (m->mode == Mode::Music ? .55f : .85f);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        if (m->cursor >= source.size() / channels) {
            if (m->mode == Mode::Music) m->cursor = 0;
            else { m->mode = Mode::Silent; break; }
        }
        for (int channel = 0; channel < channels; ++channel)
            samples[frame * channels + channel] = static_cast<qint16>(std::lround(source[m->cursor * channels + channel] * gain));
        ++m->cursor;
    }
}

GameAudio::Mode GameAudio::mode() const { std::lock_guard lock(m->mutex); return m->mode; }
bool GameAudio::paused() const { std::lock_guard lock(m->mutex); return m->paused; }
bool GameAudio::assetsReady() const { return !m->music.empty() && !m->failure.empty() && !m->victory.empty(); }
bool GameAudio::outputReady() const { return m->ready; }
QString GameAudio::error() const { return m->error; }
std::size_t GameAudio::musicStarts() const { return m->starts; }
std::size_t GameAudio::failurePlays() const { return m->failures; }
std::size_t GameAudio::victoryPlays() const { return m->victories; }
std::size_t GameAudio::musicFrames() const { return m->music.size() / channels; }
