#include "../include/exhaust_pops.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

ExhaustPops::ExhaustPops() {
    m_sampleRate = 44100.0;
    reset();
}

ExhaustPops::~ExhaustPops() {
    /* void */
}

void ExhaustPops::initialize(double sampleRate) {
    m_sampleRate = sampleRate;
    reset();
}

void ExhaustPops::reset() {
    m_activity.store(0.0f, std::memory_order_relaxed);
    m_pending = Parameters{};
    m_active = Parameters{};
    m_prevThrottle = 0.0;
    m_rpmSmoothed = 0.0;
    m_armed = false;
    m_episode = false;
    m_episodeTime = 0.0;
    m_episodeDuration = 1.0;
    m_level = 0.0;
    m_nextPopTime = 0.0;
    m_popTime = -1.0;
    m_popFrequency = 150.0;
    m_popDecay = 0.015;
    m_popAmplitude = 0.0;
    m_popPhase = 0.0;
    m_popNoiseLowPass = 0.0f;
    m_noiseState = 0xC0FFEE11u;
    m_samplePos = -1.0;
    m_recent.clear();
    for (int i = 0; i < PopVoiceCount; ++i) {
        m_voices[i].sampleIndex = -1;
        m_voices[i].pos = 0.0;
        m_voices[i].amplitude = 0.0f;
    }
    m_twoStepIndex = 0;
    m_twoStepPos = 0.0;
    m_twoStepFade = 0.0f;
    m_twoStepPlaying = false;
}

void ExhaustPops::setParameters(const Parameters &params) {
    m_pending = params;
}

void ExhaustPops::snapshot() {
    m_active = m_pending;
}

void ExhaustPops::setSample(const int16_t *data, int sampleCount) {
    if (data == nullptr || sampleCount <= 0) {
        m_sample.clear();
        m_samplePos = -1.0;
        return;
    }

    m_sample.resize(sampleCount);
    for (int i = 0; i < sampleCount; ++i) {
        m_sample[i] = (float)data[i] / 32768.0f;
    }
    m_samplePos = -1.0;
}

void ExhaustPops::clearPool() {
    m_pool.clear();
    m_recent.clear();
    for (int i = 0; i < PopVoiceCount; ++i) {
        m_voices[i].sampleIndex = -1;
    }
}

void ExhaustPops::addPoolSample(
    const int16_t *data, int sampleCount, const std::string &name)
{
    if (data == nullptr || sampleCount <= 0) return;

    PoolClip clip;
    clip.data.resize(sampleCount);
    clip.name = name;

    double squareSum = 0.0;
    int zeroCrossings = 0;
    bool previousNegative = (data[0] < 0);
    for (int i = 0; i < sampleCount; ++i) {
        const float value = (float)data[i] / 32768.0f;
        clip.data[i] = value;
        squareSum += (double)value * value;

        const bool negative = (data[i] < 0);
        if (negative != previousNegative) {
            ++zeroCrossings;
            previousNegative = negative;
        }
    }

    const double duration = sampleCount / m_sampleRate;
    clip.duration = (float)duration;
    clip.rms = (float)std::sqrt(squareSum / sampleCount);
    clip.zcr = (float)(zeroCrossings / duration);

    m_pool.push_back(std::move(clip));
}

