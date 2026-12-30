#include "../include/piston_engine_simulator.h"

#include "../include/constants.h"
#include "../include/units.h"
#include "../include/turbocharger.h"

#if defined(_WIN32)
#define NOMINMAX
#endif
#include "../include/delta.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <assert.h>
#include <chrono>
#include <filesystem>
#include <set>
#include <vector>

namespace {

    // Loads a WAV sound sample, converts it to mono at the synthesizer's
    // audio rate and normalizes the peak level. Missing or invalid files
    // return false (the caller falls back to generated sounds).
    bool loadSampleData(
        const std::string &filename,
        std::vector<int16_t> &convertedOut)
    {
        if (filename.empty()) return false;

        namespace fs = std::filesystem;

        const std::string candidates[] = {
            filename,
            "../assets/sound-library/" + filename,
            "assets/sound-library/" + filename,
        };

        std::string resolved;
        for (const std::string &candidate : candidates) {
            std::error_code ec;
            if (fs::is_regular_file(fs::path(candidate), ec)) {
                resolved = candidate;
                break;
            }
        }

        if (resolved.empty()) return false;

        ysWindowsAudioWaveFile waveFile;
        if (waveFile.OpenFile(resolved.c_str()) != ysAudioFile::Error::None) return false;

        const int sourceCount = (int)waveFile.GetSampleCount();
        if (sourceCount <= 0) return false;

        waveFile.InitializeInternalBuffer(sourceCount);
        waveFile.FillBuffer(0);
        waveFile.CloseFile();

        const int16_t *sourceData =
            reinterpret_cast<const int16_t *>(waveFile.GetBuffer());
        const ysAudioParameters *audioParams = waveFile.GetAudioParameters();

        const double sourceRate = (audioParams->m_sampleRate > 0)
            ? audioParams->m_sampleRate
            : 44100.0;
        const int sourceChannels = (audioParams->m_channelCount > 0)
            ? audioParams->m_channelCount
            : 1;

        // Mix to mono and resample to the synthesizer's audio rate
        const double targetRate = 44100.0;
        const int targetCount = std::max(1, (int)(sourceCount * targetRate / sourceRate));

        std::vector<int16_t> converted(targetCount);
        double peak = 0.0;
        for (int i = 0; i < targetCount; ++i) {
            const double srcPos = i * sourceRate / targetRate;
            int i0 = (int)srcPos;
            if (i0 >= sourceCount) i0 = sourceCount - 1;
            const int i1 = (i0 + 1 < sourceCount) ? i0 + 1 : i0;
            const double f = srcPos - i0;

            double s0 = 0.0;
            double s1 = 0.0;
            for (int ch = 0; ch < sourceChannels; ++ch) {
                s0 += sourceData[i0 * sourceChannels + ch];
                s1 += sourceData[i1 * sourceChannels + ch];
            }
            s0 /= sourceChannels;
            s1 /= sourceChannels;

            const double sample = s0 * (1.0 - f) + s1 * f;
            if (std::fabs(sample) > peak) peak = std::fabs(sample);

            converted[i] = (int16_t)std::llround(sample);
        }

        waveFile.DestroyInternalBuffer();

        // Normalize so different samples have a comparable loudness
        if (peak > 1.0) {
            const double scale = 30000.0 / peak;
            for (int i = 0; i < targetCount; ++i) {
                converted[i] = (int16_t)std::llround(converted[i] * scale);
            }
        }

        convertedOut.swap(converted);
        return true;
    }

    void loadTurboSample(
        Synthesizer &synthesizer,
        int channel,
        int slot,
        const std::string &filename)
    {
        std::vector<int16_t> converted;
        if (!loadSampleData(filename, converted)) return;

        synthesizer.setTurboAudioSample(
            channel, slot, converted.data(), (int)converted.size());
    }

