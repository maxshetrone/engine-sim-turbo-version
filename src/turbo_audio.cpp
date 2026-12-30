#include "../include/turbo_audio.h"

#include <cmath>

TurboAudioSynthesizer::TurboAudioSynthesizer() {
    m_sampleRate = 44100.0;
    reset();
}

TurboAudioSynthesizer::~TurboAudioSynthesizer() {
    /* void */
}

void TurboAudioSynthesizer::initialize(double sampleRate) {
    m_sampleRate = sampleRate;
    reset();
}

void TurboAudioSynthesizer::reset() {
    for (int i = 0; i < MaxChannels; ++i) {
        m_pending[i] = ChannelParameters{};
        m_active[i] = ChannelParameters{};
        m_state[i] = ChannelState{};
        m_state[i].noiseState = 0x9E3779B9u * (unsigned int)(i + 1);

        for (int s = 0; s < SampleSlotCount; ++s) {
            m_samples[s][i].clear();
        }
    }
}

void TurboAudioSynthesizer::setSample(
    int channel, int slot, const int16_t *data, int sampleCount)
{
    if (channel < 0 || channel >= MaxChannels) return;
    if (slot < 0 || slot >= SampleSlotCount) return;

    std::vector<float> &sample = m_samples[slot][channel];
    if (data == nullptr || sampleCount <= 0) {
        sample.clear();
        return;
    }

    sample.resize(sampleCount);
    for (int i = 0; i < sampleCount; ++i) {
        sample[i] = (float)data[i] / 32768.0f;
    }
}

void TurboAudioSynthesizer::setChannelParameters(int index, const ChannelParameters &params) {
    if (index < 0 || index >= MaxChannels) return;

    m_pending[index] = params;
}

void TurboAudioSynthesizer::snapshot() {
    for (int i = 0; i < MaxChannels; ++i) {
        m_active[i] = m_pending[i];
    }
    m_activePitchScale = m_pendingPitchScale;
}

void TurboAudioSynthesizer::setPitchScale(float scale) {
    m_pendingPitchScale = (scale > 0.0f) ? scale : 0.0f;
}

float TurboAudioSynthesizer::random(unsigned int &state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return (float)((state & 0xFFFFFFu) / 8388608.0 - 1.0);
}

