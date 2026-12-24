#include "../include/turbocharger_object.h"

#include "../include/engine_sim_application.h"
#include "../include/simulator.h"
#include "../include/cylinder_bank.h"
#include "../include/cylinder_head.h"
#include "../include/ui_utilities.h"

#include <algorithm>
#include <chrono>
#include <cmath>

TurbochargerObject::TurbochargerObject() {
    m_turbocharger = nullptr;
    m_engine = nullptr;
    m_index = 0;
    m_flameLevel = 0.0f;
    m_flameTime = 0.0f;
    m_lastGeometryTime = 0.0;
    m_stackTopX = 0.0f;
    m_stackTopY = 0.0f;
    m_stackTopWidth = 0.0f;
    m_entryDirX = 0.0f;
    m_entryDirY = 1.0f;
    m_flameAngle = 0.0f;
}

TurbochargerObject::~TurbochargerObject() {
    /* void */
}

void TurbochargerObject::generateGeometry() {
    GeometryGenerator *gen = m_app->getGeometryGenerator();

    updateFlameState();

    int superchargerType = 0;
    if (m_turbocharger != nullptr) {
        superchargerType = m_turbocharger->getParameters().superchargerType;
    }

    if (superchargerType == 1 || superchargerType == 2) {
        generateRotorBlowerGeometry(superchargerType);
        return;
    }
    if (superchargerType == 3) {
        generateCentrifugalGeometry();
        return;
    }

    // Exhaust routing first: the turbine housing's inlet (volute gap and
    // flange) is built where the exhaust pipes come in.
    generateExhaustGeometry();
    generateTurbineHousingGeometry();

    // Spinning turbine wheel. The blade count comes from the turbocharger's
    // compressor_blade_count parameter; the blades are swept slightly so the
    // wheel reads as a turbine rather than a spoked wheel.
    int bladeCount = 9;
    if (m_turbocharger != nullptr) {
        bladeCount = m_turbocharger->getParameters().compressorBladeCount;
    }
    if (bladeCount < 3) bladeCount = 3;
    if (bladeCount > 16) bladeCount = 16;

    GeometryGenerator::Line2dParameters lineParams;
    lineParams.lineWidth = 0.075f;
    gen->startShape();
    for (int i = 0; i < bladeCount; ++i) {
        const float angle = i * (2.0f * 3.14159265f / (float)bladeCount);
        constexpr float swirl = 0.30f;
        // Blades reach almost to the centre (the small hub circle covers
        // their inner ends), so the wheel reads as long blades spinning on
        // a small white centre.
        lineParams.x0 = std::cos(angle) * 0.08f;
        lineParams.y0 = std::sin(angle) * 0.08f;
        lineParams.x1 = std::cos(angle + swirl) * 0.82f;
        lineParams.y1 = std::sin(angle + swirl) * 0.82f;
        gen->generateLine2d(lineParams);
    }
    gen->endShape(&m_blades);

    // Small centre hub (drawn white, see render)
    GeometryGenerator::Circle2dParameters circleParams;
    circleParams.radius = 0.115f;
    circleParams.maxEdgeLength = 0.06f;
    gen->startShape();
    gen->generateCircle2d(circleParams);
    gen->endShape(&m_hub);

    // Crackle flames at the mouth of the stack
    generateFlameGeometry();
}

