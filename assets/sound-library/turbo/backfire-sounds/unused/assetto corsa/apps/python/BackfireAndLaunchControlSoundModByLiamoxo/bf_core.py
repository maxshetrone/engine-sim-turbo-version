"""Audiovisual afterfire tendency model, not an ECU/combustion solver.

No simulator imports or physics writes. One scheduler uses elapsed seconds,
recent demand, release shape and deceleration. Seedable for offline testing.
"""
import math
import random


def clamp(v, lo=0.0, hi=1.0):
    return max(lo, min(hi, v))


class Frame(object):
    def __init__(self, rpm, gas, speed=0.0, gear=1, boost=0.0, active=True):
        self.rpm, self.gas = float(rpm), float(gas)
        self.speed, self.gear = abs(float(speed)), int(gear)
        self.boost, self.active = float(boost), bool(active)
        if math.isfinite(self.gas):
            self.gas = clamp(self.gas)
        if math.isfinite(self.boost):
            self.boost = max(0.0, self.boost)


class Engine(object):
    def __init__(self, rng=None):
        self.rng = rng or random.Random()
        self.total_events = 0
        self.reset('Initialising')

    def reset(self, reason='Reset'):
        self.previous = None
        self.history = []
        self.time = 0.0
        self.demand = 0.0
        self.rpm_rate = 0.0
        self.armed = False
        self.on_time = 0.0
        self.activity = 0.0
        self.age = 0.0
        self.tau = 1.0
        self.deadline = 0.0
        self.overrun = False
        self.shift_only = False
        self.release_peak = 0.0
        self.sustain = 0.0
        self.delay = 0.0
        self.hazard = 0.0
        self.target = 1.0
        self.last_event = -100.0
        self.initial = False
        self.shift_until = -1.0
        self.release_strength = 0.0
        self.reason = reason
        self.rate = 0.0

    def _exponential(self):
        return -math.log(max(1e-12, 1.0 - self.rng.random()))

    def _emit(self, strength, initial=False):
        strength = clamp(strength)
        self.total_events += 1
        self.last_event = self.time
        self.reason = 'Initial pop' if initial else 'Overrun event'
        return dict(intensity=strength, flame_time=0.025 + 0.065 * strength,
                    initial=initial)

    def update(self, frame, dt, settings):
        events = []
        if (not math.isfinite(dt) or dt <= 0.0):
            return events
        if (dt > 0.25 or not frame.active or not settings['enabled'] or
                not all(math.isfinite(x) for x in
                        (frame.rpm, frame.gas, frame.speed, frame.boost))):
            self.reset('Inactive / discontinuity')
            return events
        if settings['activity'] <= 0:
            self.reset('Activity disabled')
            return events
        self.time += dt
        prev = self.previous
        self.previous = frame
        if prev is None:
            self.history = [(self.time, frame.gas, frame.rpm)]
            self.reason = 'Collecting telemetry'
            return events

        # Ignore controller tremor; a 140 ms history keeps sharp lifts visible.
        self.history.append((self.time, frame.gas, frame.rpm))
        while len(self.history) > 1 and self.history[1][0] < self.time - 0.14:
            self.history.pop(0)
        oldest = self.history[0]
        recent_peak = max(x[1] for x in self.history)
        drop = recent_peak - frame.gas
        release_rate = max(0.0, (oldest[1] - frame.gas) /
                           max(dt, self.time - oldest[0]))
        raw_rpm_rate = (frame.rpm - prev.rpm) / dt
        self.rpm_rate += (raw_rpm_rate - self.rpm_rate) * (1 - math.exp(-dt / 0.07))
        if abs(frame.rpm - prev.rpm) > 4000 and frame.gear == prev.gear:
            self.reset('RPM discontinuity')
            self.previous = frame
            return events

        stationary = frame.speed < 3.0 or frame.gear == 1
        rpm_factor = clamp((frame.rpm - 1200.0) / 5000.0)
        load_proxy = frame.gas * (0.25 + 0.75 * rpm_factor)
        if not stationary:
            load_proxy *= 1 + 0.30 * clamp(frame.boost / 1.5)
        self.demand += (load_proxy - self.demand) * (1 - math.exp(-dt / 0.45))
        if frame.gas > 0.28:
            self.on_time += dt
            if self.on_time >= 0.07:
                self.armed = True
        else:
            self.on_time = 0.0

        # Gear-change torque interruption can arm a short isolated event.
        shift = (frame.gear > 1 and prev.gear > 1 and frame.gear != prev.gear
                 and self.demand > 0.22 and frame.gas < 0.20)
        if shift:
            self.shift_until = self.time + 0.18
        release = self.armed and frame.gas < 0.15 and (
            (drop >= 0.17 and release_rate > 0.35) or
            (prev.gas >= 0.15 and frame.gas < 0.15))
        # A shift during an existing lift must not schedule a second sequence.
        if (release or (shift and self.activity <= 0)):
            self.armed = False
            in_window = settings['min_rpm'] <= frame.rpm <= settings['max_rpm']
            if not in_window:
                self.reason = 'Release outside RPM window'
            else:
                sharp = clamp(release_rate / 7.0)
                strength = clamp(0.12 + 0.42 * self.demand +
                                 0.25 * sharp + 0.21 * rpm_factor)
                self.release_strength = strength
                tendency = settings['activity'] / 100.0
                style = settings['style']
                chance = clamp(tendency * (0.28 + 0.90 * strength) *
                               (0.85, 1.0, 1.12)[style], 0.0, 0.96)
                # The initial burst retains its original chance and decaying
                # envelope. Its duration does NOT bound subsequent overrun:
                # low-rate stochastic crackles stay eligible until RPM,
                # throttle or driving conditions end the lift.
                accepted = self.rng.random() < chance
                self.overrun = bool(release and not shift)
                self.shift_only = bool(shift)
                self.release_peak = (strength * self.rng.uniform(0.78, 1.10)
                                     if accepted else 0.0)
                self.sustain = (strength * tendency * 0.15 *
                                (0.35 if stationary else 1.0) *
                                self.rng.uniform(0.70, 1.30)
                                if self.overrun else 0.0)
                length = (0.65 if stationary else 1.65)
                length *= (0.75, 1.0, 1.35)[style]
                length *= settings['duration'] / 100.0
                length *= self.rng.uniform(0.8, 1.2)
                if shift:
                    length = min(length, 0.24)
                self.age = 0.0
                self.tau = max(0.10, length / 2.5)
                self.deadline = self.time + length
                self.delay = self.rng.uniform(0.018, 0.065)
                self.hazard, self.target = 0.0, self._exponential()
                self.initial = (accepted and self.rng.random() <
                                (0.35 + 0.40 * sharp))
                self.activity = max(self.release_peak, self.sustain)
                if accepted:
                    self.reason = 'Release accepted'
                elif self.overrun:
                    self.reason = 'Overrun eligible (initially silent)'
                else:
                    self.reason = 'Release naturally silent'

        if self.activity <= 0:
            self.rate = 0.0
            return events
        self.age += dt
        # Stop scheduling new events, leaving already playing audio tails alone.
        if frame.gas > 0.22:
            self.activity = 0.0
            self.overrun = False
            self.shift_only = False
            self.rate = 0.0
            self.reason = 'Throttle reapplied'
            return events
        if not (settings['min_rpm'] <= frame.rpm <= settings['max_rpm']):
            self.activity = 0.0
            self.overrun = False
            self.shift_only = False
            self.rate = 0.0
            self.reason = 'RPM outside window'
            return events
        # An isolated shift pop is still intentionally short. Sustained
        # throttle-lift overrun is NOT subject to a sequence deadline.
        if self.shift_only and self.time > self.deadline:
            self.activity = 0.0
            self.shift_only = False
            self.rate = 0.0
            self.reason = 'Shift pop complete'
            return events
        # Keep the existing initial burst decay, but retain a quieter overrun
        # floor. The floor changes event frequency, not the WAV player, flame
        # renderer or probability/integrated-hazard scheduler.
        envelope = self.release_peak * math.exp(-self.age / self.tau)
        self.activity = max(envelope, self.sustain)
        # Only actual falling RPM may produce sustained overrun events.
        # A brief shift pop remains exempt, as in the original model.
        if self.overrun and self.rpm_rate >= -30.0 and self.time > self.shift_until:
            self.rate = 0.0
            return events
        if self.age < self.delay:
            return events
        refractory = (0.085, 0.060, 0.045)[settings['style']]
        if self.time - self.last_event < refractory:
            return events
        if self.initial:
            self.initial = False
            events.append(self._emit(self.release_strength *
                                     self.rng.uniform(0.75, 1.0), True))
            return events
        fall_factor = 0.65 + 0.35 * clamp(-self.rpm_rate / 2200.0)
        self.rate = (7.0, 14.0, 23.0)[settings['style']] * self.activity
        self.rate *= settings['density'] / 100.0 * fall_factor
        # Integrated Poisson hazard, rather than a per-frame random roll.
        self.hazard += self.rate * dt
        if self.hazard >= self.target:
            self.hazard = 0.0  # No catch-up burst after a slow frame.
            self.target = self._exponential()
            events.append(self._emit(self.activity * self.rng.uniform(0.40, 0.85)))
            if self.overrun and self.time > self.deadline:
                self.reason = 'Extended RPM-window overrun'
        return events
