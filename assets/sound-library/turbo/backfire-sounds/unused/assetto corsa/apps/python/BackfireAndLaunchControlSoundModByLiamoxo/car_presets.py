"""Vehicle-specific presets for the unified Liamoxo app (Python 3.3.5).

CSP is authoritative for the internal car folder ID and live flame-picker RGB.
The original sound, flame rendering and launch-physics workers are untouched.
A versioned shared-memory bridge moves only appearance snapshots and car IDs.
"""
import json
import math
import mmap
import os
import re
import struct
import time

MAGIC = 0x4C435031
VERSION = 1
SIZE = 256
COMMAND_NAME = 'AcTools.CSP.Liamoxo.CarPresets.Command.v1'
STATUS_NAME = 'AcTools.CSP.Liamoxo.CarPresets.Status.v1'
FIELD_NAMES = ('length', 'size', 'brightness', 'custom_colour', 'red', 'green', 'blue')
LIMITS = {'length': (25.0, 300.0), 'size': (25.0, 300.0),
          'brightness': (0.0, 300.0), 'red': (0.0, 1.0),
          'green': (0.0, 1.0), 'blue': (0.0, 1.0)}
BF_FIELDS = ('volume', 'interior', 'flames', 'enabled', 'min_rpm', 'max_rpm')
# Include both sound library selections so an unsaved selection made on a
# different vehicle never leaks into this car or the original fallback.
LC_FIELDS = ('rpm', 'volume', 'interior', 'flames',
             'category', 'car_sound', 'generic_sound')
# The car ID comes from CSP ac.getCarID(0), not ac.getCarName(0)'s UI name.
SAFE_ID = re.compile(r'^[A-Za-z0-9_][A-Za-z0-9_. -]{0,119}$')


def valid_car_id(car_id):
    return (isinstance(car_id, str) and bool(SAFE_ID.match(car_id))
            and '..' not in car_id and car_id.upper().split('.')[0] not in
            ('CON', 'PRN', 'AUX', 'NUL', 'COM1', 'COM2', 'COM3', 'COM4',
             'COM5', 'COM6', 'COM7', 'COM8', 'COM9', 'LPT1', 'LPT2', 'LPT3',
             'LPT4', 'LPT5', 'LPT6', 'LPT7', 'LPT8', 'LPT9')
            and car_id[-1] not in ('.', ' '))


def _number(value, lo, hi):
    if isinstance(value, bool):
        return None
    try:
        number = float(value)
        if not math.isfinite(number) or number < lo or number > hi:
            return None
        return number
    except (ValueError, TypeError, OverflowError):
        return None


def _colour_hex(flames):
    return '#%02X%02X%02X' % tuple(int(flames[k] * 255 + 0.5)
                                     for k in ('red', 'green', 'blue'))


def _decode_flames(buf, offset):
    values = struct.unpack_from('<fffIfff', buf, offset)
    result = dict(zip(FIELD_NAMES, values))
    if result['custom_colour'] not in (0, 1):
        return None
    for key, (lo, hi) in LIMITS.items():
        if _number(result[key], lo, hi) is None:
            return None
    result['custom_colour'] = bool(result['custom_colour'])
    return result


def _pack_flames(flames):
    return struct.pack('<fffIfff', floatsafe(flames['length']),
                       floatsafe(flames['size']), floatsafe(flames['brightness']),
                       int(flames['custom_colour']), floatsafe(flames['red']),
                       floatsafe(flames['green']), floatsafe(flames['blue']))


def floatsafe(value):
    return float(value)


def _read_id(raw):
    try:
        return raw.split(b'\x00', 1)[0].decode('utf-8', 'strict')
    except (UnicodeError, AttributeError):
        return ''


def _validate_flame_payload(data):
    if not isinstance(data, dict):
        return None
    rgb = data.get('rgb')
    if not isinstance(rgb, dict) or not isinstance(data.get('custom_colour'), bool):
        return None
    values = dict(length=data.get('length'), size=data.get('size'),
                  brightness=data.get('brightness'),
                  custom_colour=data['custom_colour'],
                  red=rgb.get('r'), green=rgb.get('g'), blue=rgb.get('b'))
    for key, (lo, hi) in LIMITS.items():
        number = _number(values[key], lo, hi)
        if number is None:
            return None
        values[key] = number
    return values