void TurbochargerObject::generateRotorBlowerGeometry(int type) {
    GeometryGenerator *gen = m_app->getGeometryGenerator();

    // Capsule-shaped casing: two end arcs joined by straight top and bottom
    // walls (the classic roots / screw blower cross-section). The rotor
    // centers sit close enough together that the lobes reach past the center
    // line and interlock, like a real blower's meshing rotors.
    const float rotorMax = 0.46f;    // maximum reach of a rotor lobe
    const float rotorCenter = 0.36f; // rotor center offset from the middle
    const float casingR = 0.53f;     // casing radius around each rotor center

    GeometryGenerator::Ring2dParameters arcParams;
    arcParams.maxEdgeLength = 0.10f;
    arcParams.innerRadius = casingR - 0.045f;
    arcParams.outerRadius = casingR + 0.045f;

    gen->startShape();
    arcParams.center_x = -rotorCenter; arcParams.center_y = 0.0f;
    arcParams.startAngle = 0.5f * 3.14159265f;
    arcParams.endAngle = 1.5f * 3.14159265f;
    gen->generateRing2d(arcParams);
    arcParams.center_x = rotorCenter;
    arcParams.startAngle = -0.5f * 3.14159265f;
    arcParams.endAngle = 0.5f * 3.14159265f;
    gen->generateRing2d(arcParams);

    GeometryGenerator::Line2dParameters lineParams;
    lineParams.lineWidth = 0.09f;
    lineParams.x0 = -rotorCenter; lineParams.y0 = casingR;
    lineParams.x1 = rotorCenter; lineParams.y1 = casingR;
    gen->generateLine2d(lineParams);
    lineParams.x0 = -rotorCenter; lineParams.y0 = -casingR;
    lineParams.x1 = rotorCenter; lineParams.y1 = -casingR;
    gen->generateLine2d(lineParams);
    gen->endShape(&m_housing);

    // One rotor, built from curved, tapered lobes: each lobe is a chain of
    // circles along a spiral (the twisted "screw" look). Roots has two lobes
    // with a gentler curve, the twin-screw three with a stronger helix. Both
    // reach exactly `rotorMax`.
    const int lobeCount = (type == 1) ? 2 : 3;
    const float sweep = (type == 1) ? 0.85f : 1.05f;
    const int segments = 7;
    const float lobeRadius0 = (type == 1) ? 0.12f : 0.11f;
    const float lobeRadius1 = (type == 1) ? 0.19f : 0.16f;
    const float lobeDist0 = 0.10f;
    const float lobeDist1 = rotorMax - lobeRadius1;

    GeometryGenerator::Circle2dParameters circleParams;
    circleParams.maxEdgeLength = 0.08f;

    gen->startShape();
    for (int i = 0; i < lobeCount; ++i) {
        const float baseAngle =
            1.5707963f + i * (6.2831853f / (float)lobeCount);
        for (int s = 0; s < segments; ++s) {
            const float t = s / (float)(segments - 1); // inner -> outer
            circleParams.radius = lobeRadius0 + (lobeRadius1 - lobeRadius0) * t;
            const float distance = lobeDist0 + (lobeDist1 - lobeDist0) * t;
            const float angle = baseAngle + sweep * t;
            circleParams.center_x = std::cos(angle) * distance;
            circleParams.center_y = std::sin(angle) * distance;
            gen->generateCircle2d(circleParams);
        }
    }
    gen->endShape(&m_blades);

    // Rotor hub dots (static)
    circleParams.radius = 0.07f;
    circleParams.center_y = 0.0f;
    gen->startShape();
    circleParams.center_x = -rotorCenter;
    gen->generateCircle2d(circleParams);
    circleParams.center_x = rotorCenter;
    gen->generateCircle2d(circleParams);
    gen->endShape(&m_hub);
}