void ExhaustPops::selectPoolForEngine(
    double redlineRpm, double boreMeters, double strokeMeters, int cylinderCount)
{
    const int keep = 4;
    if ((int)m_pool.size() <= keep) return;

    // Pop character from the engine's values: a high-revving engine gets
    // shorter, brighter pops; big bores, long strokes and more cylinders
    // get longer, deeper ones.
    const double rpmNorm = std::fmax(1000.0, redlineRpm) / 6000.0;
    const double boreMm = std::fmax(20.0, boreMeters * 1000.0);
    const double strokeMm = std::fmax(20.0, strokeMeters * 1000.0);
    const double cylinders = (double)std::fmax(1, cylinderCount);

    const double brightness =
        std::pow(rpmNorm, 0.45)
        * std::pow(86.0 / boreMm, 0.35)
        * std::pow(86.0 / strokeMm, 0.30)
        * std::pow(cylinders / 6.0, 0.05);

    const double targetZcr = 2712.0 * brightness;
    const double targetDuration = 0.33 / brightness;
    const double targetRms = 0.20;

    // Score every clip and keep the closest ones.
    std::vector<std::pair<double, int>> scored;
    scored.reserve(m_pool.size());
    for (int i = 0; i < (int)m_pool.size(); ++i) {
        const PoolClip &clip = m_pool[i];
        const double score =
            std::fabs(std::log(std::fmax(clip.zcr, 1.0f) / targetZcr))
            + std::fabs(std::log(std::fmax(clip.duration, 0.01f) / targetDuration))
            + 0.5 * std::fabs(std::log(std::fmax(clip.rms, 0.005f) / targetRms));
        scored.push_back(std::make_pair(score, i));
    }
    std::sort(scored.begin(), scored.end(),
        [](const std::pair<double, int> &a, const std::pair<double, int> &b) {
            return a.first < b.first;
        });

    std::vector<PoolClip> selected;
    selected.reserve(keep);
    std::printf("[pops] engine match: %.0f rpm, %.0f x %.0f mm, %d cyl -> "
        "target zcr %.0f Hz, %.2f s; picked",
        redlineRpm, boreMm, strokeMm, cylinderCount, targetZcr, targetDuration);
    for (int i = 0; i < keep && i < (int)scored.size(); ++i) {
        const PoolClip &clip = m_pool[scored[i].second];
        std::printf("%s %s (%.2fs, zcr %.0f)", (i == 0) ? ":" : ",",
            clip.name.c_str(), clip.duration, clip.zcr);
        selected.push_back(clip);
    }
    std::printf("\n");

    for (int i = 0; i < PopVoiceCount; ++i) m_voices[i].sampleIndex = -1;
    m_recent.clear();
    m_pool.swap(selected);
}

void ExhaustPops::clearTwoStepPool() {
    m_twoStepPool.clear();
    m_twoStepPlaying = false;
    m_twoStepFade = 0.0f;
}

void ExhaustPops::addTwoStepSample(const int16_t *data, int sampleCount) {
    if (data == nullptr || sampleCount <= 0) return;

    std::vector<float> sample(sampleCount);
    for (int i = 0; i < sampleCount; ++i) {
        sample[i] = (float)data[i] / 32768.0f;
    }
    m_twoStepPool.push_back(std::move(sample));
}

float ExhaustPops::random(unsigned int &state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return (float)((state & 0xFFFFFFu) / 8388608.0 - 1.0);
}