float TurboAudioSynthesizer::fast_f() {
    float signal = 0.0f;
    const float dt = (float)(1.0 / m_sampleRate);

    for (int c = 0; c < MaxChannels; ++c) {
        const ChannelParameters &p = m_active[c];
        ChannelState &s = m_state[c];

        if (!p.active) {
            s.whooshEnvelope = 0.0f;
            s.surgeEnvelope = 0.0f;
            s.blowOffEnvelope = 0.0f;
            s.wastegateEnvelope = 0.0f;
            s.surgePlayPosition = -1.0;
            s.surgeFade = 1.0f;
            s.surgeEpisode = false;
            s.blowOffPlayPosition = -1;
            s.previousThrottle = p.throttleOpenness;
            s.previousSpool = 0.0f;
            continue;
        }

        const float spool = std::fmin(1.0f, std::fmax(0.0f, p.spool));
        const float throttle = std::fmin(1.0f, std::fmax(0.0f, p.throttleOpenness));
        const float noise = random(s.noiseState);

        // Accumulates the output of this channel; scaled by the channel's
        // master audioVolume at the end.
        float channelSignal = 0.0f;

        // Envelopes that follow the spool state
        const float whooshTarget = spool * spool;
        s.whooshEnvelope += (whooshTarget - s.whooshEnvelope) * (dt / (0.06f + dt));

        // Shaft speed, normalized to the default max shaft speed. For
        // superchargers the whine follows this directly: the blower is belt
        // driven, so pitch rises with engine rpm from idle on - no boost
        // threshold and no spool sweep.
        const float shaftNorm =
            std::fmin(1.2f, std::fmax(0.0f, p.shaftSpeed / 16755.0f));
        const bool isSupercharger = (p.superchargerType > 0.0f);

        // --- Whistle ---
        const float whistleDrive = isSupercharger
            ? std::fmin(1.0f, shaftNorm)
            : spool;
        float whistleFrequency =
            (p.whistleMinFrequency
             + (p.whistleMaxFrequency - p.whistleMinFrequency) * std::pow(whistleDrive, 0.85f))
            * p.whistlePitchScale * m_activePitchScale;
        whistleFrequency = std::fmin(0.45f * (float)m_sampleRate, std::fmax(30.0f, whistleFrequency));
        s.smoothedWhistleFrequency +=
            (whistleFrequency - s.smoothedWhistleFrequency) * 0.0015f;

        s.whistlePhase += 2.0 * 3.14159265359 * s.smoothedWhistleFrequency / m_sampleRate;
        if (s.whistlePhase > 6.28318530718) s.whistlePhase -= 6.28318530718;

        const float whistleWave = (float)(
            std::sin(s.whistlePhase)
            + 0.35 * std::sin(2.0 * s.whistlePhase)
            + 0.12 * std::sin(3.0 * s.whistlePhase));
        const float whistleShape = isSupercharger
            ? std::pow(whistleDrive, 1.5f) * (0.35f + 0.65f * throttle)
            : spool * spool;
        const float whistleAmplitude =
            p.whistleVolume * p.spoolVolume * whistleShape * 800000.0f;
        channelSignal += whistleWave * whistleAmplitude;

        // --- Compressor whoosh (low-passed noise) ---
        s.whooshLowPass += 0.10f * (noise - s.whooshLowPass);
        channelSignal += s.whooshLowPass * p.whooshVolume * p.spoolVolume
            * s.whooshEnvelope * 400000.0f;

        // --- Turbine rush (brighter noise) ---
        s.rushLowPass += 0.45f * (noise - s.rushLowPass);
        channelSignal += s.rushLowPass * p.rushVolume * p.spoolVolume
            * s.whooshEnvelope * 250000.0f;

        // --- Bearing noise (high-frequency hiss, follows the shaft speed) ---
        const float hiss = noise - s.rushLowPass;
        channelSignal += hiss * p.bearingVolume * p.spoolVolume
            * shaftNorm * 120000.0f;

        // --- Blade-pass tone (shaft speed folded into the audible range) ---
        // Kept low on purpose: 12 blades at the 160k rpm shaft cap land at
        // ~1.6 kHz (the old 0.125 factor put the tone at 4 kHz - shrill).
        const float bladeFrequency =
            (p.shaftSpeed / 6.28318530718f) * p.bladeCount * 0.05f
            * m_activePitchScale;
        if (bladeFrequency > 20.0f) {
            s.bladePassPhase += 2.0 * 3.14159265359 * bladeFrequency / m_sampleRate;
            if (s.bladePassPhase > 6.28318530718) s.bladePassPhase -= 6.28318530718;
            channelSignal += (float)std::sin(s.bladePassPhase)
                * p.bladePassVolume * p.spoolVolume * spool * 250000.0f;
        }

        // --- Surge flutter: throttle shut at boost ("stutututu") ---
        {
            const float surgeThreshold =
                std::fmin(0.95f, std::fmax(0.0f, p.surgeThreshold));
            const float surgeStrength =
                std::fmax(0.0f, p.surgeStrength);
            // A blow-off valve vents the charge on lift-off, so a car with one
            // does not compressor-surge - the flutter is only for BOV-less
            // turbos (v1.8.0).
            const bool surgeCondition = (throttle < 0.12f && spool > surgeThreshold)
                && p.blowOffAvailable < 0.5f;
            const std::vector<float> &surgeSample = m_samples[SampleSlotSurge][c];

            if (!surgeSample.empty()) {
                // Pre-recorded flutter sample: one shot per surge episode.
                // Playback stops (with a short fade) when the throttle is
                // reopened or when the boost has decayed below the surge
                // threshold - the flutter has nothing left to stutter then.
                // A higher spool at the moment of the surge slows playback
                // down (longer and a little deeper flutter), down to
                // surge_sound_min_speed.
                if (surgeCondition && !s.surgeEpisode) {
                    const float minSpeed =
                        std::fmin(1.25f, std::fmax(0.5f, p.surgeMinSpeed));
                    s.surgePlayRate = 1.0f + (minSpeed - 1.0f) * spool;
                    s.surgePlayPosition = 0.0;
                    s.surgeFade = 1.0f;
                }
                s.surgeEpisode = surgeCondition;

                const double sampleCount = (double)surgeSample.size();
                if (s.surgePlayPosition >= 0.0) {
                    const bool stopRequested =
                        !surgeCondition && (throttle > 0.30f || spool < surgeThreshold);
                    if (stopRequested) {
                        s.surgeFade -= dt / 0.03f;
                        if (s.surgeFade <= 0.0f) {
                            s.surgeFade = 0.0f;
                            s.surgePlayPosition = -1.0;
                        }
                    }

                    if (s.surgePlayPosition >= 0.0 && s.surgePlayPosition < sampleCount) {
                        const int i0 = (int)s.surgePlayPosition;
                        const int i1 = (i0 + 1 < (int)sampleCount) ? i0 + 1 : i0;
                        const float f = (float)(s.surgePlayPosition - i0);

                        const float sample =
                            surgeSample[i0] * (1.0f - f) + surgeSample[i1] * f;

                        channelSignal += sample * p.surgeVolume * p.flutterVolume
                            * surgeStrength * s.surgeFade * 700000.0f;

                        s.surgePlayPosition += (double)s.surgePlayRate;
                        if (s.surgePlayPosition >= sampleCount) {
                            s.surgePlayPosition = -1.0;
                        }
                    }
                    else if (s.surgePlayPosition >= sampleCount) {
                        s.surgePlayPosition = -1.0;
                    }
                }
            }
            else {
                // Generated fallback: each pulse is a short noise burst that
                // sweeps down through a resonant band-pass filter.
                float surgeTarget = 0.0f;
                if (surgeCondition) {
                    surgeTarget = spool;
                }

                const float surgeTau = (surgeTarget > s.surgeEnvelope)
                    ? 0.02f
                    : std::fmax(0.02f, p.surgeDecayTime);
                s.surgeEnvelope += (surgeTarget - s.surgeEnvelope) * (dt / (surgeTau + dt));

                const double phase = s.surgePhase; // 0..1 through the pulse cycle
                s.surgePhase += (double)p.surgeFrequency * dt;
                if (s.surgePhase >= 1.0) {
                    s.surgePhase -= 1.0;

                    // Consecutive pulses are not perfectly uniform
                    s.surgePulseGain = 0.75f + 0.25f * random(s.noiseState);
                }

                if (s.surgeEnvelope > 1.0e-4f) {
                    const float x = (float)phase;

                    // Sharp attack, exponential decay across the pulse cycle
                    const float pulseEnvelope = (x < 0.06f)
                        ? (x / 0.06f)
                        : std::exp(-(x - 0.06f) * 4.8f);

                    // Resonant band-pass cutoff sweeps down during the pulse
                    const float cutoff = 480.0f + 1450.0f * std::exp(-x * 4.0f);
                    const float f = 2.0f * std::sin(3.14159265f * cutoff / (float)m_sampleRate);
                    s.surgeLow += f * s.surgeBand;
                    const float high = noise - s.surgeLow - 0.55f * s.surgeBand;
                    s.surgeBand += f * high;

                    channelSignal += s.surgeBand * pulseEnvelope * s.surgePulseGain
                        * s.surgeEnvelope * p.surgeVolume * p.flutterVolume
                        * surgeStrength * 1050000.0f;
                }
            }
        }

        // --- Blow-off: single "psshh" when the throttle snaps shut at boost ---
        // Only when a blow-off valve is fitted (blow_off_valve > 0); a turbo
        // without one surges instead (v1.8.0).
        {
            const bool blowOffEdge = (p.blowOffAvailable > 0.5f)
                && (s.previousThrottle > 0.35f && throttle < 0.15f && spool > 0.30f);
            const std::vector<float> &blowOffSample = m_samples[SampleSlotBlowOff][c];

            if (!blowOffSample.empty()) {
                if (blowOffEdge) {
                    s.blowOffPlayPosition = 0;
                }

                if (s.blowOffPlayPosition >= 0) {
                    if (s.blowOffPlayPosition < (int)blowOffSample.size()) {
                        channelSignal += blowOffSample[s.blowOffPlayPosition++]
                            * p.blowOffVolume * 700000.0f;

                        if (s.blowOffPlayPosition >= (int)blowOffSample.size()) {
                            s.blowOffPlayPosition = -1;
                        }
                    }
                    else {
                        s.blowOffPlayPosition = -1;
                    }
                }
            }
            else {
                if (blowOffEdge) {
                    s.blowOffEnvelope = 1.0f;
                }

                s.blowOffEnvelope *= std::exp(-dt / 0.25f);
                channelSignal += hiss * p.blowOffVolume * s.blowOffEnvelope * 400000.0f;
            }
        }

        // --- Wastegate bleed at full boost ---
        // Internal gate: a soft muffled hiss at full boost. External gate
        // (screamer pipe): starts earlier, much louder and bright (hiss).
        {
            const bool externalGate = (p.wastegateExternal > 0.5f);
            const float wastegateTarget = std::pow(spool, externalGate ? 4.0f : 8.0f);
            s.wastegateEnvelope += (wastegateTarget - s.wastegateEnvelope) * (dt / (0.03f + dt));
            if (externalGate) {
                channelSignal += hiss * p.wastegateVolume * 6.0f
                    * s.wastegateEnvelope * 100000.0f;
            }
            else {
                channelSignal += noise * p.wastegateVolume * s.wastegateEnvelope * 100000.0f;
            }
        }

        s.previousThrottle = throttle;
        s.previousSpool = spool;

        signal += channelSignal * p.audioVolume;
    }

    return signal;
}