void TurbochargerObject::generateCentrifugalGeometry() {
    GeometryGenerator *gen = m_app->getGeometryGenerator();

    // Open volute (snail-like housing - not a full ring) plus inlet ring
    GeometryGenerator::Ring2dParameters ringParams;
    ringParams.innerRadius = 0.84f;
    ringParams.outerRadius = 1.0f;
    ringParams.maxEdgeLength = 0.10f;
    ringParams.startAngle = -0.30f * 3.14159265f;
    ringParams.endAngle = 1.55f * 3.14159265f;
    gen->startShape();
    gen->generateRing2d(ringParams);

    GeometryGenerator::Ring2dParameters inletParams;
    inletParams.innerRadius = 0.20f;
    inletParams.outerRadius = 0.28f;
    inletParams.maxEdgeLength = 0.10f;
    gen->generateRing2d(inletParams);

    // Discharge duct stubs projecting from the volute opening
    GeometryGenerator::Line2dParameters ductParams;
    ductParams.lineWidth = 0.07f;
    ductParams.x0 = 0.145f; ductParams.y0 = -0.919f;
    ductParams.x1 = 0.156f; ductParams.y1 = -0.988f;
    gen->generateLine2d(ductParams);
    ductParams.x0 = 0.547f; ductParams.y0 = -0.752f;
    ductParams.x1 = 0.588f; ductParams.y1 = -0.809f;
    gen->generateLine2d(ductParams);
    gen->endShape(&m_housing);

    // Backward-curved impeller wheel (opposite sweep to the turbo wheel)
    int bladeCount = 12;
    if (m_turbocharger != nullptr) {
        bladeCount = m_turbocharger->getParameters().compressorBladeCount;
    }
    if (bladeCount < 3) bladeCount = 3;
    if (bladeCount > 16) bladeCount = 16;

    GeometryGenerator::Line2dParameters lineParams;
    lineParams.lineWidth = 0.075f;
    gen->startShape();
    for (int i = 0; i < bladeCount; ++i) {
        const float angle = i * (6.2831853f / (float)bladeCount);
        const float backSweep = -0.55f;
        // Long impeller blades reaching almost to the centre hub.
        lineParams.x0 = std::cos(angle) * 0.08f;
        lineParams.y0 = std::sin(angle) * 0.08f;
        lineParams.x1 = std::cos(angle + backSweep) * 0.80f;
        lineParams.y1 = std::sin(angle + backSweep) * 0.80f;
        gen->generateLine2d(lineParams);
    }
    gen->endShape(&m_blades);

    GeometryGenerator::Circle2dParameters circleParams;
    circleParams.radius = 0.095f;
    circleParams.maxEdgeLength = 0.06f;
    gen->startShape();
    gen->generateCircle2d(circleParams);
    gen->endShape(&m_hub);
}

void TurbochargerObject::getTurboPlacement(
    float *centerX, float *centerY, float *radius) const
{
    // Position the turbo relative to the output crankshaft. An explicit
    // position_x/position_y in the turbocharger parameters overrides the
    // default two-column grid layout (both zero = automatic placement).
    const Turbocharger::Parameters &turboParams = m_turbocharger->getParameters();

    double offsetX;
    double offsetY;
    if (turboParams.positionX != 0.0 || turboParams.positionY != 0.0) {
        offsetX = turboParams.positionX;
        offsetY = turboParams.positionY;
    }
    else {
        const int column = m_index % 2;
        const int row = m_index / 2;
        offsetX = units::distance(4.5 + 3.2 * column, units::inch);
        offsetY = units::distance(2.5 + 2.9 * row, units::inch);
    }

    *centerX = (float)(m_engine->getCrankshaft(0)->getPosX() + offsetX);
    *centerY = (float)(m_engine->getCrankshaft(0)->getPosY() + offsetY);

    // Purely cosmetic size: visual_scale multiplies the default 1.5 inch
    // radius (3 inch diameter). Clamped so the graphic stays sane.
    const double visualScale =
        std::fmin(4.0, std::fmax(0.25, turboParams.visualScale));
    *radius = (float)(units::distance(1.5, units::inch) * visualScale);
}

void TurbochargerObject::updateFlameState() {
    // The flame animation runs off the geometry pass (once per frame).
    const double now = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    double dt = now - m_lastGeometryTime;
    m_lastGeometryTime = now;
    if (dt < 0.0 || dt > 0.25) dt = 0.016; // first frame / hiccup

    // Crackle loudness comes from the pops layer (audio thread).
    float activity = 0.0f;
    if (m_app != nullptr) {
        Simulator *simulator = m_app->getSimulator();
        if (simulator != nullptr) {
            activity = simulator->synthesizer().m_pops.getActivity();
        }
    }

    const float dtf = (float)dt;
    // Quick attack, slower release: each pop flares up then dies away.
    const float alpha = (activity > m_flameLevel)
        ? dtf / (0.02f + dtf)
        : dtf / (0.22f + dtf);
    m_flameLevel += (activity - m_flameLevel) * alpha;
    if (m_flameLevel < 0.004f) m_flameLevel = 0.0f;
    m_flameTime += dtf;
}