float ExhaustPops::fast_f() {
    const float dt = (float)(1.0 / m_sampleRate);
    const Parameters &p = m_active;

    float signal = 0.0f;

    if (p.volume > 0.0f) {
        const float throttle = std::fmin(1.0f, std::fmax(0.0f, p.throttleOpenness));
        const float rpm = std::fmax(0.0f, p.rpm);
        const float boostBar = std::fmax(0.0f, p.boost / 100000.0f);

        // Detect a throttle release. In game the throttle closes smoothly
        // over several frames (1 -> 0.5 -> 0.25 -> 0.125 ...), so arm while
        // the throttle is open and fire once it drops below the closed
        // threshold - like a sampled backfire mod's release detection.
        if (throttle > 0.30f) {
            m_armed = true;
        }
        const bool lift = m_armed && throttle < 0.15f;
        if (lift) {
            m_armed = false;
        }

        // Smoothed engine speed; its difference from the current rpm gives
        // the rev-down rate (sustained crackle needs the engine to be
        // actually revving down, like a real overrun).
        m_rpmSmoothed += (rpm - m_rpmSmoothed) * (dt / (0.10 + dt));
        const double rpmRate = (rpm - m_rpmSmoothed) / 0.10;

        if (!m_sample.empty()) {
            // Single-clip mode: play the recorded crackle clip once per trigger.
            if (lift && rpm > 1500.0f) {
                m_samplePos = 0.0;
            }
            m_prevThrottle = throttle;

            if (m_samplePos >= 0.0) {
                if (throttle > 0.5f && m_samplePos > 0.05 * m_sampleRate) {
                    // Throttle reopened: cut the crackle short.
                    m_samplePos = -1.0;
                }
                else if (m_samplePos < (double)m_sample.size()) {
                    signal = m_sample[(int)m_samplePos] * p.volume;
                    m_samplePos += 1.0;
                }
                else {
                    m_samplePos = -1.0;
                }
            }
        }
        else {
            if (lift && rpm > 2200.0f) {
                // Not every lift crackles: how hard the engine was working
                // (rpm and boost) sets how likely and how big the episode is.
                // Light lifts mostly stay quiet; a full-boost lift usually
                // pops.
                const float rpmNorm = std::fmin(1.0f, rpm / 8000.0f);
                const float boostNorm = std::fmin(1.0f, boostBar / 0.9f);
                const float strength =
                    0.35f * rpmNorm + 0.45f * boostNorm + 0.10f;
                const float chance =
                    std::fmin(0.80f, 0.08f + 0.72f * strength);

                if (0.5f + 0.5f * random(m_noiseState) < chance) {
                    m_episode = true;
                    m_episodeTime = 0.0;
                    m_episodeDuration = 0.45 + 0.75 * rpmNorm + 0.45 * boostNorm;
                    m_episodeDuration *=
                        0.8 + 0.4 * (0.5 + 0.5 * random(m_noiseState));
                    m_level = 0.25 + 0.35 * rpmNorm + 0.35 * boostNorm;
                    m_nextPopTime = 0.03 + 0.06 * (0.5 + 0.5 * random(m_noiseState));
                }
            }

            if (m_episode) {
                m_episodeTime += dt;
                if (m_episodeTime >= m_episodeDuration || rpm < 1200.0f) {
                    m_episode = false;
                }
                else {
                    m_nextPopTime -= dt;
                    if (m_nextPopTime <= 0.0
                        && (m_episodeTime < 0.2 || rpmRate < -30.0))
                    {
                        // Schedule a new pop - only while the engine is
                        // actually revving down (plus the initial pop). The
                        // pop level fades over the episode; pops become
                        // sparser as it plays out.
                        const float decayOverEpisode =
                            (float)(1.0 - 0.72 * m_episodeTime / m_episodeDuration);
                        const float amplitude =
                            (0.35 + 0.65 * (0.5 + 0.5 * random(m_noiseState)))
                            * (float)m_level * decayOverEpisode;

                        if (!m_pool.empty()) {

                            // Sample pool: pick a random clip (avoiding the
                            // last few used ones) and start a voice on it.
                            const int poolSize = (int)m_pool.size();
                            int index = (int)((0.5 + 0.5 * random(m_noiseState))
                                * (double)poolSize);
                            if (index >= poolSize) index = poolSize - 1;

                            for (int attempt = 0; attempt < 3; ++attempt) {
                                bool recentHit = false;
                                for (size_t i = 0; i < m_recent.size(); ++i) {
                                    if (m_recent[i] == index) {
                                        recentHit = true;
                                        break;
                                    }
                                }
                                if (!recentHit) break;
                                index = (index + 1) % poolSize;
                            }

                            m_recent.push_back(index);
                            if (m_recent.size() > 3) m_recent.erase(m_recent.begin());

                            // Find a free voice; otherwise steal the oldest.
                            int voice = 0;
                            double oldest = -1.0;
                            for (int i = 0; i < PopVoiceCount; ++i) {
                                if (m_voices[i].sampleIndex < 0) {
                                    voice = i;
                                    break;
                                }
                                if (m_voices[i].pos > oldest) {
                                    oldest = m_voices[i].pos;
                                    voice = i;
                                }
                            }

                            m_voices[voice].sampleIndex = index;
                            m_voices[voice].pos = 0.0;
                            m_voices[voice].amplitude = amplitude;
                        }
                        else {
                            m_popTime = 0.0;
                            m_popFrequency = 70.0 + 190.0 * (0.5 + 0.5 * random(m_noiseState));
                            m_popDecay = 0.008 + 0.018 * (0.5 + 0.5 * random(m_noiseState));
                            m_popAmplitude = amplitude;
                            m_popPhase = 0.0;
                        }

                        const double spacing =
                            0.06 + 0.24 * (m_episodeTime / m_episodeDuration);
                        m_nextPopTime = spacing
                            + spacing * 0.8 * (0.5 + 0.5 * random(m_noiseState));
                    }
                }
            }

            if (!m_pool.empty()) {
                // Pool mode: mix the active sample voices (pops can overlap).
                for (int i = 0; i < PopVoiceCount; ++i) {
                    PopVoice &voice = m_voices[i];
                    if (voice.sampleIndex < 0) continue;

                    const std::vector<float> &sample = m_pool[voice.sampleIndex].data;
                    if (voice.pos >= (double)sample.size()) {
                        voice.sampleIndex = -1;
                        continue;
                    }

                    signal += sample[(int)voice.pos] * voice.amplitude * p.volume;
                    voice.pos += 1.0;
                }
            }
            else if (m_popTime >= 0.0) {
                m_popTime += dt;
                const float envelope = (float)std::exp(-m_popTime / m_popDecay);
                if (envelope < 0.002f) {
                    m_popTime = -1.0;
                }
                else {
                    m_popPhase += 2.0 * 3.14159265 * m_popFrequency / m_sampleRate;
                    const float noise = random(m_noiseState);
                    m_popNoiseLowPass += 0.35f * (noise - m_popNoiseLowPass);
                    const float tone = (float)std::sin(m_popPhase);

                    signal += (float)((0.55 * tone + 1.1 * m_popNoiseLowPass)
                        * envelope * m_popAmplitude) * p.volume;
                }
            }

            m_prevThrottle = throttle;
        }
    }
    else {
        m_prevThrottle = p.throttleOpenness;
        m_episode = false;
        m_popTime = -1.0;
    }

    // Renderer hint: decaying peak of the crackle layer. The app reads this
    // to draw the exhaust flames in sync with the pops.
    {
        const float level = std::fabs(signal);
        const float previous = m_activity.load(std::memory_order_relaxed);
        m_activity.store(
            (level > previous) ? level : previous * 0.9998f,
            std::memory_order_relaxed);
    }

    // 2-step / launch-control loop sound
    if (!m_twoStepPool.empty()) {
        const bool want = p.twoStep;
        if (want && !m_twoStepPlaying) {
            m_twoStepPlaying = true;
            int index = (int)((0.5 + 0.5 * random(m_noiseState))
                * (double)m_twoStepPool.size());
            if (index >= (int)m_twoStepPool.size())
                index = (int)m_twoStepPool.size() - 1;
            m_twoStepIndex = index;
            m_twoStepPos = 0.0;
            m_twoStepFade = 0.0f;
        }

        if (m_twoStepPlaying) {
            if (want) {
                m_twoStepFade = std::fmin(1.0f, m_twoStepFade + dt / 0.02f);
            }
            else {
                m_twoStepFade -= dt / 0.05f;
                if (m_twoStepFade <= 0.0f) {
                    m_twoStepFade = 0.0f;
                    m_twoStepPlaying = false;
                }
            }

            if (m_twoStepPlaying) {
                const std::vector<float> &sample = m_twoStepPool[m_twoStepIndex];
                if (m_twoStepPos >= (double)sample.size()) m_twoStepPos = 0.0;
                signal += sample[(int)m_twoStepPos] * m_twoStepFade
                    * p.twoStepVolume;
                m_twoStepPos += 1.0;
            }
        }
    }

    return signal;
}

float ExhaustPops::getActivity() const {
    return m_activity.load(std::memory_order_relaxed);
}

