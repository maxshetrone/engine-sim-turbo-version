"""Persistent preferences, compatible with Assetto Corsa's Python 3.3.5."""
import json
import math
import os
from lc_binding import normalise_binding

KEYS = ('enabled', 'input', 'rpm', 'category', 'volume', 'interior',
        'flames', 'reverb', 'strength', 'decay', 'reflection_delay',
        'tunnel', 'tunnel_intensity')
BOOLS = ('enabled', 'flames', 'reverb', 'tunnel')
INTS = BOOLS + ('input', 'rpm', 'category', 'volume', 'interior',
               'strength', 'reflection_delay', 'tunnel_intensity')
DEFAULTS = dict(enabled=False, input=0, rpm=4000, category=0, volume=100,
                interior=100, flames=True, reverb=True, strength=0, decay=1.0,
                reflection_delay=20, tunnel=True, tunnel_intensity=100,
                car_sound='', generic_sound='', binding=None)
BOUNDS = dict(input=(0, 7), rpm=(1500, 18000), category=(0, 1),
              volume=(0, 500), interior=(0, 500), strength=(0, 100),
              decay=(0.2, 3.0), reflection_delay=(5, 80),
              tunnel_intensity=(0, 200))


def normalise(values):
    result = dict(DEFAULTS)
    for key in DEFAULTS:
        value = values.get(key, DEFAULTS[key])
        if key == 'binding':
            result[key] = normalise_binding(value)
        elif key in BOOLS:
            if isinstance(value, bool):
                result[key] = value
            elif isinstance(value, (int, float)) and value in (0, 1):
                result[key] = bool(value)
        elif key in BOUNDS:
            try:
                number = float(value)
                if not math.isfinite(number):
                    continue
                lo, hi = BOUNDS[key]
                number = min(hi, max(lo, number))
                result[key] = int(round(number)) if key in INTS else number
            except (TypeError, ValueError, OverflowError):
                pass
        elif isinstance(value, str) and '\x00' not in value:
            result[key] = value
    return result


class Settings(object):
    def __init__(self, path, log):
        self.path, self.log = path, log
        self.values, self.dirty = dict(DEFAULTS), False
        if os.path.isfile(path):
            try:
                with open(path, 'r', encoding='utf-8') as stream:
                    value = json.load(stream)
                if not isinstance(value, dict):
                    raise ValueError('Settings must be a JSON object')
                self.values = normalise(value)
            except Exception as exc:
                self.log('Could not read settings: ' + str(exc))

        # Preserve original global fallback values when per-car presets are active.
        self.preset_defaults = dict((k, self.values[k]) for k in
                                    ('rpm', 'volume', 'interior', 'flames',
                                     'category', 'car_sound', 'generic_sound'))

    def update(self, changes):
        candidate = dict(self.values)
        candidate.update(changes)
        candidate = normalise(candidate)
        changed = candidate != self.values
        if changed:
            self.values, self.dirty = candidate, True
        return changed

    def save(self):
        if not self.dirty:
            return True
        temporary = self.path + '.tmp'
        try:
            with open(temporary, 'w', encoding='utf-8') as stream:
                saved = dict(self.values)
                saved.update(self.preset_defaults)
                json.dump(saved, stream, ensure_ascii=False, indent=2,
                          sort_keys=True, allow_nan=False)
                stream.write('\n')
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(temporary, self.path)
            self.dirty = False
            return True
        except Exception as exc:
            self.log('Could not save settings: ' + str(exc))
            return False