void TurbochargerObject::generateExhaustGeometry() {
    GeometryGenerator *gen = m_app->getGeometryGenerator();
    if (m_engine == nullptr) return;

    float cx, cy, radius;
    getTurboPlacement(&cx, &cy, &radius);

    const Turbocharger::Parameters &turboParams =
        m_turbocharger->getParameters();

    // Exhaust port size: bigger exhaust ports (the head's exhaust runner
    // cross-section area) give thicker pipes. 1.0 = a typical ~1.4 inch port.
    auto portFlow = [&](int bankIndex) -> float {
        if (bankIndex < 0 || bankIndex >= m_engine->getCylinderBankCount()) {
            return 1.0f;
        }
        CylinderHead *head = m_engine->getHead(bankIndex);
        if (head == nullptr) return 1.0f;
        const double area = head->getExhaustRunnerCrossSectionArea();
        if (area <= 1E-8) return 1.0f;
        const float diameter = 2.0f * (float)std::sqrt(area / constants::pi);
        return std::fmin(1.6f, std::fmax(0.65f, diameter / 0.0355f));
    };

    // ---- Exhaust anchors (the engine end of the pipes) -------------------
    // Automatic: one anchor on the exhaust side of every cylinder bank's
    // head, so all banks feed the turbine (both heads on a flat-four or a V
    // engine). Manual: exhaust_x / exhaust_y put a single anchor at a fixed
    // point. Recomputed every frame, so it follows position_x/position_y.
    constexpr int MaxAnchors = 8;
    float anchorX[MaxAnchors], anchorY[MaxAnchors];
    float outX[MaxAnchors], outY[MaxAnchors];
    float flow[MaxAnchors];
    int anchorCount = 0;

    const bool manual =
        (turboParams.exhaustX != 0.0 || turboParams.exhaustY != 0.0);
    if (manual) {
        anchorCount = 1;
        anchorX[0] = (float)(m_engine->getCrankshaft(0)->getPosX()
            + turboParams.exhaustX);
        anchorY[0] = (float)(m_engine->getCrankshaft(0)->getPosY()
            + turboParams.exhaustY);
        outX[0] = 1.0f;
        outY[0] = 0.0f;
        flow[0] = portFlow(0);
    }
    else {
        const int bankCount = m_engine->getCylinderBankCount();
        for (int b = 0; b < bankCount && anchorCount < MaxAnchors; ++b) {
            CylinderBank *bank = m_engine->getCylinderBank(b);
            if (bank == nullptr) continue;

            const double bore = bank->getBore();
            const double ax = bank->getDx(); // cylinder axis (unit vector)
            const double ay = bank->getDy();
            const double sx = -ay;           // in-plane, across the bank
            const double sy = ax;

            // Approximate the top of the cylinder head.
            double chamberHeight = 0.0;
            CylinderHead *head = m_engine->getHead(b);
            const double boreArea = constants::pi * bore * bore / 4.0;
            if (head != nullptr && boreArea > 1E-9) {
                chamberHeight = head->getCombustionChamberVolume() / boreArea;
            }
            double topX, topY;
            bank->getPositionAboveDeck(
                chamberHeight + 0.35 * bore, &topX, &topY);

            // Put the port on whichever side of the head faces the turbo.
            const double sideSign =
                ((cx - topX) * sx + (cy - topY) * sy >= 0.0) ? 1.0 : -1.0;

            anchorX[anchorCount] = (float)(topX + sideSign * sx * bore * 0.60);
            anchorY[anchorCount] = (float)(topY + sideSign * sy * bore * 0.60);
            outX[anchorCount] = (float)(sideSign * sx);
            outY[anchorCount] = (float)(sideSign * sy);
            flow[anchorCount] = portFlow(b);
            ++anchorCount;
        }
    }

    if (anchorCount == 0) {
        anchorCount = 1;
        anchorX[0] = cx;
        anchorY[0] = cy + radius * 2.2f;
        outX[0] = 0.0f;
        outY[0] = 1.0f;
        flow[0] = 1.0f;
    }

    // Direction of the turbine inlet: toward the exhaust anchors (capped so
    // the inlet stays below the stack on top of the turbo).
    float avgX = 0.0f, avgY = 0.0f;
    for (int i = 0; i < anchorCount; ++i) {
        avgX += anchorX[i];
        avgY += anchorY[i];
    }
    avgX /= (float)anchorCount;
    avgY /= (float)anchorCount;

    float dirX = avgX - cx;
    float dirY = avgY - cy;
    const float anchorDist = std::sqrt(dirX * dirX + dirY * dirY);
    if (anchorDist < 1E-4f) {
        dirX = 0.0f;
        dirY = 1.0f;
    }
    else {
        dirX /= anchorDist;
        dirY /= anchorDist;
    }

    constexpr float maxElevation = 0.55f; // sin(~33 deg)
    if (dirY > maxElevation) {
        dirY = maxElevation;
        dirX = (avgX - cx >= 0.0f) ? 1.0f : -1.0f;
        const float l = std::sqrt(dirX * dirX + dirY * dirY);
        dirX /= l;
        dirY /= l;
    }

    m_entryDirX = dirX;
    m_entryDirY = dirY;

    // The pipes end at the turbine's inlet flange (drawn with the housing).
    const float endX = cx + dirX * radius * 1.0f;
    const float endY = cy + dirY * radius * 1.0f;

    // Manual anchor: an explicit exhaust_angle sets the direction the pipe
    // leaves it, otherwise it leaves heading toward the turbo.
    if (manual) {
        if (!std::isnan(turboParams.exhaustAngle)) {
            outX[0] = (float)std::cos(turboParams.exhaustAngle);
            outY[0] = (float)std::sin(turboParams.exhaustAngle);
        }
        else {
            const float tx = endX - anchorX[0];
            const float ty = endY - anchorY[0];
            const float l = std::sqrt(tx * tx + ty * ty);
            outX[0] = (l > 1E-6f) ? tx / l : 1.0f;
            outY[0] = (l > 1E-6f) ? ty / l : 0.0f;
        }
    }

    // ---- Exhaust pipes: one cubic curve per anchor into the inlet --------
    // Each pipe leaves its head sideways (outward), sweeps in and enters the
    // turbine radially; pipes from several banks merge at the inlet flange.
    // The width follows the turbo's radius and the exhaust port size.
    GeometryGenerator::PathParameters params;
    constexpr int sampleCount = 28;

    gen->startShape();
    for (int a = 0; a < anchorCount; ++a) {
        const float ax0 = anchorX[a], ay0 = anchorY[a];
        const float dx = endX - ax0, dy = endY - ay0;
        const float span = std::sqrt(dx * dx + dy * dy);
        if (span < 1E-4f) continue;
        const float dist = std::fmax(span - radius, radius * 0.25f);

        const float p0x = ax0, p0y = ay0;
        const float p1x = ax0 + outX[a] * dist * 0.45f;
        const float p1y = ay0 + outY[a] * dist * 0.45f;
        const float p2x = endX + dirX * dist * 0.40f;
        const float p2y = endY + dirY * dist * 0.40f;
        const float p3x = endX, p3y = endY;

        Point pts[sampleCount];
        for (int i = 0; i < sampleCount; ++i) {
            const float t = i / (float)(sampleCount - 1);
            const float u = 1.0f - t;
            const float b0 = u * u * u;
            const float b1 = 3.0f * u * u * t;
            const float b2 = 3.0f * u * t * t;
            const float b3 = t * t * t;
            pts[i].x = b0 * p0x + b1 * p1x + b2 * p2x + b3 * p3x;
            pts[i].y = b0 * p0y + b1 * p1y + b2 * p2y + b3 * p3y;
        }

        const float pipeWidth = radius * 0.30f * flow[a];

        params.p0 = pts;
        params.p1 = pts;
        params.n0 = sampleCount;
        params.n1 = 0;
        params.i = 0;
        params.width = pipeWidth;
        gen->startPath(params);
        for (int i = 1; i < sampleCount; ++i) {
            params.i = i;
            params.width = pipeWidth;
            gen->generatePathSegment(params, false);
        }
    }
    gen->endShape(&m_exhaustPipe);

    // ---- Exhaust stack going up from the turbo ---------------------------
    const float stackBottomY = cy + radius * 0.78f;
    const float stackHeight = radius * 2.35f;
    const float stackWidth = radius * 0.30f * flow[0] * 1.30f;

    const float s0x = cx, s0y = stackBottomY;
    const float scx = cx, scy = stackBottomY + stackHeight * 0.70f;
    const float s2x = cx + radius * 0.30f;
    const float s2y = stackBottomY + stackHeight;

    constexpr int stackSamples = 12;
    Point stackPts[stackSamples];
    for (int i = 0; i < stackSamples; ++i) {
        const float t = i / (float)(stackSamples - 1);
        const float u = 1.0f - t;
        stackPts[i].x = u * u * s0x + 2.0f * u * t * scx + t * t * s2x;
        stackPts[i].y = u * u * s0y + 2.0f * u * t * scy + t * t * s2y;
    }

    params.p0 = stackPts;
    params.p1 = stackPts;
    params.n0 = stackSamples;
    params.n1 = 0;
    params.i = 0;
    params.width = stackWidth;

    gen->startShape();
    gen->startPath(params);
    for (int i = 1; i < stackSamples; ++i) {
        params.i = i;
        // Flare the mouth of the stack a little at the tip.
        const float t = i / (float)(stackSamples - 1);
        params.width = stackWidth * (1.0f + 0.22f * t * t);
        gen->generatePathSegment(params, false);
    }
    gen->endShape(&m_stack);

    m_stackTopX = s2x;
    m_stackTopY = s2y;
    m_stackTopWidth = stackWidth * 1.22f;

    // The crackle flames are angled along the mouth of the stack (the
    // tangent at the tip of the quadratic curve).
    m_flameAngle = std::atan2(s2y - scy, s2x - scx) - 1.5707963f;
}

