"""Single-writer snapshots with commit guards; UTF-8 filenames, no disk polling."""
import mmap
import os
import struct
import time
from lc_settings import KEYS, BOOLS, INTS
from lc_binding import BINDING_SIZE, encode_binding, decode_binding

MAGIC, VERSION, BUILD = 0x4C4C4331, 2, 203
COMMAND_NAME = 'AcTools.CSP.Liamoxo.LaunchControl.Command.v2'
STATUS_NAME = 'AcTools.CSP.Liamoxo.LaunchControl.Status.v2'
LEGACY_STATUS_NAME = 'AcTools.CSP.Liamoxo.LaunchControl.Status.v1'
SIZE, STATUS_SIZE = 20480, 2048
NAME_OFFSET, NAME_SIZE = 128, 2048
META_OFFSET, ENVELOPE_OFFSET = 2176, 2192
UI_OFFSET, UI_VALUES = 1024, 1040
BINDING_OFFSET, CAPTURE_OFFSET = 18576, 1152


class Bridge(object):
    def __init__(self, command=None, status=None, legacy_status=None):
        native = command is None and status is None
        self.legacy_status = legacy_status
        self.command = command if command is not None else mmap.mmap(
            -1, SIZE, tagname='Local\\' + COMMAND_NAME, access=mmap.ACCESS_WRITE)
        try:
            self.status = status if status is not None else mmap.mmap(
                -1, STATUS_SIZE, tagname='Local\\' + STATUS_NAME, access=mmap.ACCESS_WRITE)
            if native:
                # Observe old companions without sending them any commands.
                self.legacy_status = mmap.mmap(-1, STATUS_SIZE,
                    tagname='Local\\' + LEGACY_STATUS_NAME, access=mmap.ACCESS_WRITE)
        except Exception:
            self.command.close()
            if hasattr(getattr(self, 'status', None), 'close'):
                self.status.close()
            raise
        self.epoch = struct.unpack('<I', os.urandom(4))[0] or 1
        self.heartbeat, self.guard, self.revision = 0, 0, 0
        self.ui_sequence, self.focus, self.reload = 0, 0, 0
        self.capture_request, self.capture_cancel, self.capture_ack = 0, 0, 0
        self.capture_active = False
        self.capture_result_sequence = 0
        self.last_hb, self.last_alive = None, 0.0
        self.command[:] = b'\x00' * SIZE
        self.put(4, VERSION)
        self.put(12, self.epoch)
        self.put(44, BUILD)
        self.put(0, MAGIC)

    def put(self, offset, value):
        self.command[offset:offset + 4] = struct.pack('<I', int(value) & 0xFFFFFFFF)

    def tick(self, active=True):
        self.heartbeat = (self.heartbeat + 1) & 0xFFFFFFFF
        self.put(28, int(active))
        self.put(16, self.heartbeat)

    def begin_capture(self):
        self.capture_request = ((self.capture_request + 1) & 0xFFFFFFFF) or 1
        self.capture_result_sequence = 0
        self.capture_cancel = 0
        self.capture_active = True

    def cancel_capture(self):
        self.capture_cancel = self.capture_request
        self.capture_active = False

    def publish(self, values, analysis):
        self.guard = (self.guard + 2) & 0xFFFFFFFE
        self.put(8, self.guard | 1)
        self.revision = (self.revision + 1) & 0xFFFFFFFF
        self.put(20, self.revision)
        self.put(24, self.reload)
        self.put(32, self.focus)
        self.put(36, self.capture_request)
        self.put(48, self.ui_sequence)
        self.put(52, self.capture_cancel)
        self.put(56, self.capture_ack)
        self.put(60, int(self.capture_active))
        self.command[BINDING_OFFSET:BINDING_OFFSET + BINDING_SIZE] = encode_binding(values['binding'])
        for index, key in enumerate(KEYS):
            self.command[64 + index * 4:68 + index * 4] = struct.pack(
                '<I' if key in INTS else '<f', values[key])
        name_key = 'car_sound' if values['category'] == 0 else 'generic_sound'
        encoded = values[name_key].encode('utf-8')
        if len(encoded) >= NAME_SIZE:
            raise ValueError('Sound filename too long')
        self.command[NAME_OFFSET:NAME_OFFSET + NAME_SIZE] = encoded + b'\x00' * (NAME_SIZE - len(encoded))
        ready = analysis is not None and analysis.done
        self.put(40, int(ready))
        if ready:
            count = len(analysis.envelope)
            if count > 4096:
                raise ValueError('Envelope capacity exceeded')
            self.command[META_OFFSET:ENVELOPE_OFFSET] = struct.pack(
                '<fffI', analysis.info['duration'], analysis.peak, analysis.step, count)
            raw = struct.pack('<' + 'f' * count, *analysis.envelope)
            self.command[ENVELOPE_OFFSET:ENVELOPE_OFFSET + len(raw)] = raw
        else:
            self.command[META_OFFSET:ENVELOPE_OFFSET] = b'\x00' * 16
        self.put(8, self.guard)

    def legacy_present(self):
        if self.legacy_status is None:
            return False
        guard = struct.unpack_from('<I', self.legacy_status, 8)[0]
        raw = bytes(self.legacy_status[:20])
        magic, version, copied_guard, epoch, hb = struct.unpack('<5I', raw)
        after = struct.unpack_from('<I', self.legacy_status, 8)[0]
        if guard & 1 or guard != after or guard != copied_guard or magic != MAGIC or version != 1:
            return False
        # An old companion can initialise status but fail to open its old
        # command mapping, so it may never publish a heartbeat. Its release
        # handler clears magic. This is a version diagnostic, never live data.
        return True

    def poll(self):
        guard = struct.unpack_from('<I', self.status, 8)[0]
        raw = bytes(self.status[:1024])
        after = struct.unpack_from('<I', self.status, 8)[0]
        magic, version, copied_guard, epoch, hb, caps, state = struct.unpack_from('<7I', raw)
        if guard & 1 or guard != after or copied_guard != guard or magic != MAGIC or version != VERSION:
            old = self.legacy_present()
            return dict(alive=False, changes=None, legacy=old,
                        message='Old CSP companion detected' if old else 'Waiting for CSP companion',
                        detail='Replace apps/lua mod files and restart Assetto Corsa' if old else
                               'Install both Python and Lua app folders, then restart')
        build = struct.unpack_from('<I', raw, 1000)[0]
        if build != BUILD:
            return dict(alive=False, changes=None, build=build,
                        message='Python / CSP versions do not match',
                        detail='Python build {0}; Lua build {1}. Update both apps and refresh cache/lua.'.format(BUILD, build))
        if epoch != self.epoch:
            return dict(alive=False, changes=None, message='Waiting for CSP companion',
                        detail='Waiting for companion session synchronisation')
        now = time.monotonic()
        if hb != self.last_hb:
            self.last_hb, self.last_alive = hb, now
        result = dict(alive=now - self.last_alive < 0.35, caps=caps, state=state, build=build,
                      gas=struct.unpack_from('<f', raw, 28)[0],
                      rpm=struct.unpack_from('<f', raw, 32)[0],
                      effective_rpm=struct.unpack_from('<f', raw, 36)[0],
                      countdown=struct.unpack_from('<f', raw, 40)[0],
                      button=bool(struct.unpack_from('<I', raw, 44)[0]),
                      limiter=bool(struct.unpack_from('<I', raw, 48)[0]),
                      outlets=struct.unpack_from('<I', raw, 52)[0],
                      errors=struct.unpack_from('<I', raw, 56)[0],
                      playing=bool(struct.unpack_from('<I', raw, 60)[0]),
                      starts=struct.unpack_from('<I', raw, 64)[0],
                      tunnel=struct.unpack_from('<f', raw, 68)[0],
                      message=raw[72:456].split(b'\x00', 1)[0].decode('utf-8', 'replace'),
                      detail=raw[456:840].split(b'\x00', 1)[0].decode('utf-8', 'replace'),
                      input_source=raw[840:1000].split(b'\x00', 1)[0].decode('utf-8', 'replace'),
                      changes=None)
        if not result['alive']:
            result['message'] = 'CSP companion disconnected'
            result['detail'] = 'Restart Assetto Corsa or check CSP companion logs'
            return result
        ui_guard = struct.unpack_from('<I', self.status, UI_OFFSET)[0]
        ui_raw = bytes(self.status[UI_OFFSET:UI_VALUES + 4 * len(KEYS)])
        ui_after = struct.unpack_from('<I', self.status, UI_OFFSET)[0]
        sequence = struct.unpack_from('<I', ui_raw, 4)[0]
        if not ui_guard & 1 and ui_guard == ui_after and struct.unpack_from('<I', ui_raw)[0] == ui_guard and sequence != self.ui_sequence:
            result['changes'] = dict((key, struct.unpack_from(
                '<I' if key in INTS else '<f', ui_raw, UI_VALUES - UI_OFFSET + index * 4)[0])
                for index, key in enumerate(KEYS))
            self.ui_sequence = sequence
        capture_guard = struct.unpack_from('<I', self.status, CAPTURE_OFFSET)[0]
        capture_raw = bytes(self.status[CAPTURE_OFFSET:CAPTURE_OFFSET + 608])
        capture_after = struct.unpack_from('<I', self.status, CAPTURE_OFFSET)[0]
        copied, sequence, request, state = struct.unpack_from('<4I', capture_raw)
        if not capture_guard & 1 and capture_guard == capture_after and copied == capture_guard:
            result['capture'] = dict(sequence=sequence, request=request, state=state,
                message=capture_raw[352:608].split(b'\x00', 1)[0].decode('utf-8', 'replace'))
            if state == 2 and self.capture_active and request == self.capture_request and sequence != self.capture_result_sequence:
                try:
                    result['assignment'] = decode_binding(capture_raw[16:352])
                    if result['assignment'] is None:
                        raise ValueError('Captured binding is missing')
                except ValueError:
                    result['capture']['message'] = 'Invalid binding received; reassign the launch button'
                self.capture_result_sequence = sequence
        return result

    def close(self):
        self.put(28, 0)
        self.put(0, 0)
        for mapping in (self.command, self.status, self.legacy_status):
            if hasattr(mapping, 'close'):
                mapping.close()