    // Finds the WAV files in a directory named by `filename` (resolved like
    // the sample files: relative to the working directory or the assets
    // sound library). Returns an empty list if it is not a directory.
    std::vector<std::string> findWavDirectory(const std::string &filename) {
        namespace fs = std::filesystem;

        std::vector<std::string> result;
        const std::string candidates[] = {
            filename,
            "../assets/sound-library/" + filename,
            "assets/sound-library/" + filename,
        };

        std::string dir;
        for (const std::string &candidate : candidates) {
            std::error_code ec;
            if (fs::is_directory(fs::path(candidate), ec)) {
                dir = candidate;
                break;
            }
        }
        if (dir.empty()) return result;

        std::error_code ec;
        for (const fs::directory_entry &entry : fs::directory_iterator(dir, ec)) {
            if (!entry.is_regular_file()) continue;

            std::string ext = entry.path().extension().string();
            for (char &ch : ext) ch = (char)std::tolower((unsigned char)ch);
            if (ext == ".wav") result.push_back(entry.path().string());
        }

        std::sort(result.begin(), result.end());
        return result;
    }

    // Pops & burbles audio: pops_sound may be a single clip (played once per
    // throttle-lift trigger) or a folder of short one-shots (every pop plays
    // a random clip from the pool, like a sampled backfire mod).
    bool loadPopsSounds(Synthesizer &synthesizer, const std::string &filename) {
        if (filename.empty()) return false;

        std::vector<int16_t> single;
        if (loadSampleData(filename, single)) {
            synthesizer.setPopsSample(single.data(), (int)single.size());
            return true;
        }

        const std::vector<std::string> files = findWavDirectory(filename);
        if (files.empty()) return false;

        synthesizer.clearPopsSamplePool();
        int loaded = 0;
        for (const std::string &file : files) {
            std::vector<int16_t> data;
            if (!loadSampleData(file, data)) continue;
            synthesizer.addPopsSamplePool(data.data(), (int)data.size(),
                std::filesystem::path(file).filename().string());
            ++loaded;
        }
        printf("[pops] sample pool: %d clips from '%s'\n", loaded, filename.c_str());
        return loaded > 0;
    }

    // 2-step / launch-control loop sound: a file or a folder of files.
    void loadTwoStepSounds(Synthesizer &synthesizer, const std::string &filename) {
        if (filename.empty()) return;

        std::vector<int16_t> single;
        if (loadSampleData(filename, single)) {
            synthesizer.clearTwoStepSamplePool();
            synthesizer.addTwoStepSamplePool(single.data(), (int)single.size());
            return;
        }

        const std::vector<std::string> files = findWavDirectory(filename);
        if (files.empty()) return;

        synthesizer.clearTwoStepSamplePool();
        int loaded = 0;
        for (const std::string &file : files) {
            std::vector<int16_t> data;
            if (!loadSampleData(file, data)) continue;
            synthesizer.addTwoStepSamplePool(data.data(), (int)data.size());
            ++loaded;
        }
        printf("[two-step] sample pool: %d clips from '%s'\n", loaded, filename.c_str());
    }

} // namespace

PistonEngineSimulator::PistonEngineSimulator() {
    m_engine = nullptr;
    m_transmission = nullptr;
    m_vehicle = nullptr;
    m_delayFilters = nullptr;
    m_tractionCut = 0.0;

    m_crankConstraints = nullptr;
    m_cylinderWallConstraints = nullptr;
    m_linkConstraints = nullptr;
    m_crankshaftFrictionConstraints = nullptr;
    m_crankshaftLinks = nullptr;

    m_exhaustFlowStagingBuffer = nullptr;

    m_derivativeFilter.m_dt = 1.0;
    m_fluidSimulationSteps = 8;
}

PistonEngineSimulator::~PistonEngineSimulator() {
    assert(m_crankConstraints == nullptr);
    assert(m_cylinderWallConstraints == nullptr);
    assert(m_linkConstraints == nullptr);
    assert(m_crankshaftFrictionConstraints == nullptr);
    assert(m_exhaustFlowStagingBuffer == nullptr);
    assert(m_delayFilters == nullptr);
    assert(m_antialiasingFilters == nullptr);
}