void TurbochargerObject::generateTurbineHousingGeometry() {
    GeometryGenerator *gen = m_app->getGeometryGenerator();

    // Volute-style turbine housing: an open scroll around the wheel with a
    // gap at the exhaust inlet (unit space, scaled at render time). The
    // exhaust pipes end at the inlet flange, so they visibly bolt onto the
    // housing instead of poking into a plain ring.
    const float ex = m_entryDirX;
    const float ey = m_entryDirY;
    const float entryAngle = std::atan2(ey, ex);

    gen->startShape();

    GeometryGenerator::Ring2dParameters ringParams;
    ringParams.innerRadius = 0.82f;
    ringParams.outerRadius = 1.0f;
    ringParams.maxEdgeLength = 0.10f;
    constexpr float gapHalf = 0.20f;
    ringParams.startAngle = entryAngle + gapHalf;
    ringParams.endAngle = entryAngle + 6.2831853f - gapHalf;
    gen->generateRing2d(ringParams);

    gen->endShape(&m_housing);

    // Inlet flange seam: drawn in the background colour across the pipe
    // just outside the housing, so the pipes read as bolted on (a flange
    // joint) instead of melting into the scroll.
    GeometryGenerator::Line2dParameters lineParams;
    lineParams.lineWidth = 0.10f;
    const float px = -ey;
    const float py = ex;
    lineParams.x0 = ex * 1.05f - px * 0.26f;
    lineParams.y0 = ey * 1.05f - py * 0.26f;
    lineParams.x1 = ex * 1.05f + px * 0.26f;
    lineParams.y1 = ey * 1.05f + py * 0.26f;

    gen->startShape();
    gen->generateLine2d(lineParams);
    gen->endShape(&m_flange);
}

