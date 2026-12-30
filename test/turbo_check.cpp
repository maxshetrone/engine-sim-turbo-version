#include "../scripting/include/compiler.h"
#include "../include/engine.h"
#include "../include/simulator.h"
#include "../include/piston_engine_simulator.h"
#include "../include/turbocharger.h"
#include "../include/turbo_audio.h"
#include "../include/exhaust_pops.h"
#include "../include/exhaust_system.h"
#include "../include/impulse_response.h"
#include "../include/delta.h"

#include <cmath>
#include <cstdio>
#include <vector>

// Verification harness: loads ../assets/main.mr, runs the engine with the
// starter + WOT, prints rpm/boost every 2 seconds and measures the audio
// output (an 8 second window is also written to turbo_audio_test.wav).
static void writeWav(const char *name, const std::vector<int16_t> &samples) {
    FILE *f = fopen(name, "wb");
    if (f == nullptr) return;

    const unsigned int dataSize = (unsigned int)(samples.size() * sizeof(int16_t));
    const unsigned int chunkSize = 36 + dataSize;

    fwrite("RIFF", 1, 4, f);
    fwrite(&chunkSize, 4, 1, f);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    const unsigned int fmtSize = 16;
    fwrite(&fmtSize, 4, 1, f);
    const unsigned short format = 1;
    fwrite(&format, 2, 1, f);
    const unsigned short channels = 1;
    fwrite(&channels, 2, 1, f);
    const unsigned int sampleRate = 44100;
    fwrite(&sampleRate, 4, 1, f);
    const unsigned int byteRate = 44100 * 2;
    fwrite(&byteRate, 4, 1, f);
    const unsigned short blockAlign = 2;
    fwrite(&blockAlign, 2, 1, f);
    const unsigned short bitsPerSample = 16;
    fwrite(&bitsPerSample, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&dataSize, 4, 1, f);
    if (!samples.empty()) {
        fwrite(samples.data(), sizeof(int16_t), samples.size(), f);
    }
    fclose(f);
    printf("wrote %s\n", name);
}

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);

    // Optional argument: a different engine script to load instead of
    // ../assets/main.mr (used to smoke-test the demo engines).
    const char *enginePath = (argc > 1) ? argv[1] : "../assets/main.mr";

    es_script::Compiler compiler;
    compiler.initialize();
    const bool compiled = compiler.compile(enginePath);
    if (!compiled) { printf("COMPILE FAILED\n"); return 1; }

    const es_script::Compiler::Output output = compiler.execute();
    Engine *engine = output.engine;
    if (engine == nullptr) { printf("NO ENGINE\n"); return 1; }

    printf("engine: %s\n", engine->getName().c_str());

    const int turboCount = engine->getTurbochargerCount();
    printf("turbochargers: %d\n", turboCount);
    for (int i = 0; i < turboCount; ++i) {
        Turbocharger *t = engine->getTurbocharger(i);
        printf("  turbo[%d]: %s (max_boost %.2f bar)\n", i,
            (t != nullptr && t->isEnabled()) ? "enabled" : "disabled",
            (t != nullptr ? t->getParameters().maxBoost : 0.0) / 100000.0);
    }

    Simulator *sim = engine->createSimulator(output.vehicle, output.transmission);
    sim->setSimulationFrequency(engine->getSimulationFrequency());

    // Initialize the exhaust impulse responses (same as the app does)
    for (int i = 0; i < engine->getExhaustSystemCount(); ++i) {
        ImpulseResponse *response = engine->getExhaustSystem(i)->getImpulseResponse();

        ysWindowsAudioWaveFile waveFile;
        waveFile.OpenFile(response->getFilename().c_str());
        waveFile.InitializeInternalBuffer(waveFile.GetSampleCount());
        waveFile.FillBuffer(0);
        waveFile.CloseFile();

        sim->synthesizer().initializeImpulseResponse(
            reinterpret_cast<const int16_t *>(waveFile.GetBuffer()),
            waveFile.GetSampleCount(),
            response->getVolume(),
            i);

        waveFile.DestroyInternalBuffer();
    }

    engine->getIgnitionModule()->m_enabled = true;
    sim->m_starterMotor.m_enabled = true;
    engine->setSpeedControl(1.0); // wide open throttle
    sim->startAudioRenderingThread();

    const double dt = 1.0 / 60.0;
    std::vector<int16_t> captured;
    int16_t audioBuffer[1024];

    for (int frame = 0; frame < 60 * 20; ++frame) {
        sim->startFrame(dt);
        while (sim->simulateStep()) { }
        sim->endFrame();

        const int read = sim->readAudioOutput(735, audioBuffer);
        if (frame >= 60 * 12) {
            for (int i = 0; i < read; ++i) captured.push_back(audioBuffer[i]);
        }

        if (frame % 120 == 0) {
            double totalBoost = 0.0;
            for (int i = 0; i < turboCount; ++i) {
                Turbocharger *t = engine->getTurbocharger(i);
                if (t != nullptr) totalBoost += t->getBoost();
            }

            printf("t=%5.1fs rpm=%7.1f manifold=%7.2f kPa  boostSum=%6.3f bar  torque=%5.1f Nm  power=%4.0f hp  bo=%d ko=%d\n",
                frame * dt,
                engine->getRpm(),
                engine->getManifoldPressure() / 1000.0,
                totalBoost / 100000.0,
                sim->getFilteredDynoTorque(),
                sim->getDynoPower() / 745.7,
                engine->isOverboostCut() ? 1 : 0,
                engine->isKnocking() ? 1 : 0);
        }
    }

    double sumSq = 0.0;
    for (size_t i = 0; i < captured.size(); ++i) {
        sumSq += (double)captured[i] * (double)captured[i];
    }
    const double rms = captured.empty() ? 0.0 : std::sqrt(sumSq / captured.size());
    printf("audio: samples=%d rms=%.1f\n", (int)captured.size(), rms);

    writeWav("turbo_audio_test.wav", captured);

    // Surge test: snap the throttle shut at full boost and capture the
    // resulting compressor surge flutter ("stutututu").
    printf("closing throttle for surge test...\n");
    engine->setSpeedControl(0.0);
    captured.clear();

    for (int frame = 0; frame < 60 * 8; ++frame) {
        sim->startFrame(dt);
        while (sim->simulateStep()) { }
        sim->endFrame();

        const int read = sim->readAudioOutput(735, audioBuffer);
        for (int i = 0; i < read; ++i) captured.push_back(audioBuffer[i]);
    }

    double surgeSq = 0.0;
    for (size_t i = 0; i < captured.size(); ++i) {
        surgeSq += (double)captured[i] * (double)captured[i];
    }
    const double surgeRms = captured.empty() ? 0.0 : std::sqrt(surgeSq / captured.size());
    printf("surge audio: samples=%d rms=%.1f\n", (int)captured.size(), surgeRms);

    writeWav("turbo_surge_test.wav", captured);

    // Mini dyno sweep: hold the engine at several speeds at WOT and print the
    // steady-state torque/power (uses the same dynamometer as the app's
    // [D]/[H] dyno controls).
    sim->m_dyno.m_enabled = true;
    sim->m_dyno.m_hold = true;
    engine->setSpeedControl(1.0);

    const double sweepSpeeds[] = { 6000.0, 8000.0, 10000.0, 12000.0, 14000.0 };
    for (double sweepRpm : sweepSpeeds) {
        sim->m_dyno.m_rotationSpeed = units::rpm(sweepRpm);
        for (int frame = 0; frame < 90; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();
        }

        double torqueSum = 0.0;
        for (int frame = 0; frame < 60; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();
            torqueSum += sim->getFilteredDynoTorque();
        }
        const double avgTorque = torqueSum / 60.0;

        double boostSum = 0.0;
        for (int i = 0; i < turboCount; ++i) {
            Turbocharger *t = engine->getTurbocharger(i);
            if (t != nullptr) boostSum += t->getBoost();
        }

        printf("dyno %5.0f rpm: torque %6.1f Nm  power %5.1f hp  boost %.2f bar\n",
            sweepRpm, avgTorque,
            avgTorque * units::rpm(sweepRpm) / 745.7,
            boostSum / 100000.0);
        for (int i = 0; i < turboCount; ++i) {
            Turbocharger *t = engine->getTurbocharger(i);
            if (t == nullptr || !t->isEnabled()) continue;
            printf("   turbo[%d]: flow %.2f  effScale %.2f  surging %d  soak %.2f\n",
                i, t->getCompressorFlow(), t->getCompressorEfficiencyScale(),
                t->isSurging() ? 1 : 0, t->getIntercoolerSoak());
        }
    }

    sim->m_dyno.m_enabled = false;
    sim->m_dyno.m_hold = false;

    sim->endAudioRenderingThread();

    // Standalone surge layer check: spooled turbo, throttle closed
    {
        TurboAudioSynthesizer synth;
        synth.initialize(44100.0);

        TurboAudioSynthesizer::ChannelParameters cp;
        cp.active = true;
        cp.spool = 1.0f;
        cp.throttleOpenness = 0.0f;
        cp.surgeFrequency = 15.0f;
        synth.setChannelParameters(0, cp);
        synth.snapshot();

        std::vector<float> floats(44100 * 3);
        float peak = 0.0f;
        for (size_t i = 0; i < floats.size(); ++i) {
            floats[i] = synth.fast_f();
            peak = std::fmax(peak, std::fabs(floats[i]));
        }

        std::vector<int16_t> surgeOnly(floats.size());
        const float scale = (peak > 0.0f) ? 24000.0f / peak : 0.0f;
        for (size_t i = 0; i < floats.size(); ++i) {
            surgeOnly[i] = (int16_t)std::lround(floats[i] * scale);
        }

        printf("surge-only layer: peak=%.1f\n", peak);
        writeWav("turbo_surge_only.wav", surgeOnly);
    }

    // Standalone surge-sample stretch check: a 300 Hz tone sample played at
    // full spool with surge_sound_min_speed = 0.75 should come out as a
    // 225 Hz tone lasting 1/0.75 = 1.333x longer than the source.
    {
        TurboAudioSynthesizer synth;
        synth.initialize(44100.0);

        const int sampleCount = 8820; // 0.2 s
        std::vector<int16_t> sampleData(sampleCount);
        for (int i = 0; i < sampleCount; ++i) {
            sampleData[i] = (int16_t)std::lround(
                8000.0 * std::sin(2.0 * 3.14159265 * 300.0 * i / 44100.0));
        }
        synth.setSample(0, TurboAudioSynthesizer::SampleSlotSurge,
            sampleData.data(), sampleCount);

        TurboAudioSynthesizer::ChannelParameters cp;
        cp.active = true;
        cp.spool = 1.0f;
        cp.throttleOpenness = 0.0f;
        cp.surgeMinSpeed = 0.75f;
        cp.whistleVolume = 0.0f;
        cp.whooshVolume = 0.0f;
        cp.rushVolume = 0.0f;
        cp.bearingVolume = 0.0f;
        cp.bladePassVolume = 0.0f;
        cp.wastegateVolume = 0.0f;
        cp.blowOffVolume = 0.0f;
        synth.setChannelParameters(0, cp);
        synth.snapshot();

        std::vector<int16_t> stretchOut(44100, 0);
        for (size_t i = 0; i < stretchOut.size(); ++i) {
            stretchOut[i] = (int16_t)std::lround(synth.fast_f() * 0.30f);
        }
        writeWav("turbo_stretch_only.wav", stretchOut);
    }

    // Volume scaling check: spool_volume scales the whistle (a spool layer)
    // and audio_volume scales the whole turbo signal.
    {
        auto whistlePeak = [](float spoolVol, float audioVol) {
            TurboAudioSynthesizer synth;
            synth.initialize(44100.0);

            TurboAudioSynthesizer::ChannelParameters cp;
            cp.active = true;
            cp.spool = 1.0f;
            cp.throttleOpenness = 1.0f;
            cp.spoolVolume = spoolVol;
            cp.audioVolume = audioVol;
            cp.whooshVolume = 0.0f;
            cp.rushVolume = 0.0f;
            cp.bearingVolume = 0.0f;
            cp.bladePassVolume = 0.0f;
            cp.wastegateVolume = 0.0f;
            cp.blowOffVolume = 0.0f;
            cp.surgeVolume = 0.0f;
            synth.setChannelParameters(0, cp);
            synth.snapshot();

            float peak = 0.0f;
            for (int i = 0; i < 44100; ++i) {
                peak = std::fmax(peak, std::fabs(synth.fast_f()));
            }
            return peak;
        };

        const float base = whistlePeak(1.0f, 1.0f);
        const float spool2 = whistlePeak(2.0f, 1.0f);
        const float masterHalf = whistlePeak(1.0f, 0.5f);
        printf("volume check: base=%.0f 2x spool=%.0f (x%.2f) 0.5x master=%.0f (x%.2f)\n",
            base, spool2, spool2 / base, masterHalf, masterHalf / base);

        // Full default mix at full spool (all layers, default volumes): the
        // reference level the post-leveler turbo mix scale is calibrated to.
        {
            TurboAudioSynthesizer mixSynth;
            mixSynth.initialize(44100.0);
            TurboAudioSynthesizer::ChannelParameters cm;
            cm.active = true;
            cm.spool = 1.0f;
            cm.throttleOpenness = 1.0f;
            cm.shaftSpeed = 16755.0f;
            mixSynth.setChannelParameters(0, cm);
            mixSynth.snapshot();

            double acc = 0.0;
            float pk = 0.0f;
            for (int i = 0; i < 44100; ++i) {
                const float v = mixSynth.fast_f();
                acc += (double)v * v;
                pk = std::fmax(pk, std::fabs(v));
            }
            printf("turbo default mix @spool=1: rms=%.0f peak=%.0f\n",
                std::sqrt(acc / 44100.0), pk);
        }
    }

    // Pitch check: the turbo / blower whistle and the blade-pass tone must
    // sit low in the audible band. Measured as upward zero crossings over a
    // one second window once the smoothed pitch has settled (the whistle
    // waveform has no extra crossings from its harmonics).
    {
        auto measurePitch = [](TurboAudioSynthesizer::ChannelParameters cp,
                               float pitchScale) {
            TurboAudioSynthesizer synth;
            synth.initialize(44100.0);
            synth.setChannelParameters(0, cp);
            synth.setPitchScale(pitchScale);
            synth.snapshot();

            for (int i = 0; i < 4410; ++i) synth.fast_f(); // let the pitch settle

            int crossings = 0;
            float previous = synth.fast_f();
            for (int i = 0; i < 44100; ++i) { // 1 s window -> Hz
                const float v = synth.fast_f();
                if (previous < 0.0f && v >= 0.0f) ++crossings;
                previous = v;
            }
            return crossings;
        };

        auto soloLayers = [](TurboAudioSynthesizer::ChannelParameters &cp) {
            cp.active = true;
            cp.throttleOpenness = 1.0f;
            cp.whooshVolume = 0.0f;
            cp.rushVolume = 0.0f;
            cp.bearingVolume = 0.0f;
            cp.bladePassVolume = 0.0f;
            cp.wastegateVolume = 0.0f;
            cp.blowOffVolume = 0.0f;
            cp.surgeVolume = 0.0f;
        };

        TurboAudioSynthesizer::ChannelParameters turbo;
        soloLayers(turbo);
        turbo.spool = 1.0f;

        TurboAudioSynthesizer::ChannelParameters half = turbo;
        half.spool = 0.5f;

        TurboAudioSynthesizer::ChannelParameters blower = turbo;
        blower.superchargerType = 1.0f;
        blower.shaftSpeed = 16755.0f; // blower at full boost rpm

        TurboAudioSynthesizer::ChannelParameters blade = turbo;
        blade.whistleVolume = 0.0f;
        blade.bladePassVolume = 0.12f;
        blade.bladeCount = 12.0f;
        blade.shaftSpeed = 16755.0f;

        printf("pitch check: turbo@spool1=%d Hz turbo@spool0.5=%d Hz "
            "blower@full=%d Hz blade-pass@full=%d Hz "
            "(expect ~1500 / ~944 / ~1500 / ~1600; old 3600 / ~2190 / 3600 / 4000)\n",
            measurePitch(turbo, 1.0f), measurePitch(half, 1.0f),
            measurePitch(blower, 1.0f), measurePitch(blade, 1.0f));

        // v1.8.0 live turbo pitch control: the pitch scale multiplies the
        // whistle and the blade-pass frequencies.
        printf("pitch scale check: turbo@spool1 x2.0=%d Hz x0.5=%d Hz "
            "blade-pass x2.0=%d Hz (expect ~3000 / ~750 / ~3200)\n",
            measurePitch(turbo, 2.0f), measurePitch(turbo, 0.5f),
            measurePitch(blade, 2.0f));
    }

    // Blow-off valve gating check (v1.8.0): the blow-off "psshh" only plays
    // when a blow-off valve is fitted (blowOffAvailable = 1); a turbo without
    // one surges instead, and a BOV car does not surge.
    {
        auto liftOffEnergy = [](float blowOffAvailable, float blowOffVolume,
                                float surgeVolume) {
            TurboAudioSynthesizer synth;
            synth.initialize(44100.0);

            TurboAudioSynthesizer::ChannelParameters cp;
            cp.active = true;
            cp.spool = 1.0f;
            cp.throttleOpenness = 1.0f;
            cp.blowOffAvailable = blowOffAvailable;
            cp.blowOffVolume = blowOffVolume;
            cp.surgeVolume = surgeVolume;
            cp.whistleVolume = 0.0f;
            cp.whooshVolume = 0.0f;
            cp.rushVolume = 0.0f;
            cp.bearingVolume = 0.0f;
            cp.bladePassVolume = 0.0f;
            cp.wastegateVolume = 0.0f;
            synth.setChannelParameters(0, cp);
            synth.snapshot();

            for (int i = 0; i < 4410; ++i) synth.fast_f(); // 0.1 s at WOT

            // Snap the throttle shut and measure the next 0.5 s.
            cp.throttleOpenness = 0.0f;
            synth.setChannelParameters(0, cp);
            synth.snapshot();

            double acc = 0.0;
            for (int i = 0; i < 22050; ++i) {
                const float v = synth.fast_f();
                acc += (double)v * v;
            }
            return std::sqrt(acc / 22050.0);
        };

        printf("blow-off gating check, rms after lift-off: "
            "BOV psshh=%.0f  no-BOV psshh=%.0f  no-BOV surge=%.0f  BOV surge=%.0f\n",
            liftOffEnergy(1.0f, 0.30f, 0.0f),
            liftOffEnergy(0.0f, 0.30f, 0.0f),
            liftOffEnergy(0.0f, 0.0f, 0.45f),
            liftOffEnergy(1.0f, 0.0f, 0.45f));
    }

    // Surge-sample stop check: the flutter sample must stop once the boost
    // has decayed below the surge threshold instead of playing to the end.
    {
        TurboAudioSynthesizer synth;
        synth.initialize(44100.0);

        const int sampleCount = 44100 * 2; // 2 s tone
        std::vector<int16_t> sampleData(sampleCount);
        for (int i = 0; i < sampleCount; ++i) {
            sampleData[i] = (int16_t)std::lround(
                12000.0 * std::sin(2.0 * 3.14159265 * 300.0 * i / 44100.0));
        }
        synth.setSample(0, TurboAudioSynthesizer::SampleSlotSurge,
            sampleData.data(), sampleCount);

        TurboAudioSynthesizer::ChannelParameters cp;
        cp.active = true;
        cp.spool = 1.0f;
        cp.throttleOpenness = 0.0f;
        cp.surgeMinSpeed = 1.0f;
        cp.whistleVolume = 0.0f;
        cp.whooshVolume = 0.0f;
        cp.rushVolume = 0.0f;
        cp.bearingVolume = 0.0f;
        cp.bladePassVolume = 0.0f;
        cp.wastegateVolume = 0.0f;
        cp.blowOffVolume = 0.0f;

        int lastLoudSample = -1;
        for (int i = 0; i < 44100 * 4; ++i) {
            // Spool decays with a 0.6 s time constant after 50 ms.
            const double t = (double)i / 44100.0;
            cp.spool = (t < 0.05) ? 1.0f
                : (float)(1.0 * std::exp(-(t - 0.05) / 0.6));
            synth.setChannelParameters(0, cp);
            synth.snapshot();

            const float v = synth.fast_f();
            if (std::fabs(v) > 100.0f) lastLoudSample = i;
        }

        printf("surge stop check: 2.00s sample stopped at %.3fs "
            "(expected ~1.05s: spool < 0.2 at 1.02s + 0.03s fade)\n",
            (lastLoudSample + 1) / 44100.0);
    }

    // Turbocharger type check: at a fixed rpm the twin-scroll should spool
    // earlier and the VGT earliest/fastest, with identical base parameters.
    {
        auto spoolAfter = [](bool twin, bool vgt) {
            Turbocharger turbo;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.spoolStartRpm = units::rpm(5500.0);
            p.spoolFullRpm = units::rpm(12500.0);
            p.spoolTime = 0.4 * units::sec;
            p.decayTime = 0.6 * units::sec;
            p.twinScroll = twin;
            p.variableGeometry = vgt;
            turbo.initialize(p);

            for (int i = 0; i < 1500; ++i) {
                turbo.update(1.0 / 1000.0, 9000.0, 1.0); // rpm, WOT
            }
            return turbo.getSpool();
        };

        printf("type check @9000 rpm WOT after 1.5s: base=%.3f twin-scroll=%.3f vgt=%.3f\n",
            spoolAfter(false, false), spoolAfter(true, false), spoolAfter(false, true));
    }

    // Supercharger check: belt-driven (no lag): roots / twin-screw follow
    // the rpm ramp linearly, the centrifugal with rpm squared.
    {
        auto superSpool = [](int type) {
            Turbocharger sc;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.superchargerType = type;
            p.spoolStartRpm = units::rpm(1000.0);
            p.spoolFullRpm = units::rpm(5000.0);
            p.spoolTime = 5.0 * units::sec; // must be ignored (no lag)
            p.decayTime = 5.0 * units::sec;
            sc.initialize(p);
            sc.update(1.0 / 1000.0, 3000.0, 1.0); // one step at 3000 rpm
            return sc.getSpool();
        };

        printf("supercharger check @3000 rpm 1 step: roots=%.3f screw=%.3f centrifugal=%.3f (expect 0.500/0.500/0.250)\n",
            superSpool(1), superSpool(2), superSpool(3));
    }

    // Drive loss check: belt-driven superchargers take torque from the crank.
    // Zero for turbos, zero with drive_loss: 0 and zero when not making boost.
    {
        auto driveTorque = [](int type, double eff, double driveLoss, double rpm) {
            Turbocharger sc;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.superchargerType = type;
            p.spoolStartRpm = units::rpm(1000.0);
            p.spoolFullRpm = units::rpm(5000.0);
            p.compressorEfficiency = eff;
            p.driveLoss = driveLoss;
            sc.initialize(p);
            sc.setEngineDisplacement(0.006); // 6.0 L
            sc.update(1.0 / 1000.0, rpm, 1.0);
            return sc.getDriveTorque();
        };

        printf("drive loss check @6000rpm 6.0L WOT: roots=%.1fNm screw=%.1fNm centrifugal=%.1fNm turbo=%.1fNm free=%.1fNm idle=%.1fNm\n",
            driveTorque(1, 0.60, 1.0, 6000.0),
            driveTorque(2, 0.72, 1.0, 6000.0),
            driveTorque(3, 0.76, 1.0, 6000.0),
            driveTorque(0, 0.72, 1.0, 6000.0),
            driveTorque(1, 0.60, 0.0, 6000.0),
            driveTorque(1, 0.60, 1.0, 800.0));
    }

    // Geometry check: smaller A/R spools quicker, bigger turbine slower.
    {
        auto spoolWithGeometry = [](double ar, double tInd, double tExd) {
            Turbocharger turbo;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.spoolStartRpm = units::rpm(5500.0);
            p.spoolFullRpm = units::rpm(12500.0);
            p.spoolTime = 0.4 * units::sec;
            p.decayTime = 0.6 * units::sec;
            p.turbineAr = ar;
            p.turbineInducer = tInd;
            p.turbineExducer = tExd;
            turbo.initialize(p);

            for (int i = 0; i < 1500; ++i) {
                turbo.update(1.0 / 1000.0, 9000.0, 1.0);
            }
            return turbo.getSpool();
        };

        printf("geometry check @9000rpm 1.5s: default=%.3f small-ar=%.3f big-turbine=%.3f\n",
            spoolWithGeometry(0.82, 50.0, 45.0),
            spoolWithGeometry(0.60, 50.0, 45.0),
            spoolWithGeometry(0.82, 60.0, 55.0));
    }

    // Anti-lag check: spool should stay up when off throttle.
    {
        auto spoolAfterLift = [](bool antiLag) {
            Turbocharger turbo;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.spoolStartRpm = units::rpm(5500.0);
            p.spoolFullRpm = units::rpm(12500.0);
            p.spoolTime = 0.4 * units::sec;
            p.decayTime = 0.6 * units::sec;
            turbo.initialize(p);
            turbo.setAntiLag(antiLag);

            for (int i = 0; i < 3000; ++i) {
                turbo.update(1.0 / 1000.0, 9000.0, 1.0);
            }
            for (int i = 0; i < 2000; ++i) {
                turbo.update(1.0 / 1000.0, 9000.0, 0.0);
            }
            return turbo.getSpool();
        };

        printf("anti-lag check: spool 2s after lift: off=%.3f on=%.3f\n",
            spoolAfterLift(false), spoolAfterLift(true));
    }

    // Pops check: overrun crackle after a throttle snap at speed.
    {
        ExhaustPops pops;
        pops.initialize(44100.0);
        ExhaustPops::Parameters pp;
        pp.rpm = 6000.0f;
        pp.throttleOpenness = 1.0f;
        pp.boost = 90000.0f;
        pp.volume = 1.0f;
        pops.setParameters(pp);
        pops.snapshot();
        for (int i = 0; i < 4410; ++i) pops.fast_f(); // 0.1 s at WOT

        pp.throttleOpenness = 0.0f;
        pops.setParameters(pp);
        pops.snapshot();

        double acc = 0.0;
        float peak = 0.0f;
        int loudWindows = 0;
        float windowPeak = 0.0f;
        float rpmNow = 6000.0f;
        int frameSamples = 0;
        const int n = 44100 * 2;
        for (int i = 0; i < n; ++i) {
            // Engine revs down after the lift (60 fps frames, 3600 rpm/s)
            if (++frameSamples >= 735) {
                frameSamples = 0;
                rpmNow = std::fmax(1000.0f, rpmNow - 60.0f);
                pp.rpm = rpmNow;
                pops.setParameters(pp);
                pops.snapshot();
            }

            const float v = pops.fast_f();
            peak = std::fmax(peak, std::fabs(v));
            acc += (double)v * v;
            windowPeak = std::fmax(windowPeak, std::fabs(v));
            if (((i + 1) % 2205) == 0) { // 50 ms windows
                if (windowPeak > 0.1f) loudWindows++;
                windowPeak = 0.0f;
            }
        }
        printf("pops check: first 2s after lift: rms=%.3f peak=%.2f active-windows=%d/40\n",
            std::sqrt(acc / n), peak, loudWindows);
    }

    // Pops sample-mode check: a custom 1.00 s sample replaces the procedural
    // pops and plays once per throttle-lift trigger.
    {
        ExhaustPops samplePops;
        samplePops.initialize(44100.0);

        const int sampleLen = 44100;
        std::vector<int16_t> popsData(sampleLen);
        for (int i = 0; i < sampleLen; ++i) {
            popsData[i] = (int16_t)std::lround(
                12000.0 * std::sin(2.0 * 3.14159265 * 300.0 * i / 44100.0));
        }
        samplePops.setSample(popsData.data(), sampleLen);

        ExhaustPops::Parameters sp;
        sp.rpm = 6000.0f;
        sp.throttleOpenness = 1.0f;
        sp.boost = 90000.0f;
        sp.volume = 1.0f;
        samplePops.setParameters(sp);
        samplePops.snapshot();
        for (int i = 0; i < 4410; ++i) samplePops.fast_f(); // 0.1 s at WOT

        sp.throttleOpenness = 0.0f;
        samplePops.setParameters(sp);
        samplePops.snapshot();

        int lastLoud = -1;
        for (int i = 0; i < 44100 * 3; ++i) {
            if (std::fabs(samplePops.fast_f()) > 0.05f) lastLoud = i;
        }
        printf("pops sample check: 1.00s sample last audible at %.3fs\n",
            (lastLoud + 1) / 44100.0);
    }

    // Pops pool check: a pool of short one-shots, random clip per pop.
    {
        ExhaustPops pops;
        pops.initialize(44100.0);

        const int shortLen = 2205; // 50 ms clips
        for (int s = 0; s < 3; ++s) {
            std::vector<int16_t> clip(shortLen);
            const double freq = 300.0 + 200.0 * s;
            for (int i = 0; i < shortLen; ++i) {
                clip[i] = (int16_t)std::lround(
                    12000.0 * std::sin(2.0 * 3.14159265 * freq * i / 44100.0));
            }
            pops.addPoolSample(clip.data(), shortLen);
        }

        ExhaustPops::Parameters pp;
        pp.rpm = 6000.0f;
        pp.throttleOpenness = 1.0f;
        pp.boost = 90000.0f;
        pp.volume = 1.0f;
        pops.setParameters(pp);
        pops.snapshot();
        for (int i = 0; i < 4410; ++i) pops.fast_f(); // 0.1 s at WOT

        pp.throttleOpenness = 0.0f;
        pops.setParameters(pp);
        pops.snapshot();

        int loud = 0;
        float rpmNow = 6000.0f;
        int frameSamples = 0;
        for (int i = 0; i < 44100 * 2; ++i) {
            if (++frameSamples >= 735) { // engine revs down after the lift
                frameSamples = 0;
                rpmNow = std::fmax(1000.0f, rpmNow - 60.0f);
                pp.rpm = rpmNow;
                pops.setParameters(pp);
                pops.snapshot();
            }
            if (std::fabs(pops.fast_f()) > 0.05f) loud++;
        }
        printf("pops pool check: 3x50ms pool, first 2s after lift: active=%.3fs\n",
            loud / 44100.0);
    }

    // Two-step loop check: loops while twoStep is set, fades out when off.
    {
        ExhaustPops pops;
        pops.initialize(44100.0);

        const int len = 8820; // 0.2 s clip
        std::vector<int16_t> clip(len);
        for (int i = 0; i < len; ++i) {
            clip[i] = (int16_t)std::lround(
                12000.0 * std::sin(2.0 * 3.14159265 * 300.0 * i / 44100.0));
        }
        pops.addTwoStepSample(clip.data(), len);

        ExhaustPops::Parameters pp;
        pp.rpm = 4000.0f;
        pp.throttleOpenness = 1.0f;
        pp.volume = 1.0f;
        pp.twoStepVolume = 1.0f;
        pp.twoStep = true;
        pops.setParameters(pp);
        pops.snapshot();

        int loud = 0;
        for (int i = 0; i < 44100; ++i) { // 1 s on: clip loops 5x
            if (std::fabs(pops.fast_f()) > 0.05f) loud++;
        }
        const double onFraction = loud / 44100.0;

        pp.twoStep = false;
        pops.setParameters(pp);
        pops.snapshot();
        int lastLoud = -1;
        for (int i = 0; i < 44100 / 2; ++i) {
            if (std::fabs(pops.fast_f()) > 0.05f) lastLoud = i;
        }
        printf("two-step check: loop active %.3fs of 1s on; fade-out last audible %.3fs after off\n",
            onFraction, (lastLoud + 1) / 44100.0);
    }

    // Smooth-release check: in game the throttle closes over several frames
    // (1 -> 0.5 -> 0.25 -> 0.125 ...), which must still trigger the crackle.
    {
        ExhaustPops pops;
        pops.initialize(44100.0);

        ExhaustPops::Parameters pp;
        pp.rpm = 6000.0f;
        pp.boost = 90000.0f;
        pp.volume = 1.0f;
        pp.throttleOpenness = 1.0f;
        pops.setParameters(pp);
        pops.snapshot();
        for (int i = 0; i < 4410; ++i) pops.fast_f(); // 0.1 s at WOT

        // Frame-stepped exponential release like the app (60 fps, halving)
        float throttle = 0.5f;
        for (int step = 0; step < 6; ++step) {
            pp.throttleOpenness = throttle;
            pops.setParameters(pp);
            pops.snapshot();
            for (int i = 0; i < 735; ++i) pops.fast_f();
            throttle *= 0.5f;
        }

        int loud = 0;
        float rpmNow = 6000.0f;
        int frameSamples = 0;
        for (int i = 0; i < 44100 * 2; ++i) {
            if (++frameSamples >= 735) { // engine revs down after the release
                frameSamples = 0;
                rpmNow = std::fmax(1000.0f, rpmNow - 60.0f);
                pp.rpm = rpmNow;
                pops.setParameters(pp);
                pops.snapshot();
            }
            if (std::fabs(pops.fast_f()) > 0.05f) loud++;
        }
        printf("smooth-release check: active=%.3fs in 2s after a frame-stepped throttle release\n",
            loud / 44100.0);
    }

    // In-gear drive check: settle at idle with the clutch out, then engage
    // 1st gear with the clutch and floor it.
    {
        Transmission *trans = sim->getTransmission();
        sim->m_dyno.m_enabled = false;
        sim->m_dyno.m_hold = false;

        trans->setClutchPressure(0.0);
        engine->setSpeedControl(0.0);
        for (int frame = 0; frame < 60 * 2; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();
        }

        trans->changeGear(0);
        trans->setClutchPressure(1.0);
        engine->setSpeedControl(1.0);
        for (int frame = 0; frame < 60 * 6; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();

            if (frame % 30 == 0) {
                printf("drive (1st, WOT) t=%.1fs rpm=%.0f speed=%.1f km/h\n",
                    frame / 60.0, engine->getRpm(),
                    sim->getVehicle()->getSpeed() * 3.6);
            }
        }

        trans->setClutchPressure(0.0);
        engine->setSpeedControl(0.0);
    }

    // Vehicle dynamics check: brake the coasting car to a stop, then do a
    // full-throttle launch in 1st gear and count the traction-limited
    // (wheelspin) frames.
    {
        Transmission *trans = sim->getTransmission();
        PistonEngineSimulator *pSim = static_cast<PistonEngineSimulator *>(sim);
        DrivelineConstraint *driveline = pSim->getDrivelineConstraint();

        const double v_brake0 = sim->getVehicle()->getSpeed();
        sim->getVehicle()->setBrake(1.0);
        for (int frame = 0; frame < 60 * 4; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();
        }
        const double v_brake1 = sim->getVehicle()->getSpeed();
        const double brakeForce = sim->getVehicle()->getBrakeForce();
        sim->getVehicle()->setBrake(0.0);
        printf("brake check: %.1f -> %.1f km/h in 4 s (brake force %.0f N)\n",
            v_brake0 * 3.6, v_brake1 * 3.6, brakeForce);

        trans->setClutchPressure(1.0);
        engine->setSpeedControl(1.0);
        int slipFrames = 0;
        double maxTwist = 0.0;
        double maxSlipSpeed = 0.0;
        for (int frame = 0; frame < 60 * 2; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();

            if (driveline->isSlipping()) ++slipFrames;
            maxTwist = std::fmax(maxTwist, std::fabs(driveline->getTwistAngle()));
            maxSlipSpeed = std::fmax(maxSlipSpeed,
                std::fabs(driveline->getSlipSpeed()));
        }
        printf("traction check (1st, WOT launch): wheelspin %d/120 frames, speed %.1f km/h, max driveline twist %.2f deg, max slip speed %.1f rad/s\n",
            slipFrames, sim->getVehicle()->getSpeed() * 3.6,
            maxTwist * 180.0 / 3.14159265358979323846, maxSlipSpeed);

        trans->setClutchPressure(0.0);
        engine->setSpeedControl(0.0);
    }

    // Traction control check: same 1st-gear WOT launch with TC at full (1.0).
    {
        Transmission *trans = sim->getTransmission();
        PistonEngineSimulator *pSim = static_cast<PistonEngineSimulator *>(sim);
        DrivelineConstraint *driveline = pSim->getDrivelineConstraint();

        sim->getVehicle()->setBrake(1.0);
        for (int frame = 0; frame < 60 * 4; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();
        }
        sim->getVehicle()->setBrake(0.0);
        sim->getVehicle()->setTractionControl(1.0);

        trans->setClutchPressure(1.0);
        engine->setSpeedControl(1.0);
        int slipFrames = 0;
        double maxSlipSpeed = 0.0;
        for (int frame = 0; frame < 60 * 2; ++frame) {
            sim->startFrame(dt);
            while (sim->simulateStep()) { }
            sim->endFrame();

            if (driveline->isSlipping()) ++slipFrames;
            maxSlipSpeed = std::fmax(maxSlipSpeed,
                std::fabs(driveline->getSlipSpeed()));
        }
        printf("traction control check (1st, WOT launch, TC 1.0): wheelspin %d/120 frames, speed %.1f km/h, max slip speed %.1f rad/s, throttle %.2f (0 = WOT)\n",
            slipFrames, sim->getVehicle()->getSpeed() * 3.6, maxSlipSpeed,
            engine->getThrottle());

        sim->getVehicle()->setTractionControl(0.0);
        trans->setClutchPressure(0.0);
        engine->setSpeedControl(0.0);
    }

    // Supercharger drive loss on the dyno: turn turbo[0] into a roots blower
    // and measure the dyno torque with belt drag on vs off. The drop should
    // match the supercharger's reported drive torque.
    {
        Transmission *trans = sim->getTransmission();
        trans->setClutchPressure(0.0);
        trans->changeGear(0);

        Turbocharger *t = engine->getTurbocharger(0);
        if (t != nullptr) {
            Turbocharger::Parameters sc = t->getParameters();
            sc.enabled = true;
            sc.superchargerType = 1; // roots
            sc.spoolStartRpm = units::rpm(1000.0);
            sc.spoolFullRpm = units::rpm(5000.0);
            sc.maxBoost = 0.55 * units::bar;
            sc.compressorEfficiency = 0.60;
            sc.driveLoss = 1.0;

            sim->m_dyno.m_enabled = true;
            sim->m_dyno.m_hold = true;
            sim->m_dyno.m_rotationSpeed = units::rpm(6000.0);
            engine->setSpeedControl(1.0);

            auto dynoTorque = [&]() {
                for (int frame = 0; frame < 90; ++frame) {
                    sim->startFrame(dt);
                    while (sim->simulateStep()) { }
                    sim->endFrame();
                }

                double sum = 0.0;
                for (int frame = 0; frame < 60; ++frame) {
                    sim->startFrame(dt);
                    while (sim->simulateStep()) { }
                    sim->endFrame();
                    sum += sim->getFilteredDynoTorque();
                }

                return sum / 60.0;
            };

            t->initialize(sc);
            const double withDrag = dynoTorque();
            const double dragTorque = t->getDriveTorque();

            sc.driveLoss = 0.0;
            t->initialize(sc);
            const double freeSpin = dynoTorque();

            printf("dyno drive-loss check @6000rpm roots(0.55bar): with-drag %.1f Nm, free %.1f Nm, drop %.1f Nm (drive torque %.1f Nm)\n",
                withDrag, freeSpin, freeSpin - withDrag, dragTorque);
        }

        sim->m_dyno.m_enabled = false;
        sim->m_dyno.m_hold = false;
    }

    // Supercharger bypass valve check: the blower builds boost below
    // bypass_start_rpm, is half bypassed in the middle of the range and out
    // of the loop above bypass_full_rpm (no boost, no belt drag).
    {
        struct BypassState { double bypass; double boost; double drive; };
        auto bypassAt = [](double rpm) {
            Turbocharger sc;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.superchargerType = 1; // roots
            p.spoolStartRpm = units::rpm(1000.0);
            p.spoolFullRpm = units::rpm(5000.0);
            p.maxBoost = 0.6 * units::bar;
            p.bypassValve = 1.0;
            p.bypassStartRpm = units::rpm(3000.0);
            p.bypassFullRpm = units::rpm(5000.0);
            sc.initialize(p);
            sc.setEngineDisplacement(0.006);
            sc.update(1.0 / 1000.0, rpm, 1.0);
            return BypassState{ sc.getBypass(), sc.getBoost(), sc.getDriveTorque() };
        };
        const BypassState lo = bypassAt(2000.0);
        const BypassState mid = bypassAt(4000.0);
        const BypassState hi = bypassAt(6000.0);
        printf("bypass valve check @2000/4000/6000rpm: open %.2f/%.2f/%.2f  boost %.2f/%.2f/%.2f bar  drag %.1f/%.1f/%.1f Nm (expect 0/0.5/1, 0.15/0.22/0 bar)\n",
            lo.bypass, mid.bypass, hi.bypass,
            lo.boost / 100000.0, mid.boost / 100000.0, hi.boost / 100000.0,
            lo.drive, mid.drive, hi.drive);
    }

    // Electronic boost control check: with the controller on the same turbo
    // spools faster (gain), and boost can be trimmed per gear.
    {
        auto spoolAfterOneSecond = [](bool ebc, double gain, int gear, double gearOne) {
            Turbocharger t;
            Turbocharger::Parameters p;
            p.enabled = true;
            p.spoolStartRpm = units::rpm(2000.0);
            p.spoolFullRpm = units::rpm(6000.0);
            p.spoolTime = 0.8 * units::sec;
            p.decayTime = 0.5 * units::sec;
            p.boostController = ebc;
            p.boostControllerGain = gain;
            p.boostGear[0] = gearOne;
            t.initialize(p);
            for (int i = 0; i < 200; ++i) {
                t.update(0.005, 6000.0, 1.0, gear);
            }
            return t.getSpool();
        };

        printf("EBC check (1 s at 6000 rpm): mechanical=%.3f  EBC gain1=%.3f  gain2=%.3f  gear1 trim 0.5=%.3f (expect ~0.71/0.98/1.00/0.49)\n",
            spoolAfterOneSecond(false, 1.0, -1, 1.0),
            spoolAfterOneSecond(true, 1.0, -1, 1.0),
            spoolAfterOneSecond(true, 2.0, -1, 1.0),
            spoolAfterOneSecond(true, 1.0, 1, 0.5));
    }

    // Twincharged demo check: the twincharged(...) demo compiles through the
    // real compiler and builds a supercharger + turbocharger pair flagged as
    // compounded in series.
    {
        FILE *wrapper = fopen("../assets/_tc_twincharged.mr", "w");
        if (wrapper != nullptr) {
            fprintf(wrapper,
                "import \"engine_sim.mr\"\n"
                "import \"themes/default.mr\"\n"
                "import \"engines/turbo-mod-demos/07_audi_i5_twincharged.mr\"\n"
                "\n"
                "use_default_theme()\n"
                "main()\n");
            fclose(wrapper);

            es_script::Compiler twinCompiler;
            twinCompiler.initialize();
            if (twinCompiler.compile("../assets/_tc_twincharged.mr")) {
                const es_script::Compiler::Output twinOutput = twinCompiler.execute();
                Engine *twinEngine = twinOutput.engine;
                if (twinEngine != nullptr) {
                    int enabled = 0;
                    double scBoost = 0.0, turboBoost = 0.0;
                    for (int i = 0; i < twinEngine->getTurbochargerCount(); ++i) {
                        Turbocharger *t = twinEngine->getTurbocharger(i);
                        if (t == nullptr || !t->isEnabled()) continue;
                        ++enabled;
                        if (t->getParameters().superchargerType > 0) {
                            scBoost = t->getParameters().maxBoost;
                        }
                        else {
                            turboBoost = t->getParameters().maxBoost;
                        }
                    }
                    printf("twincharged check: twincharged=%d enabled=%d supercharger=%.2f bar turbo=%.2f bar\n",
                        (int)twinEngine->isTwincharged(), enabled,
                        scBoost / 100000.0, turboBoost / 100000.0);
                }
                else {
                    printf("twincharged check: NO ENGINE\n");
                }
            }
            else {
                printf("twincharged check: COMPILE FAILED\n");
            }
            twinCompiler.destroy();
            remove("../assets/_tc_twincharged.mr");
        }
    }

    // Vehicle dynamics demo check: the demo configures a flexible driveline,
    // sticky rear-drive launch and brakes. Verify the parameters reach the
    // vehicle, then launch it and measure the driveline wind-up.
    {
        FILE *wrapper = fopen("../assets/_tc_vehicle.mr", "w");
        if (wrapper != nullptr) {
            fprintf(wrapper,
                "import \"engine_sim.mr\"\n"
                "import \"themes/default.mr\"\n"
                "import \"engines/turbo-mod-demos/08_lfa_v10_dynamics.mr\"\n"
                "\n"
                "use_default_theme()\n"
                "main()\n");
            fclose(wrapper);

            es_script::Compiler vCompiler;
            vCompiler.initialize();
            if (vCompiler.compile("../assets/_tc_vehicle.mr")) {
                const es_script::Compiler::Output vOutput = vCompiler.execute();
                Engine *vEngine = vOutput.engine;
                Vehicle *vVehicle = vOutput.vehicle;
                if (vEngine != nullptr && vVehicle != nullptr) {
                    printf("vehicle dynamics check: flex=%d stiffness=%.1f Nm/rad damping=%.1f "
                        "max_flex=%.1f deg limit=%d mu_s=%.2f mu_d=%.2f bias=%.1f "
                        "brake=%.0f N / %.0f Nm\n",
                        (int)vVehicle->getSimulateFlex(),
                        vVehicle->getStiffness(), vVehicle->getDamping(),
                        vVehicle->getMaxFlex() * 180.0 / 3.14159265358979323846,
                        (int)vVehicle->getLimitFlex(),
                        vVehicle->getCoeffStaticFriction(),
                        vVehicle->getCoeffDynamicFriction(),
                        vVehicle->getWeightTransferBias(),
                        vVehicle->getMaxBrakeForce(), vVehicle->getMaxBrakeTorque());

                    Simulator *vSim = vEngine->createSimulator(
                        vOutput.vehicle, vOutput.transmission);
                    vSim->setSimulationFrequency(vEngine->getSimulationFrequency());

                    for (int i = 0; i < vEngine->getExhaustSystemCount(); ++i) {
                        ImpulseResponse *response =
                            vEngine->getExhaustSystem(i)->getImpulseResponse();

                        ysWindowsAudioWaveFile waveFile;
                        waveFile.OpenFile(response->getFilename().c_str());
                        waveFile.InitializeInternalBuffer(waveFile.GetSampleCount());
                        waveFile.FillBuffer(0);
                        waveFile.CloseFile();

                        vSim->synthesizer().initializeImpulseResponse(
                            reinterpret_cast<const int16_t *>(waveFile.GetBuffer()),
                            waveFile.GetSampleCount(),
                            response->getVolume(),
                            i);

                        waveFile.DestroyInternalBuffer();
                    }

                    vEngine->getIgnitionModule()->m_enabled = true;
                    vSim->m_starterMotor.m_enabled = true;
                    vEngine->setSpeedControl(0.0);
                    vSim->startAudioRenderingThread();

                    int16_t vBuf[1024];
                    for (int frame = 0; frame < 60 * 2; ++frame) {
                        vSim->startFrame(dt);
                        while (vSim->simulateStep()) { }
                        vSim->endFrame();
                        vSim->readAudioOutput(735, vBuf);
                    }

                    PistonEngineSimulator *pVSim =
                        static_cast<PistonEngineSimulator *>(vSim);
                    DrivelineConstraint *vDriveline = pVSim->getDrivelineConstraint();

                    vSim->m_starterMotor.m_enabled = false;
                    vSim->getTransmission()->changeGear(0);
                    vSim->getTransmission()->setClutchPressure(1.0);
                    vEngine->setSpeedControl(1.0);

                    double maxTwist = 0.0;
                    int slip = 0;
                    for (int frame = 0; frame < 60 * 3; ++frame) {
                        vSim->startFrame(dt);
                        while (vSim->simulateStep()) { }
                        vSim->endFrame();
                        vSim->readAudioOutput(735, vBuf);

                        maxTwist = std::fmax(
                            maxTwist, std::fabs(vDriveline->getTwistAngle()));
                        if (vDriveline->isSlipping()) ++slip;
                    }

                    printf("vehicle dynamics sim: launch twist %.2f deg (cap %.1f deg), "
                        "wheelspin %d/180 frames, speed %.1f km/h\n",
                        maxTwist * 180.0 / 3.14159265358979323846,
                        vVehicle->getMaxFlex() * 180.0 / 3.14159265358979323846,
                        slip, vVehicle->getSpeed() * 3.6);

                    vSim->endAudioRenderingThread();
                }
                else {
                    printf("vehicle dynamics check: NO ENGINE\n");
                }
            }
            else {
                printf("vehicle dynamics check: COMPILE FAILED\n");
            }
            vCompiler.destroy();
            remove("../assets/_tc_vehicle.mr");
        }
    }

    // Nitrous shot check: compile the nitrous demo, hold the dyno at 5000 rpm
    // and compare the torque with the bottle off vs firing: the wet N2O shot
    // adds an oxygen-rich fuel/air charge (and cools the charge), so torque
    // must jump up, and the bottle must drain while firing.
    {
        FILE *wrapper = fopen("../assets/_tc_nitrous.mr", "w");
        if (wrapper != nullptr) {
            fprintf(wrapper,
                "import \"engine_sim.mr\"\n"
                "import \"themes/default.mr\"\n"
                "import \"engines/turbo-mod-demos/12_hayabusa_nitrous.mr\"\n"
                "\n"
                "use_default_theme()\n"
                "main()\n");
            fclose(wrapper);

            es_script::Compiler nCompiler;
            nCompiler.initialize();
            if (nCompiler.compile("../assets/_tc_nitrous.mr")) {
                const es_script::Compiler::Output nOutput = nCompiler.execute();
                Engine *nEngine = nOutput.engine;
                if (nEngine != nullptr && nEngine->hasNitrous()) {
                    Simulator *nSim = nEngine->createSimulator(
                        nOutput.vehicle, nOutput.transmission);
                    nSim->setSimulationFrequency(
                        nEngine->getSimulationFrequency());

                    nEngine->getIgnitionModule()->m_enabled = true;
                    nSim->m_starterMotor.m_enabled = true;
                    nEngine->setSpeedControl(0.0);

                    for (int frame = 0; frame < 60 * 2; ++frame) {
                        nSim->startFrame(dt);
                        while (nSim->simulateStep()) { }
                        nSim->endFrame();
                    }
                    nSim->m_starterMotor.m_enabled = false;

                    nSim->m_dyno.m_enabled = true;
                    nSim->m_dyno.m_hold = true;
                    nSim->m_dyno.m_rotationSpeed = units::rpm(5000.0);
                    nEngine->setSpeedControl(1.0);

                    auto nitrousTorque = [&]() {
                        for (int frame = 0; frame < 120; ++frame) {
                            nSim->startFrame(dt);
                            while (nSim->simulateStep()) { }
                            nSim->endFrame();
                        }
                        double sum = 0.0;
                        for (int frame = 0; frame < 60; ++frame) {
                            nSim->startFrame(dt);
                            while (nSim->simulateStep()) { }
                            nSim->endFrame();
                            sum += nSim->getFilteredDynoTorque();
                        }
                        return sum / 60.0;
                    };

                    const double capacity = nEngine->getNitrousCapacity();
                    const double off = nitrousTorque();

                    nEngine->setNitrousFiring(true);
                    const double on = nitrousTorque();
                    const double remaining = nEngine->getNitrousRemaining();
                    nEngine->setNitrousFiring(false);

                    printf("nitrous check @5000rpm: off %.1f Nm, firing %.1f Nm "
                        "(+%.1f Nm), bottle %.2f -> %.2f of %.2f kg\n",
                        off, on, on - off,
                        capacity, remaining, capacity);
                }
                else {
                    printf("nitrous check: NO NITROUS ON THE ENGINE\n");
                }
            }
            else {
                printf("nitrous check: COMPILE FAILED\n");
            }
            nCompiler.destroy();
            remove("../assets/_tc_nitrous.mr");
        }
    }

    // Thermal & exhaust demo check: scripted heat transfer coefficient,
    // block temperature, convolution amount and exhaust backflow mixing all
    // reach the engine / exhaust system / synthesizer.
    {
        FILE *wrapper = fopen("../assets/_tc_thermal.mr", "w");
        if (wrapper != nullptr) {
            fprintf(wrapper,
                "import \"engine_sim.mr\"\n"
                "import \"themes/default.mr\"\n"
                "import \"engines/turbo-mod-demos/09_ferrari_412_thermal.mr\"\n"
                "\n"
                "use_default_theme()\n"
                "main()\n");
            fclose(wrapper);

            es_script::Compiler tCompiler;
            tCompiler.initialize();
            if (tCompiler.compile("../assets/_tc_thermal.mr")) {
                const es_script::Compiler::Output tOutput = tCompiler.execute();
                Engine *tEngine = tOutput.engine;
                if (tEngine != nullptr) {
                    Simulator *tSim = tEngine->createSimulator(
                        tOutput.vehicle, tOutput.transmission);

                    printf("thermal check: block_temperature=%.1f C  "
                        "heat_transfer_coefficient=%.0f  convolution=%.2f "
                        "(synth %.2f)  backflow_mixing=%.2f\n",
                        tEngine->getBlockTemperature() - 273.15,
                        tEngine->getHeatTransferCoefficient(),
                        tEngine->getConvolution(),
                        tSim->synthesizer().getAudioParameters().convolution,
                        (tEngine->getExhaustSystemCount() > 0)
                            ? tEngine->getExhaustSystem(0)->getBackflowAtmosphericMixing()
                            : -1.0);
                }
                else {
                    printf("thermal check: NO ENGINE\n");
                }
            }
            else {
                printf("thermal check: COMPILE FAILED\n");
            }
            tCompiler.destroy();
            remove("../assets/_tc_thermal.mr");
        }
    }

    compiler.destroy();
    return 0;
}