void PistonEngineSimulator::loadSimulation(Engine *engine, Vehicle *vehicle, Transmission *transmission) {
    Simulator::loadSimulation(engine, vehicle, transmission);

    m_engine = engine;
    m_vehicle = vehicle;
    m_transmission = transmission;

    if (engine == nullptr) {
        // "No engine" state (e.g. the saved engine failed to load): keep an
        // empty simulator. Simulator::startFrame() steps 0 frames while the
        // engine is null, so the app just sits idle until an engine is loaded.
        initializeSynthesizer();
        return;
    }

    const int crankCount = m_engine->getCrankshaftCount();
    const int cylinderCount = m_engine->getCylinderCount();
    const int linkCount = cylinderCount * 2;

    if (crankCount <= 0) return;

    m_crankConstraints = new atg_scs::FixedPositionConstraint[crankCount];
    m_cylinderWallConstraints = new atg_scs::LineConstraint[cylinderCount];
    m_linkConstraints = new atg_scs::LinkConstraint[linkCount];
    m_crankshaftFrictionConstraints = new atg_scs::RotationFrictionConstraint[crankCount];
    m_crankshaftLinks = new atg_scs::ClutchConstraint[crankCount - 1];
    m_delayFilters = new DelayFilter[cylinderCount];

    const double ks = 5000;
    const double kd = 10;

    for (int i = 0; i < crankCount; ++i) {
        Crankshaft *outputShaft = m_engine->getCrankshaft(0);
        Crankshaft *crankshaft = m_engine->getCrankshaft(i);

        m_crankConstraints[i].setBody(&crankshaft->m_body);
        m_crankConstraints[i].setWorldPosition(
            crankshaft->getPosX(),
            crankshaft->getPosY());
        m_crankConstraints[i].setLocalPosition(0.0, 0.0);
        m_crankConstraints[i].m_kd = kd;
        m_crankConstraints[i].m_ks = ks;

        crankshaft->m_body.p_x = crankshaft->getPosX();
        crankshaft->m_body.p_y = crankshaft->getPosY();
        crankshaft->m_body.theta = 0;
        crankshaft->m_body.m =
            crankshaft->getMass() + crankshaft->getFlywheelMass();
        crankshaft->m_body.I = crankshaft->getMomentOfInertia();

        m_crankshaftFrictionConstraints[i].m_minTorque = -crankshaft->getFrictionTorque();
        m_crankshaftFrictionConstraints[i].m_maxTorque = crankshaft->getFrictionTorque();
        m_crankshaftFrictionConstraints[i].setBody(&m_engine->getCrankshaft(i)->m_body);

        m_system->addRigidBody(&m_engine->getCrankshaft(i)->m_body);
        m_system->addConstraint(&m_crankConstraints[i]);
        m_system->addConstraint(&m_crankshaftFrictionConstraints[i]);

        if (crankshaft != outputShaft) {
            atg_scs::ClutchConstraint *crankLink = &m_crankshaftLinks[i - 1];
            crankLink->setBody1(&outputShaft->m_body);
            crankLink->setBody2(&crankshaft->m_body);

            m_system->addConstraint(crankLink);
        }
    }

    m_transmission->addToSystem(
        m_system, &m_drivelineMass, &m_vehicleMass, m_vehicle, m_engine);
    m_vehicle->addToSystem(m_system, &m_vehicleMass);

    m_vehicleDrag.initialize(&m_vehicleMass, m_vehicle);
    m_system->addConstraint(&m_vehicleDrag);

    // Driveline (gearbox output) is linked to the car through the drivetrain
    // flex / rigid coupling constraint (no tire slip - like stock 0.1.14a).
    m_drivelineConstraint.initialize(&m_drivelineMass, &m_vehicleMass, m_vehicle);
    m_system->addConstraint(&m_drivelineConstraint);
    m_drivelineSpring.initialize(&m_drivelineConstraint);
    if (m_vehicle->getSimulateFlex()) {
        m_system->addForceGenerator(&m_drivelineSpring);
    }
    m_transmission->setDrivelineConstraint(&m_drivelineConstraint);

    m_drivelineMass.reset();
    m_drivelineMass.m = 1.0;
    m_drivelineMass.I = 0.05; // reflected driveline inertia
    m_system->addRigidBody(&m_drivelineMass);

    m_vehicleMass.reset();
    m_vehicleMass.m = 1.0;
    m_vehicleMass.I = 1.0;
    m_system->addRigidBody(&m_vehicleMass);

    for (int i = 0; i < cylinderCount; ++i) {
        Piston *piston = m_engine->getPiston(i);
        ConnectingRod *connectingRod = piston->getRod();

        CylinderBank *bank = piston->getCylinderBank();
        const double dx = std::cos(bank->getAngle() + constants::pi / 2);
        const double dy = std::sin(bank->getAngle() + constants::pi / 2);

        m_cylinderWallConstraints[i].setBody(&piston->m_body);
        m_cylinderWallConstraints[i].m_dx = dx;
        m_cylinderWallConstraints[i].m_dy = dy;
        m_cylinderWallConstraints[i].m_local_x = 0.0;
        m_cylinderWallConstraints[i].m_local_y = piston->getWristPinLocation();
        m_cylinderWallConstraints[i].m_p0_x = bank->getX();
        m_cylinderWallConstraints[i].m_p0_y = bank->getY();
        m_cylinderWallConstraints[i].m_ks = ks;
        m_cylinderWallConstraints[i].m_kd = kd;

        piston->setCylinderConstraint(&m_cylinderWallConstraints[i]);

        m_linkConstraints[i * 2 + 0].setBody1(&connectingRod->m_body);
        m_linkConstraints[i * 2 + 0].setBody2(&piston->m_body);
        m_linkConstraints[i * 2 + 0]
            .setLocalPosition1(0.0, connectingRod->getLittleEndLocal());
        m_linkConstraints[i * 2 + 0].setLocalPosition2(0.0, piston->getWristPinLocation());
        m_linkConstraints[i * 2 + 0].m_ks = ks;
        m_linkConstraints[i * 2 + 0].m_kd = kd;

        double journal_x = 0.0, journal_y = 0.0;
        if (connectingRod->getMasterRod() == nullptr) {
            Crankshaft *crankshaft = connectingRod->getCrankshaft();
            crankshaft->getRodJournalPositionLocal(
                connectingRod->getJournal(),
                &journal_x,
                &journal_y);
            m_linkConstraints[i * 2 + 1].setBody2(&crankshaft->m_body);
        }
        else {
            connectingRod->getMasterRod()->getRodJournalPositionLocal(
                connectingRod->getJournal(),
                &journal_x,
                &journal_y);
            m_linkConstraints[i * 2 + 1].setBody2(&connectingRod->getMasterRod()->m_body);
        }

        m_linkConstraints[i * 2 + 1].setBody1(&connectingRod->m_body);
        m_linkConstraints[i * 2 + 1]
            .setLocalPosition1(0.0, connectingRod->getBigEndLocal());
        m_linkConstraints[i * 2 + 1]
            .setLocalPosition2(journal_x, journal_y);
        m_linkConstraints[i * 2 + 1].m_ks = ks;
        m_linkConstraints[i * 2 + 0].m_kd = kd;

        piston->m_body.m = piston->getMass();
        piston->m_body.I = 1.0;

        connectingRod->m_body.m = connectingRod->getMass();
        connectingRod->m_body.I = connectingRod->getMomentOfInertia();

        m_system->addRigidBody(&piston->m_body);
        m_system->addRigidBody(&connectingRod->m_body);
        m_system->addConstraint(&m_linkConstraints[i * 2 + 0]);
        m_system->addConstraint(&m_linkConstraints[i * 2 + 1]);
        m_system->addConstraint(&m_cylinderWallConstraints[i]);
        m_system->addForceGenerator(m_engine->getChamber(i));
    }

    m_dyno.connectCrankshaft(m_engine->getOutputCrankshaft());
    m_system->addConstraint(&m_dyno);

    m_starterMotor.connectCrankshaft(m_engine->getOutputCrankshaft());
    m_starterMotor.m_maxTorque = m_engine->getStarterTorque();
    m_starterMotor.m_rotationSpeed = -m_engine->getStarterSpeed();
    m_system->addConstraint(&m_starterMotor);

    placeAndInitialize();
    initializeSynthesizer();

    // Load per-turbocharger sound samples (if configured). Missing files
    // fall back to the generated turbo sounds.
    for (int i = 0; i < m_engine->getTurbochargerCount()
        && i < TurboAudioSynthesizer::MaxChannels; ++i)
    {
        Turbocharger *turbo = m_engine->getTurbocharger(i);
        if (turbo == nullptr || !turbo->isEnabled()) continue;

        loadTurboSample(
            synthesizer(), i, TurboAudioSynthesizer::SampleSlotSurge,
            turbo->getParameters().surgeSound);
        loadTurboSample(
            synthesizer(), i, TurboAudioSynthesizer::SampleSlotBlowOff,
            turbo->getParameters().blowOffSound);
    }

    // Load custom pops & burbles audio. With nothing configured, load the
    // whole backfire library and let the pops layer pick the clips whose
    // character matches this engine (redline, bore, stroke, cylinders).
    // Procedural pops are used if no files are found at all.
    std::string popsSound = m_engine->getInitialPopsSound();
    if (popsSound.empty()) {
        if (loadPopsSounds(synthesizer(), "turbo/backfire-sounds")) {
            double bore = 0.0;
            double stroke = 0.0;
            const int cylinderCount = m_engine->getCylinderCount();
            if (cylinderCount > 0) {
                CylinderBank *bank = m_engine->getPiston(0)->getCylinderBank();
                bore = bank->getBore();
                stroke = 2.0 * m_engine->getCrankshaft(0)->getThrow();
            }
            synthesizer().selectPopsPoolForEngine(
                units::toRpm(m_engine->getRedline()),
                bore, stroke, cylinderCount);
        }
    }
    else {
        loadPopsSounds(synthesizer(), popsSound);
    }

    std::string twoStepSound = m_engine->getInitialTwoStepSound();
    if (twoStepSound.empty()) {
        twoStepSound = "turbo/backfire-sounds/unused/assetto corsa/apps/python/"
            "BackfireAndLaunchControlSoundModByLiamoxo/Sounds/Generic 2 Step Sounds";
    }
    loadTwoStepSounds(synthesizer(), twoStepSound);
}