class StaticCarIdentifier(object):
    """Read AC's documented UTF-16 player carModel from acpmf_static.

    This provides vehicle identification even if the optional CSP preset bridge
    initialises late. A full 32-character field may be truncated, so those IDs
    deliberately wait for the authoritative full CSP car ID instead.
    """
    def __init__(self, mapping=None):
        self.mapping = mapping
        self.retry_at = 0.0

    def read(self):
        if self.mapping is None:
            now = time.monotonic()
            if now < self.retry_at:
                return ''
            try:
                # 2 * wchar[15], 2 * int32, then wchar[33] = 134 bytes.
                self.mapping = mmap.mmap(-1, 134, tagname='acpmf_static',
                                         access=mmap.ACCESS_READ)
            except (OSError, IOError, TypeError, ValueError):
                self.retry_at = now + 1.0
                return ''
        try:
            raw = bytes(self.mapping[68:134]).decode('utf-16-le', 'strict')
            if '\x00' not in raw:
                return ''
            car_id = raw.split('\x00', 1)[0]
            if len(car_id) >= 32 or not valid_car_id(car_id):
                return ''
            return car_id
        except (UnicodeError, OSError, IOError, ValueError, TypeError):
            return ''

    def close(self):
        if self.mapping is not None:
            self.mapping.close()
            self.mapping = None


