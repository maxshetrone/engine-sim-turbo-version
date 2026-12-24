#ifndef ATG_ENGINE_SIM_EXHAUST_POPS_H
#define ATG_ENGINE_SIM_EXHAUST_POPS_H

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

// Exhaust pops & burbles: when the throttle snaps shut at speed (especially
// while making boost), a short episode of crackles plays out, becoming
// sparser as it dies away. The crackles are generated procedurally, or a
// custom recorded sample (pops_sound) can be used instead: it is played
// once per throttle-lift trigger.
class ExhaustPops {
    public:
        struct Parameters {
            float rpm = 0.0f;               // engine speed
            float throttleOpenness = 0.0f;  // 0..1
            float boost = 0.0f;             // Pa above ambient
            float volume = 1.0f;            // 0 disables
            float twoStepVolume = 1.0f;     // volume of the 2-step loop
            bool twoStep = false;           // 2-step limiter is bouncing
        };

        ExhaustPops();
        ~ExhaustPops();

        void initialize(double sampleRate);
        void reset();

        // Called from the simulation thread.
        void setParameters(const Parameters &params);

        // Called from the audio thread before rendering.
        void snapshot();

        // Attach a custom pops sample (mono, at the synthesizer's sample
        // rate). While a sample is set it replaces the procedural pops.
        void setSample(const int16_t *data, int sampleCount);

        // A pool of short one-shot pops (e.g. a backfire mod's one-shots).
        // While the pool is non-empty, every scheduled pop plays a random
        // clip from the pool (avoiding recent repeats) at an intensity-
        // scaled volume; up to a few pops can overlap.
        void clearPool();
        void addPoolSample(
            const int16_t *data, int sampleCount, const std::string &name = "");

        // Engine-adaptive selection: keeps the 4 clips in the pool whose
        // character (duration / brightness / loudness) matches this engine -
        // a high-revving engine gets shorter, brighter pops; big bores, long
        // strokes and more cylinders get longer, deeper ones.
        void selectPoolForEngine(
            double redlineRpm,
            double boreMeters,
            double strokeMeters,
            int cylinderCount);

        // 2-step / launch-control loop: while Parameters::twoStep is set a
        // random clip from this pool loops (with a short fade in/out).
        void clearTwoStepPool();
        void addTwoStepSample(const int16_t *data, int sampleCount);

        // Next mono sample of the pops/burbles layer.
        float fast_f();

        // Current loudness of the crackle layer (decaying peak, 0..1-ish).
        // Updated while audio is rendered; the app reads it to draw exhaust
        // flames that flicker along with the pops.
        float getActivity() const;

    protected:
        static float random(unsigned int &state);

        Parameters m_pending;
        Parameters m_active;

        std::vector<float> m_sample;
        double m_samplePos; // < 0 = not playing

        struct PoolClip {
            std::vector<float> data;
            float duration;
            float rms;
            float zcr; // zero-crossing rate (brightness proxy), per second
            std::string name;
        };
        std::vector<PoolClip> m_pool;
        std::vector<int> m_recent;

        struct PopVoice {
            int sampleIndex;
            double pos;
            float amplitude;
        };
        static constexpr int PopVoiceCount = 4;
        PopVoice m_voices[PopVoiceCount];

        std::vector<std::vector<float>> m_twoStepPool;
        int m_twoStepIndex;
        double m_twoStepPos;
        float m_twoStepFade;
        bool m_twoStepPlaying;

        double m_sampleRate;
        double m_prevThrottle;
        double m_rpmSmoothed; // smoothed rpm, used to measure rev-down rate
        bool m_armed; // throttle was open: a drop below closed fires a pop

        bool m_episode;
        double m_episodeTime;
        double m_episodeDuration;
        double m_level;
        double m_nextPopTime;

        double m_popTime;        // < 0 = no pop playing
        double m_popFrequency;
        double m_popDecay;
        double m_popAmplitude;
        double m_popPhase;
        float m_popNoiseLowPass;

        unsigned int m_noiseState;

        std::atomic<float> m_activity;
};

#endif /* ATG_ENGINE_SIM_EXHAUST_POPS_H */