double PistonEngineSimulator::getAverageOutputSignal() const {
    double sum = 0.0;
    for (int i = 0; i < m_engine->getExhaustSystemCount(); ++i) {
        sum += m_engine->getExhaustSystem(i)->getSystem()->pressure();
    }

    return sum / m_engine->getExhaustSystemCount();
}

void PistonEngineSimulator::placeAndInitialize() {
    const int cylinderCount = m_engine->getCylinderCount();
    for (int i = 0; i < cylinderCount; ++i) {
        ConnectingRod *rod = m_engine->getConnectingRod(i);

        if (rod->getRodJournalCount() != 0) {
            placeCylinder(i);
        }
    }

    for (int i = 0; i < cylinderCount; ++i) {
        placeCylinder(i);
    }

    for (int i = 0; i < cylinderCount; ++i) {
        m_engine->getChamber(i)->m_system.initialize(
            units::pressure(1.0, units::atm),
            m_engine->getChamber(i)->getVolume(),
            units::celcius(25.0)
        );

        Piston *piston = m_engine->getChamber(i)->getPiston();
        CylinderHead *head = m_engine->getChamber(i)->getCylinderHead();
        ExhaustSystem *exhaust = head->getExhaustSystem(piston->getCylinderIndex());
        const double exhaustLength =
            head->getHeaderPrimaryLength(piston->getCylinderIndex())
            + exhaust->getLength();
        const double speedOfSound = 343.0 * units::m / units::sec;
        const double delay = exhaustLength / speedOfSound;
        m_delayFilters[i].initialize(delay, 10000.0);
    }

    m_engine->getIgnitionModule()->reset();

    m_exhaustFlowStagingBuffer = new double[m_engine->getExhaustSystemCount()];
}

