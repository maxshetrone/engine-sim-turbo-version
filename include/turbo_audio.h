#ifndef ATG_ENGINE_SIM_TURBO_AUDIO_H
#define ATG_ENGINE_SIM_TURBO_AUDIO_H

#include <cstdint>
#include <vector>

class TurboAudioSynthesizer {
    public:
        static constexpr int MaxChannels = 8;

        static constexpr int SampleSlotSurge = 0;
        static constexpr int SampleSlotBlowOff = 1;
        static constexpr int SampleSlotCount = 2;

        struct ChannelParameters {
            bool active = false;
            float spool = 0.0f;             // 0..1
            float shaftSpeed = 0.0f;        // rad/s
            float throttleOpenness = 0.0f;  // 0..1
            float bladeCount = 9.0f;
            float superchargerType = 0.0f; // > 0 = belt-driven supercharger

            float whistleVolume = 0.25f;
            float surgeVolume = 0.45f;
            float whooshVolume = 0.35f;
            float rushVolume = 0.35f;
            float bearingVolume = 0.08f;
            float bladePassVolume = 0.12f;
            float wastegateVolume = 0.15f;
            float blowOffVolume = 0.30f;

            // 1 = a blow-off valve is fitted (blow_off_valve > 0 on the
            // turbocharger): lifting off at boost blows off ("psshh") and the
            // compressor does not surge. 0 = no valve: the lift-off gives the
            // surge flutter ("stutututu") instead (v1.8.0).
            float blowOffAvailable = 1.0f;

            float audioVolume = 1.0f;    // scales everything this channel emits
            float spoolVolume = 1.0f;    // scales the continuous spool layers
            float flutterVolume = 1.0f;  // scales the surge/flutter layer

            float whistleMinFrequency = 250.0f;
            float whistleMaxFrequency = 1500.0f;
            float whistlePitchScale = 1.0f;
            float surgeFrequency = 15.0f;
            float surgeDecayTime = 0.45f;
            float surgeMinSpeed = 0.75f;    // surge sample speed at full spool

            float wastegateExternal = 0.0f; // 1 = screamer pipe (loud, sharp)
            float surgeThreshold = 0.20f;   // minimum spool for the surge flutter
            float surgeStrength = 1.0f;     // scales the surge/flutter layer
        };

    public:
        TurboAudioSynthesizer();
        ~TurboAudioSynthesizer();

        void initialize(double sampleRate);
        void reset();

        // Thread-safety: setChannelParameters() may be called from the physics
        // thread, snapshot() from the audio rendering thread.
        void setChannelParameters(int index, const ChannelParameters &params);
        void snapshot();

        // Attach a sound sample (mono, already at the synthesizer's sample
        // rate) that replaces the generated sound for the given slot.
        // Must be called before the audio rendering thread starts.
        void setSample(int channel, int slot, const int16_t *data, int sampleCount);

        // Global pitch multiplier for the pitched layers (the whistle and the
        // blade-pass tone; v1.8.0 live turbo pitch control). 1.0 = as scripted.
        void setPitchScale(float scale);

        // Generates the next mono sample of all turbo layers
        float fast_f();

    protected:
        struct ChannelState {
            double whistlePhase = 0.0;
            double bladePassPhase = 0.0;
            float smoothedWhistleFrequency = 0.0f;
            float whooshLowPass = 0.0f;
            float rushLowPass = 0.0f;
            float whooshEnvelope = 0.0f;
            float surgeEnvelope = 0.0f;
            double surgePhase = 0.0;        // 0..1 through one surge pulse
            float surgeBand = 0.0f;         // state-variable band-pass filter state
            float surgeLow = 0.0f;
            float surgePulseGain = 1.0f;    // pulse-to-pulse amplitude jitter
            double surgePlayPosition = -1.0; // >= 0 while the surge sample plays
            float surgePlayRate = 1.0f;      // playback speed of the surge sample
            float surgeFade = 1.0f;           // fade-out gain when stopping early
            bool surgeEpisode = false;
            int blowOffPlayPosition = -1;   // >= 0 while the blow-off sample plays
            float blowOffEnvelope = 0.0f;
            float wastegateEnvelope = 0.0f;
            float previousThrottle = 0.0f;
            float previousSpool = 0.0f;
            unsigned int noiseState = 0x9E3779B9u;
        };

    protected:
        static float random(unsigned int &state);

        ChannelParameters m_pending[MaxChannels];
        ChannelParameters m_active[MaxChannels];
        ChannelState m_state[MaxChannels];
        std::vector<float> m_samples[SampleSlotCount][MaxChannels];

        double m_sampleRate;
        float m_pendingPitchScale = 1.0f;
        float m_activePitchScale = 1.0f;
};

#endif /* ATG_ENGINE_SIM_TURBO_AUDIO_H */