void TurbochargerObject::generateFlameGeometry() {
    GeometryGenerator *gen = m_app->getGeometryGenerator();

    if (m_flameLevel <= 0.01f || m_stackTopWidth <= 0.0f) {
        m_flameOuter.FaceCount = 0;
        m_flameInner.FaceCount = 0;
        return;
    }

    const float t = m_flameTime;
    // Flicker: a fast wobble layered over a slower pulse, plus a sideways
    // sway so each pop looks like a little tongue of fire.
    const float flicker =
        0.78f + 0.22f * std::sin(t * 46.0f) * std::cos(t * 27.0f + 1.3f);
    const float sway =
        std::sin(t * 31.0f) * 0.5f + std::sin(t * 57.0f + 0.7f) * 0.5f;

    const float level = std::fmin(1.0f, m_flameLevel * 1.6f);
    const float w = m_stackTopWidth;
    // Generated around the origin with the apex along +y; render() moves
    // them to the mouth of the stack and tilts them with it.
    const float baseX = sway * 0.07f * w;
    const float baseY = -w * 0.10f;
    const float h = w * (0.55f + 1.15f * level) * flicker;

    gen->startShape();
    // Main tongue plus two smaller side tongues.
    gen->generateIsoscelesTriangle(
        baseX, baseY, w * (0.60f + 0.18f * level), h);
    gen->generateIsoscelesTriangle(
        baseX - w * 0.26f, baseY, w * 0.34f, h * 0.55f * (0.8f + 0.2f * flicker));
    gen->generateIsoscelesTriangle(
        baseX + w * 0.24f, baseY, w * 0.30f, h * 0.42f * (0.8f + 0.2f * flicker));
    gen->endShape(&m_flameOuter);

    // Bright inner core.
    gen->startShape();
    gen->generateIsoscelesTriangle(baseX, baseY, w * 0.34f, h * 0.52f);
    gen->endShape(&m_flameInner);
}