void PistonEngineSimulator::placeCylinder(int i) {
    ConnectingRod *rod = m_engine->getConnectingRod(i);
    Piston *piston = m_engine->getPiston(i);
    CylinderBank *bank = piston->getCylinderBank();

    double p_x, p_y;
    if (rod->getMasterRod() != nullptr) {
        rod->getMasterRod()->getRodJournalPositionGlobal(rod->getJournal(), &p_x, &p_y);
    }
    else {
        rod->getCrankshaft()->getRodJournalPositionGlobal(rod->getJournal(), &p_x, &p_y);
    }

    // (bank->m_x + bank->m_dx * s - p_x)^2 + (bank->m_y + bank->m_dy * s - p_y)^2 = (rod->m_length)^2
    const double a = bank->getDx() * bank->getDx() + bank->getDy() * bank->getDy();
    const double b = -2 * bank->getDx() * (p_x - bank->getX()) - 2 * bank->getDy() * (p_y - bank->getY());
    const double c =
        (p_x - bank->getX()) * (p_x - bank->getX())
        + (p_y - bank->getY()) * (p_y - bank->getY())
        - rod->getLength() * rod->getLength();

    const double det = b * b - 4 * a * c;
    if (det < 0) return;

    const double sqrt_det = std::sqrt(det);
    const double s0 = (-b + sqrt_det) / (2 * a);
    const double s1 = (-b - sqrt_det) / (2 * a);

    const double s = std::max(s0, s1);
    if (s < 0) return;

    const double e_x = s * bank->getDx() + bank->getX();
    const double e_y = s * bank->getDy() + bank->getY();

    const double theta = ((e_y - p_y) > 0)
        ? std::acos((e_x - p_x) / rod->getLength())
        : 2 * constants::pi - std::acos((e_x - p_x) / rod->getLength());
    rod->m_body.theta = theta - constants::pi / 2;

    double cl_x, cl_y;
    rod->m_body.localToWorld(0, rod->getBigEndLocal(), &cl_x, &cl_y);
    rod->m_body.p_x += p_x - cl_x;
    rod->m_body.p_y += p_y - cl_y;

    piston->m_body.p_x = e_x;
    piston->m_body.p_y = e_y;
    piston->m_body.theta = bank->getAngle() + constants::pi;
}

