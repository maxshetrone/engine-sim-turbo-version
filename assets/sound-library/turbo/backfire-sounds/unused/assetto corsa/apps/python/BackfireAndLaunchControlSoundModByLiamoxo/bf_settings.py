"""Settings and persistence; deliberately compatible with CPython 3.3."""
import json
import math
import os

DEFAULTS = dict(enabled=True, flames=True, volume=100.0, activity=65.0,
                min_rpm=3000.0, max_rpm=8000.0, style=1,
                density=100.0, duration=100.0, interior=35.0,
                reverb=True, debug=False)
BOUNDS = dict(volume=(0, 500), activity=(0, 100), min_rpm=(0, 12000),
              max_rpm=(0, 12000), style=(0, 2), density=(25, 200),
              duration=(25, 200), interior=(0, 500))


def clean(values):
    result = dict(DEFAULTS)
    for key in DEFAULTS:
        if key not in values:
            continue
        if key in BOUNDS:
            try:
                v = float(values[key])
                if not math.isfinite(v):
                    continue
                lo, hi = BOUNDS[key]
                result[key] = max(lo, min(hi, v))
            except (ValueError, TypeError, OverflowError):
                continue
        elif isinstance(values[key], bool):
            result[key] = values[key]
    result['style'] = int(result['style'])
    result['min_rpm'] = min(result['min_rpm'], result['max_rpm'])
    return result


class Settings(object):
    def __init__(self, path, log):
        self.path, self.log = path, log
        self.values = dict(DEFAULTS)
        self.dirty = False
        try:
            with open(path, 'r', encoding='utf-8') as f:
                data = json.load(f)
            self.values = clean(data['settings'])
        except FileNotFoundError:
            pass
        except Exception as e:
            log('Settings could not be read; defaults used: ' + str(e))

        # Active car presets must never replace the original fallback values.
        self.preset_defaults = dict((k, self.values[k]) for k in ('volume', 'interior', 'flames', 'enabled',
                                                                       'min_rpm', 'max_rpm'))

    def update(self, changes):
        merged = dict(self.values)
        merged.update(changes)
        # Moving either RPM endpoint constrains the other, in either UI.
        if 'min_rpm' in changes and 'max_rpm' not in changes:
            try:
                v = float(changes['min_rpm'])
                if math.isfinite(v):
                    merged['max_rpm'] = max(merged['max_rpm'], v)
            except (ValueError, TypeError, OverflowError):
                pass
        if 'max_rpm' in changes and 'min_rpm' not in changes:
            try:
                v = float(changes['max_rpm'])
                if math.isfinite(v):
                    merged['min_rpm'] = min(merged['min_rpm'], v)
            except (ValueError, TypeError, OverflowError):
                pass
        next_values = clean(merged)
        if next_values != self.values:
            self.values = next_values
            self.dirty = True

    def save(self):
        if not self.dirty:
            return
        try:
            tmp = self.path + '.tmp'
            with open(tmp, 'w', encoding='utf-8') as f:
                saved = dict(self.values)
                saved.update(self.preset_defaults)
                json.dump(dict(version=1, settings=saved), f, indent=2,
                          sort_keys=True, allow_nan=False)
                f.flush()
                os.fsync(f.fileno())
            os.replace(tmp, self.path)
            self.dirty = False
        except Exception as e:
            self.log('Settings save failed: ' + str(e))