class Presets(object):
    def __init__(self, directory, backfire, launch, log, command=None, status=None, static_reader=None):
        self.directory = os.path.join(directory, 'Car Presets')
        self.backfire, self.launch, self.log = backfire, launch, log
        self.defaults_bf = dict((k, backfire.settings.values[k]) for k in BF_FIELDS)
        self.defaults_lc = dict((k, launch.settings.values[k]) for k in LC_FIELDS)
        self.command = command if command is not None else mmap.mmap(
            -1, SIZE, tagname='Local\\' + COMMAND_NAME, access=mmap.ACCESS_WRITE)
        try:
            self.status = status if status is not None else mmap.mmap(
                -1, SIZE, tagname='Local\\' + STATUS_NAME, access=mmap.ACCESS_WRITE)
        except Exception:
            self.command.close()
            raise
        os.makedirs(self.directory, exist_ok=True)
        self.car_id = ''
        self.has_preset = False
        self.message = 'Waiting for CSP vehicle identification'
        self.fallback_flames = None
        self.command_seq = 0
        self.epoch = struct.unpack('<I', os.urandom(4))[0] or 1
        self.session_key = None
        self.latest = None
        self.last_heartbeat = None
        self.last_heartbeat_time = 0.0
        self.last_command_car = None
        self.static_reader = static_reader if static_reader is not None else StaticCarIdentifier()
        # Native bridges must prove a changing heartbeat before they can
        # supersede the built-in static vehicle identifier.
        self.require_fresh_heartbeat = command is None and status is None
        self.seen_heartbeats = 0
        self.pending_flames = None
        self.pending_fallback = False
        self.last_flame_send = 0.0
        self.command[:] = b'\x00' * SIZE
        struct.pack_into('<II', self.command, 0, MAGIC, VERSION)
        struct.pack_into('<I', self.command, 172, self.epoch)

    def _snapshot(self):
        first = struct.unpack_from('<I', self.status, 8)[0]
        if first & 1:
            return None
        raw = bytes(self.status[:SIZE])
        last = struct.unpack_from('<I', self.status, 8)[0]
        if first != last or struct.unpack_from('<I', raw, 8)[0] != first:
            return None
        magic, version = struct.unpack_from('<II', raw)
        if magic != MAGIC or version != VERSION:
            return None
        heartbeat, ack = struct.unpack_from('<II', raw, 12)
        epoch = struct.unpack_from('<I', raw, 212)[0]
        car_id = _read_id(raw[20:148])
        current = _decode_flames(raw, 148)
        fallback = _decode_flames(raw, 180)
        if current is None or fallback is None:
            return None
        return dict(heartbeat=heartbeat, ack=ack, epoch=epoch, car_id=car_id,
                    flames=current, fallback=fallback)

    def _path(self, car_id):
        if not valid_car_id(car_id):
            raise ValueError('Unsafe or unavailable internal car identifier')
        return os.path.join(self.directory, car_id + '.json')

    def _load(self, car_id):
        path = self._path(car_id)
        if not os.path.isfile(path):
            return None
        try:
            with open(path, 'r', encoding='utf-8') as stream:
                payload = json.load(stream)
            if (not isinstance(payload, dict) or payload.get('version') != 1
                    or payload.get('vehicle') != car_id):
                raise ValueError('Incorrect version or vehicle ID')
            bf, lc = payload['backfire'], payload['launch_control']
            flame = payload['exhaust_flames']
            if not isinstance(bf, dict) or not isinstance(lc, dict):
                raise ValueError('Missing audio settings')
            result_bf = {}
            result_lc = {}
            # The backfire MOD enable switch is separate from the shared flame
            # enable switch and from the launch-control MOD enable switch.
            # Existing v1 car presets have no backfire.enabled field: use the
            # original saved fallback, never the previous car's active state.
            backfire_enabled = bf.get('enabled', self.defaults_bf['enabled'])
            if not isinstance(backfire_enabled, bool):
                raise ValueError('Invalid backfire enabled state')
            result_bf['enabled'] = backfire_enabled
            # Older car presets have no RPM window: restore the original
            # fallback values, never the thresholds from the previous car.
            # Invalid / inverted pairs also fall back independently of the
            # rest of the car preset (sound, volume, flames, launch RPM).
            min_rpm = _number(bf.get('min_rpm', self.defaults_bf['min_rpm']), 0, 12000)
            max_rpm = _number(bf.get('max_rpm', self.defaults_bf['max_rpm']), 0, 12000)
            if min_rpm is None or max_rpm is None or min_rpm > max_rpm:
                self.log('Invalid backfire RPM window in car preset {0}; '
                         'using original RPM defaults'.format(car_id))
                min_rpm = self.defaults_bf['min_rpm']
                max_rpm = self.defaults_bf['max_rpm']
            # Apply both endpoints together so the existing Settings.update()
            # one-endpoint constraint does not change either saved value.
            result_bf['min_rpm'] = float(min_rpm)
            result_bf['max_rpm'] = float(max_rpm)
            for key in ('volume', 'cockpit_volume'):
                if _number(bf.get(key), 0, 500) is None:
                    raise ValueError('Invalid backfire ' + key)
                result_bf['interior' if key == 'cockpit_volume' else key] = float(bf[key])
                if _number(lc.get(key), 0, 500) is None:
                    raise ValueError('Invalid launch ' + key)
                result_lc['interior' if key == 'cockpit_volume' else key] = int(round(float(lc[key])))
            rpm = _number(lc.get('rpm'), 1500, 18000)
            if rpm is None:
                raise ValueError('Invalid launch RPM')
            result_lc['rpm'] = int(round(rpm))
            # v1 presets created before this update have no sound_selection.
            # In that case use the original launch sound choice, never the
            # selection left in memory by the previously driven vehicle.
            for key in ('category', 'car_sound', 'generic_sound'):
                result_lc[key] = self.defaults_lc[key]
            sound = lc.get('sound_selection')
            if sound is not None:
                category = sound.get('category') if isinstance(sound, dict) else None
                filename = sound.get('filename') if isinstance(sound, dict) else None
                valid = (type(category) is int and category in (0, 1)
                         and isinstance(filename, str)
                         and bool(filename) and filename.lower().endswith('.wav')
                         and not any(c in filename for c in ('/', '\\', '\x00')))
                if valid:
                    try:
                        valid = len(filename.encode('utf-8')) < 2048
                    except UnicodeError:
                        valid = False
                if valid:
                    library = getattr(self.launch, 'library', None)
                    if library is not None:
                        try:
                            valid = library.find(category, filename) is not None
                        except (AttributeError, IndexError, ValueError, TypeError):
                            valid = False
                if valid:
                    result_lc['category'] = category
                    result_lc['car_sound' if category == 0 else 'generic_sound'] = filename
                else:
                    self.log('Car preset sound unavailable or invalid for {0}; '
                             'using launch fallback sound'.format(car_id))
            # Original v1 presets stored one shared flame enable state inside
            # exhaust_flames.enabled. Respect that value for old files, but
            # allow each mod to override it independently in newer files.
            if not isinstance(flame, dict) or not isinstance(flame.get('enabled'), bool):
                raise ValueError('Invalid legacy flame enable fallback')
            backfire_flames = bf.get('flames_enabled', flame['enabled'])
            launch_flames = lc.get('flames_enabled', flame['enabled'])
            if not isinstance(backfire_flames, bool) or not isinstance(launch_flames, bool):
                raise ValueError('Invalid independent flame enabled state')
            result_bf['flames'] = backfire_flames
            result_lc['flames'] = launch_flames
            appearance = _validate_flame_payload(flame)
            if appearance is None:
                raise ValueError('Invalid shared flame appearance')
            return result_bf, result_lc, appearance
        except Exception as exc:
            self.log('Ignoring invalid car preset {0}: {1}'.format(car_id, exc))
            self.message = 'Invalid preset; using fallback settings'
            return None

    def _command_flames(self, car_id, flames):
        if not valid_car_id(car_id):
            return
        encoded = car_id.encode('utf-8')
        if len(encoded) >= 128:
            return
        next_guard = (struct.unpack_from('<I', self.command, 8)[0] + 2) & 0xFFFFFFFE
        self.command[8:12] = struct.pack('<I', next_guard | 1)
        self.command_seq = ((self.command_seq + 1) & 0xFFFFFFFF) or 1
        self.command[12:16] = struct.pack('<I', self.command_seq)
        self.command[16:144] = encoded + b'\x00' * (128 - len(encoded))
        self.command[144:172] = _pack_flames(flames)
        self.command[8:12] = struct.pack('<I', next_guard)
        self.last_command_car = car_id

    def _activate(self, car_id):
        """Apply car-specific values once, independently of CSP startup order."""
        self.car_id = car_id
        self.message = ''
        override = self._load(car_id)
        if override is None:
            bf_values, lc_values = dict(self.defaults_bf), dict(self.defaults_lc)
            # Restore each mod's original fallback, not the previous car's
            # states and not a forced shared toggle.
            appearance = (dict(self.fallback_flames)
                          if self.fallback_flames is not None else None)
            self.has_preset = False
            if not self.message.startswith('Invalid preset'):
                self.message = 'No car preset: using original defaults'
        else:
            bf_values, lc_values, appearance = override
            self.has_preset = True
            self.message = 'Car preset automatically loaded'
        self.backfire.settings.update(bf_values)
        self.launch.change(lc_values)
        # Never mark Lua appearance restored before it acknowledges the command.
        # The bridge may start after Python, especially after a new AC session.
        self.pending_flames = appearance
        self.pending_fallback = appearance is None
        self.last_command_car = None
        self.last_flame_send = 0.0
        self.log('{0}: {1}'.format(car_id, self.message))

    def _sync_appearance(self, snapshot, now):
        """Retry a one-off restore until Lua acknowledges it, then stop.

        Once acknowledged, user interaction with the existing colour picker is
        never overwritten by periodic preset synchronisation.
        """
        if snapshot is None or snapshot['car_id'] != self.car_id:
            return
        if self.pending_fallback:
            self.pending_flames = dict(snapshot['fallback'])
            self.pending_fallback = False
        if self.pending_flames is None:
            return
        if (self.last_command_car == self.car_id and
                snapshot['ack'] == self.command_seq and
                snapshot['epoch'] == self.epoch):
            self.pending_flames = None
            return
        if now - self.last_flame_send >= 0.3:
            self._command_flames(self.car_id, self.pending_flames)
            self.last_flame_send = now

    def update(self, session=None):
        snapshot = self._snapshot()
        now = time.monotonic()
        fresh = None
        if snapshot is not None:
            heartbeat = snapshot['heartbeat']
            if heartbeat != self.last_heartbeat:
                self.last_heartbeat = heartbeat
                self.last_heartbeat_time = now
                self.seen_heartbeats += 1
            if (now - self.last_heartbeat_time <= 0.6 and
                    (not self.require_fresh_heartbeat or self.seen_heartbeats >= 2)):
                fresh = snapshot
                self.latest = snapshot
                self.fallback_flames = snapshot['fallback']
        # Static identification is independent of Lua and is useful immediately
        # on startup. CSP remains preferred for car IDs longer than 31 chars.
        static_id = ''
        try:
            static_id = self.static_reader.read()
        except Exception as exc:
            self.log('Static car identification unavailable: ' + str(exc))
        csp_id = fresh['car_id'] if fresh is not None else ''
        car_id = csp_id if valid_car_id(csp_id) else static_id
        if not valid_car_id(car_id):
            if self.car_id == '':
                self.message = 'Waiting for car identification (AC / CSP)'
            return
        session_changed = (session is not None and self.session_key is not None
                           and session != self.session_key)
        if session is not None:
            self.session_key = session
        if car_id != self.car_id or session_changed:
            self._activate(car_id)
        self._sync_appearance(fresh, now)
        if fresh is None and self.has_preset:
            self.message = 'Car preset loaded; awaiting CSP flame sync'
        elif fresh is not None and self.pending_flames is None and self.has_preset:
            self.message = 'Car preset automatically loaded'

    def save_current(self):
        self.update(self.session_key)
        car_id = self.car_id
        current = self.latest
        if not valid_car_id(car_id) or current is None or current['car_id'] != car_id:
            self.message = 'Unable to identify the active car'
            return False
        if time.monotonic() - self.last_heartbeat_time > 0.6:
            self.message = 'Colour picker connection unavailable'
            return False
        if (current['ack'] != self.command_seq or current['epoch'] != self.epoch
                or self.last_command_car != car_id):
            self.message = 'Colour picker is synchronising; try Save again'
            return False
        flame_values = current['flames']
        bv, lv = self.backfire.settings.values, self.launch.settings.values
        # Appearance is shared, but these two enable switches are independent.
        # Keep the legacy exhaust_flames.enabled field so older preset readers
        # can still parse this v1 JSON file. New readers use the two explicit
        # per-mod fields below instead.
        backfire_flames = bool(bv['flames'])
        launch_flames = bool(lv['flames'])
        category = int(lv['category'])
        selected_wav = lv['car_sound' if category == 0 else 'generic_sound']
        payload = {'version': 1, 'vehicle': car_id,
                   'backfire': {'enabled': bool(bv['enabled']),
                                'flames_enabled': backfire_flames,
                                'volume': bv['volume'], 'cockpit_volume': bv['interior'],
                                'min_rpm': bv['min_rpm'], 'max_rpm': bv['max_rpm']},
                   'launch_control': {'volume': lv['volume'],
                                      'cockpit_volume': lv['interior'],
                                      'flames_enabled': launch_flames,
                                      'rpm': lv['rpm'],
                                      'sound_selection': {'category': category,
                                                          'filename': selected_wav}},
                   'exhaust_flames': {'enabled': backfire_flames,
                                      'length': flame_values['length'],
                                      'size': flame_values['size'],
                                      'brightness': flame_values['brightness'],
                                      'custom_colour': flame_values['custom_colour'],
                                      'rgb': {'r': flame_values['red'],
                                              'g': flame_values['green'],
                                              'b': flame_values['blue']},
                                      'hex': _colour_hex(flame_values)}}
        path = self._path(car_id)
        tmp = path + '.tmp'
        try:
            with open(tmp, 'w', encoding='utf-8') as stream:
                json.dump(payload, stream, indent=2, sort_keys=True,
                          ensure_ascii=False, allow_nan=False)
                stream.write('\n')
                stream.flush()
                os.fsync(stream.fileno())
            os.replace(tmp, path)
            self.has_preset = True
            self.message = 'Car preset saved successfully'
            self.log('Saved preset for internal car ID: ' + car_id)
            return True
        except Exception as exc:
            self.message = 'Failed to save car preset; check py_log.txt'
            self.log('Car preset could not be saved: ' + str(exc))
            return False

    def close(self):
        self.command[0:4] = b'\x00' * 4
        try:
            self.static_reader.close()
        except Exception:
            pass
        for mapping in (self.command, self.status):
            if hasattr(mapping, 'close'):
                mapping.close()