void PistonEngineSimulator::updateDriverAssists(double dt) {
    // Traction control: while the tires spin (the driveline is sliding on the
    // grip limit), cut engine torque by dropping sparks - the throttle plate
    // is not touched (full throttle stays full throttle, like a real car's
    // TC). Strength: traction_control (0 = off, 0.5 = half, 1 = full).
    if (m_engine == nullptr || m_vehicle == nullptr) return;

    const double tc = std::fmin(1.0, std::fmax(0.0, m_vehicle->getTractionControl()));
    if (tc <= 0.0) {
        m_tractionCut = 0.0;
        m_engine->setTractionCut(0.0);
        return;
    }

    const bool slipping = m_drivelineConstraint.isSlipping();
    if (slipping) {
        m_tcHoldTimer = 0.06; // keep the cut latched briefly after a slip
    }
    else if (m_tcHoldTimer > 0.0) {
        m_tcHoldTimer -= dt;
    }

    double target = 0.0;
    if (slipping || m_tcHoldTimer > 0.0) {
        // Size the cut by how fast the tires are spinning (slip speed in the
        // driveline frame, rad/s): a small slip gets a small cut, a big one
        // the full strength - the launch stays close to the traction limit
        // instead of bang-bang full cuts. 4 rad/s counts as full slip.
        const double slipSpeed =
            std::fabs(m_drivelineConstraint.getSlipSpeed());
        const double severity = std::fmin(1.0, slipSpeed / 4.0);
        target = tc * (0.15 + 0.85 * severity);
    }

    const double tau = slipping ? 0.02 : 0.08; // cut fast, recover quickly
    m_tractionCut += (target - m_tractionCut) * (dt / (tau + dt));
    m_engine->setTractionCut(m_tractionCut);
}

void PistonEngineSimulator::simulateStep_() {
    // Belt-driven superchargers take torque from the output crankshaft, so
    // add the drive torque to the crankshaft friction so the engine has to
    // work against it (it shows up as a loss on the dyno and slows the revs).
    if (m_crankshaftFrictionConstraints != nullptr) {
        const double friction = m_engine->getCrankshaft(0)->getFrictionTorque()
            + m_engine->getTurboDriveTorque();
        m_crankshaftFrictionConstraints[0].m_minTorque = -friction;
        m_crankshaftFrictionConstraints[0].m_maxTorque = friction;
    }

    const double timestep = getTimestep();
    IgnitionModule *im = m_engine->getIgnitionModule();
    im->update(timestep);

    const int cylinderCount = m_engine->getCylinderCount();
    for (int i = 0; i < cylinderCount; ++i) {
        if (im->getIgnitionEvent(i)) {
            m_engine->getChamber(i)->ignite();
        }

        m_engine->getChamber(i)->update(timestep);
    }

    for (int i = 0; i < cylinderCount; ++i) {
        m_engine->getChamber(i)->resetLastTimestepExhaustFlow();
        m_engine->getChamber(i)->resetLastTimestepIntakeFlow();
    }

    const int exhaustSystemCount = m_engine->getExhaustSystemCount();
    const int intakeCount = m_engine->getIntakeCount();
    const double fluidTimestep = timestep / m_fluidSimulationSteps;
    for (int i = 0; i < m_fluidSimulationSteps; ++i) {
        for (int j = 0; j < exhaustSystemCount; ++j) {
            m_engine->getExhaustSystem(j)->process(fluidTimestep);
        }

        for (int j = 0; j < intakeCount; ++j) {
            m_engine->getIntake(j)->process(fluidTimestep);
            m_engine->getIntake(j)->m_flowRate += m_engine->getIntake(j)->m_flow;
        }

        for (int j = 0; j < cylinderCount; ++j) {
            m_engine->getChamber(j)->flow(fluidTimestep);
        }
    }

    im->resetIgnitionEvents();
}