void TurbochargerObject::render(const ViewParameters *view) {
    if (view->Sublayer != 2) return;
    if (m_turbocharger == nullptr || m_engine == nullptr) return;

    const Turbocharger::Parameters &turboParams = m_turbocharger->getParameters();

    float cx, cy;
    float radius;
    getTurboPlacement(&cx, &cy, &radius);

    const ysMatrix translation = ysMath::TranslationTransform(
        ysMath::LoadVector((float)cx, (float)cy));
    const ysMatrix scale = ysMath::ScaleTransform(ysMath::LoadScalar(radius));
    const ysMatrix rotation = ysMath::RotationTransform(
        ysMath::Constants::ZAxis,
        (float)m_turbocharger->getShaftAngle());

    const float spool = (float)m_turbocharger->getSpool();
    const ysVector housingColor = m_app->getForegroundColor();
    const ysVector bladeColor = mix(
        m_app->getForegroundColor(), m_app->getOrange(), spool);
    // Small white centre the blades spin on.
    const ysVector hubColor = ysMath::LoadVector(1.0f, 1.0f, 1.0f, 1.0f);

    resetShader();

    const ysMatrix baseTransform = ysMath::MatMult(translation, scale);

    if (turboParams.superchargerType == 1 || turboParams.superchargerType == 2) {
        // Roots / twin-screw: static housing, two counter-rotating rotors
        m_app->getShaders()->SetObjectTransform(baseTransform);
        m_app->getShaders()->SetBaseColor(housingColor);
        m_app->drawGenerated(m_housing, 0x34);

        const float rotorOffset = 0.36f; // matches the rotor geometry
        // Phase offset of the second rotor. The curved lobes sweep through an
        // angle, so the offset is fitted (by measuring lobe overlap over a
        // full rotation) rather than the textbook 90/60 degrees: the lobes of
        // one rotor then alternate with the valleys of the other and only
        // graze each other instead of colliding.
        const float halfPhase = (turboParams.superchargerType == 1)
            ? 0.454f   // roots: fitted for the 2-lobe 0.85 rad sweep rotors
            : 1.134f;  // twin-screw: fitted for the 3-lobe 1.05 rad sweep rotors
        const float shaftAngle = (float)m_turbocharger->getShaftAngle();

        for (int i = 0; i < 2; ++i) {
            const float rotorX = (i == 0) ? -rotorOffset : rotorOffset;
            const float rotorAngle =
                (i == 0) ? shaftAngle : (halfPhase - shaftAngle);

            const ysMatrix rotorShift = ysMath::TranslationTransform(
                ysMath::LoadVector(rotorX, 0.0f));
            const ysMatrix rotorSpin = ysMath::RotationTransform(
                ysMath::Constants::ZAxis, rotorAngle);

            m_app->getShaders()->SetObjectTransform(ysMath::MatMult(
                baseTransform, ysMath::MatMult(rotorShift, rotorSpin)));
            m_app->getShaders()->SetBaseColor(bladeColor);
            m_app->drawGenerated(m_blades, 0x35);
        }

        m_app->getShaders()->SetObjectTransform(baseTransform);
        m_app->getShaders()->SetBaseColor(hubColor);
        m_app->drawGenerated(m_hub, 0x36);
        return;
    }

    if (turboParams.superchargerType == 3) {
        // Centrifugal: open volute + inlet ring, spinning impeller, hub
        m_app->getShaders()->SetObjectTransform(baseTransform);
        m_app->getShaders()->SetBaseColor(housingColor);
        m_app->drawGenerated(m_housing, 0x34);

        m_app->getShaders()->SetObjectTransform(
            ysMath::MatMult(ysMath::MatMult(translation, rotation), scale));
        m_app->getShaders()->SetBaseColor(bladeColor);
        m_app->drawGenerated(m_blades, 0x35);

        m_app->getShaders()->SetObjectTransform(baseTransform);
        m_app->getShaders()->SetBaseColor(hubColor);
        m_app->drawGenerated(m_hub, 0x36);
        return;
    }

    // Housing (static)
    m_app->getShaders()->SetObjectTransform(baseTransform);
    m_app->getShaders()->SetBaseColor(housingColor);
    m_app->drawGenerated(m_housing, 0x34);

    // Blades (spin with the turbo shaft)
    m_app->getShaders()->SetObjectTransform(
        ysMath::MatMult(ysMath::MatMult(translation, rotation), scale));
    m_app->getShaders()->SetBaseColor(bladeColor);
    m_app->drawGenerated(m_blades, 0x35);

    // Hub (static)
    m_app->getShaders()->SetObjectTransform(baseTransform);
    m_app->getShaders()->SetBaseColor(hubColor);
    m_app->drawGenerated(m_hub, 0x36);

    // Exhaust pipes (from the cylinder heads, drawn behind the engine
    // parts), the stack going up from the turbo (behind the housing) and
    // the crackle flames on top of the stack.
    if (m_exhaustPipe.FaceCount > 0) {
        resetShader();
        m_app->getShaders()->SetBaseColor(housingColor);
        m_app->drawGenerated(m_exhaustPipe, 0x02);
    }

    if (m_stack.FaceCount > 0) {
        resetShader();
        m_app->getShaders()->SetBaseColor(housingColor);
        m_app->drawGenerated(m_stack, 0x31);
    }

    // Flange seam at the turbine inlet: a background-coloured bar across
    // the pipe end (unit space, like the housing).
    if (m_flange.FaceCount > 0) {
        m_app->getShaders()->SetObjectTransform(baseTransform);
        m_app->getShaders()->SetBaseColor(m_app->getBackgroundColor());
        m_app->drawGenerated(m_flange, 0x33);
    }

    if (m_flameOuter.FaceCount > 0) {
        // The flames are generated around the origin and placed on the
        // mouth of the stack, tilted to match the stack's direction.
        const ysMatrix flameTranslation = ysMath::TranslationTransform(
            ysMath::LoadVector(m_stackTopX, m_stackTopY));
        const ysMatrix flameRotation = ysMath::RotationTransform(
            ysMath::Constants::ZAxis, m_flameAngle);
        m_app->getShaders()->SetObjectTransform(
            ysMath::MatMult(flameTranslation, flameRotation));
        m_app->getShaders()->SetBaseColor(m_app->getOrange());
        m_app->drawGenerated(m_flameOuter, 0x37);
        m_app->getShaders()->SetBaseColor(m_app->getYellow());
        m_app->drawGenerated(m_flameInner, 0x38);
    }
}

void TurbochargerObject::process(float dt) {
    /* void */
}

void TurbochargerObject::destroy() {
    /* void */
}