double PistonEngineSimulator::getTotalExhaustFlow() const {
    double totalFlow = 0.0;
    for (int i = 0; i < m_engine->getCylinderCount(); ++i) {
        totalFlow += m_engine->getChamber(i)->getLastTimestepExhaustFlow();
    }

    return totalFlow;
}

void PistonEngineSimulator::endFrame() {
    Simulator::endFrame();

    if (m_engine == nullptr) {
        return;
    }

    const double frameTimestep = simulationSteps() * getTimestep();
    const int cylinderCount = m_engine->getCylinderCount();
    for (int i = 0; i < m_engine->getIntakeCount(); ++i) {
        m_engine->getIntake(i)->m_flowRate /= frameTimestep;
    }
}

void PistonEngineSimulator::destroy() {
    if (m_system != nullptr) m_system->reset();

    if (m_crankConstraints != nullptr) delete[] m_crankConstraints;
    if (m_cylinderWallConstraints != nullptr) delete[] m_cylinderWallConstraints;
    if (m_linkConstraints != nullptr) delete[] m_linkConstraints;
    if (m_crankshaftFrictionConstraints != nullptr) delete[] m_crankshaftFrictionConstraints;
    if (m_exhaustFlowStagingBuffer != nullptr) delete[] m_exhaustFlowStagingBuffer;
    if (m_system != nullptr) delete m_system;
    if (m_delayFilters != nullptr) delete[] m_delayFilters;

    m_crankConstraints = nullptr;
    m_cylinderWallConstraints = nullptr;
    m_linkConstraints = nullptr;
    m_crankshaftFrictionConstraints = nullptr;
    m_exhaustFlowStagingBuffer = nullptr;
    m_system = nullptr;

    m_vehicle = nullptr;
    m_transmission = nullptr;
    m_engine = nullptr;
    m_delayFilters = nullptr;
}

void PistonEngineSimulator::writeToSynthesizer() {
    const int exhaustSystemCount = m_engine->getExhaustSystemCount();
    for (int i = 0; i < exhaustSystemCount; ++i) {
        m_exhaustFlowStagingBuffer[i] = 0;
    }

    const double attenuation = std::min(std::abs(filteredEngineSpeed()), 40.0) / 40.0;
    const double attenuation_3 = attenuation * attenuation * attenuation;

    // Scratch for the last exhaust valve lift per cylinder. Sized for any
    // engine: engines with more than 8 cylinders (V10 / V12 / radial 9 demos)
    // used to write past the old 8-entry array and crash (v1.8.0 fix).
    static constexpr int MaxCylinderScratch = 64;
    static double lastValveLift[MaxCylinderScratch] = {};

    const double timestep = getTimestep();
    const int cylinderCount = m_engine->getCylinderCount();
    for (int i = 0; i < cylinderCount; ++i) {
        Piston *piston = m_engine->getPiston(i);
        CylinderBank *bank = piston->getCylinderBank();
        CylinderHead *head = m_engine->getHead(bank->getIndex());
        ExhaustSystem *exhaust = head->getExhaustSystem(piston->getCylinderIndex());
        CombustionChamber *chamber = m_engine->getChamber(i);

        const double exhaustLength =
            head->getHeaderPrimaryLength(piston->getCylinderIndex())
            + exhaust->getLength();

        double exhaustFlow =
            attenuation_3 * 1600 * (
                1.0 * (chamber->m_exhaustRunnerAndPrimary.pressure() - units::pressure(1.0, units::atm))
                + 0.1 * chamber->m_exhaustRunnerAndPrimary.dynamicPressure(1.0, 0.0)
                + 0.1 * chamber->m_exhaustRunnerAndPrimary.dynamicPressure(-1.0, 0.0));

        if (i < MaxCylinderScratch) {
            lastValveLift[i] = head->exhaustValveLift(piston->getCylinderIndex());
        }

        const double delayedExhaustPulse =
            m_delayFilters[i].fast_f(exhaustFlow);

        ExhaustSystem *exhaustSystem = head->getExhaustSystem(piston->getCylinderIndex());
        m_exhaustFlowStagingBuffer[exhaustSystem->getIndex()] +=
            head->getSoundAttenuation(piston->getCylinderIndex())
            * (exhaustSystem->getAudioVolume() * delayedExhaustPulse / cylinderCount)
            * (1 / (exhaustLength * exhaustLength));
    }

    synthesizer().writeInput(m_exhaustFlowStagingBuffer);

    // Feed the turbocharger audio state into the synthesizer
    TurboAudioSynthesizer::ChannelParameters turboChannels[TurboAudioSynthesizer::MaxChannels];
    const int turboCount = std::min(
        m_engine->getTurbochargerCount(), TurboAudioSynthesizer::MaxChannels);
    const double throttleOpenness = 1.0 - m_engine->getThrottle();
    double totalBoost = 0.0;

    for (int i = 0; i < turboCount; ++i) {
        Turbocharger *turbo = m_engine->getTurbocharger(i);
        TurboAudioSynthesizer::ChannelParameters &channel = turboChannels[i];

        if (turbo == nullptr || !turbo->isEnabled()) {
            channel = TurboAudioSynthesizer::ChannelParameters{};
            continue;
        }

        const Turbocharger::Parameters &p = turbo->getParameters();
        totalBoost += turbo->getBoost();

        channel.active = true;
        channel.spool = (float)turbo->getSpool();
        channel.shaftSpeed = (float)turbo->getShaftSpeed();
        channel.throttleOpenness = (float)throttleOpenness;
        channel.bladeCount = (float)p.compressorBladeCount;
        channel.superchargerType = (float)p.superchargerType;

        channel.whistleVolume = (float)p.whistleVolume;
        // Belt-driven superchargers do not compressor-surge (they use a
        // bypass valve instead) - keep the flutter layer silent for them.
        channel.surgeVolume =
            (p.superchargerType > 0) ? 0.0f : (float)p.surgeVolume;
        channel.whooshVolume = (float)p.compressorWhooshVolume;
        channel.rushVolume = (float)p.turbineRushVolume;
        channel.bearingVolume = (float)p.bearingVolume;
        channel.bladePassVolume = (float)p.bladePassVolume;
        channel.wastegateVolume = (float)p.wastegateVolume;
        channel.blowOffVolume = (float)p.blowOffVolume;
        // v1.8.0: the blow-off "psshh" only plays when a blow-off valve is
        // actually fitted (blow_off_valve > 0); without one the lift-off
        // gives the compressor surge flutter instead.
        channel.blowOffAvailable = (p.blowOffValve > 0.0) ? 1.0f : 0.0f;

        channel.audioVolume = (float)p.audioVolume;
        channel.spoolVolume = (float)p.spoolVolume;
        channel.flutterVolume = (float)p.flutterVolume;

        channel.whistleMinFrequency = (float)p.whistleMinFrequency;
        channel.whistleMaxFrequency = (float)p.whistleMaxFrequency;
        channel.whistlePitchScale = (float)p.whistlePitchScale;
        channel.surgeFrequency = (float)p.surgeFrequency;
        channel.surgeDecayTime = (float)p.surgeDecayTime;
        channel.surgeMinSpeed = (float)p.surgeSoundMinSpeed;
        channel.wastegateExternal = p.externalWastegate ? 1.0f : 0.0f;
        channel.surgeThreshold = (float)p.surgeThreshold;
        channel.surgeStrength = (float)p.surgeStrength;
    }

    synthesizer().setTurboAudio(turboChannels, turboCount);

    // Exhaust pops & burbles: feed the engine state
    ExhaustPops::Parameters popsParams;
    popsParams.rpm = (float)m_engine->getRpm();
    popsParams.throttleOpenness = (float)throttleOpenness;
    popsParams.boost = (float)totalBoost;
    popsParams.volume = (float)m_engine->getInitialPopsVolume();
    popsParams.twoStepVolume = (float)m_engine->getInitialTwoStepVolume();

    // The 2-step loop plays while the [L] launch limiter is bouncing.
    IgnitionModule *ignition = m_engine->getIgnitionModule();
    popsParams.twoStep = ignition != nullptr && ignition->m_twoStepActive
        && m_engine->getRpm() > units::toRpm(ignition->getTwoStepRpm()) * 0.92;

    synthesizer().setPopsParameters(popsParams);
}
