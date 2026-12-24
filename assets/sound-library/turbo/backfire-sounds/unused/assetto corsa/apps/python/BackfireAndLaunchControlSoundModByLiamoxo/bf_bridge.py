"""Versioned single-producer ring; no disk polling in the driving loop.

All fields are little endian and 4-byte aligned. Lua is the sole writer of
CONTROL; Python is the sole writer of EVENTS. Commit a slot before publishing
its sequence. No addresses or architecture-dependent pointers are exchanged.
"""
import mmap
import os
import struct
import time

MAGIC = 0x4C424631
VERSION = 1
EVENT_NAME = 'AcTools.CSP.Liamoxo.Backfire.Events.v1'
CONTROL_NAME = 'AcTools.CSP.Liamoxo.Backfire.Control.v1'
HEADER = 128
SLOTS = 32
STRIDE = 512
SIZE = HEADER + SLOTS * STRIDE
EVENT = struct.Struct('<IIfffffI256s224x')
KEYS = ('enabled', 'flames', 'volume', 'activity', 'min_rpm', 'max_rpm',
        'style', 'density', 'duration', 'interior', 'reverb', 'debug')
BOOL_KEYS = ('enabled', 'flames', 'reverb', 'debug')
INT_KEYS = BOOL_KEYS + ('style',)


class Bridge(object):
    def __init__(self, log, events=None, control=None):
        self.log = log
        self.events = events if events is not None else mmap.mmap(
            -1, SIZE, tagname='Local\\' + EVENT_NAME, access=mmap.ACCESS_WRITE)
        try:
            # Python may create this named object before Lua. ACCESS_READ would
            # create a PAGE_READONLY object on Windows, preventing CSP from
            # opening its writable view later. Create it read/write even though
            # Python only reads its payload; Lua remains its sole writer.
            self.control = control if control is not None else mmap.mmap(
                -1, HEADER, tagname='Local\\' + CONTROL_NAME, access=mmap.ACCESS_WRITE)
        except Exception:
            self.events.close()
            raise
        self.epoch = struct.unpack('<I', os.urandom(4))[0] or 1
        self.seq = self.heartbeat = 0
        self.last_hb, self.hb_time = None, 0.0
        self.last_command = self.last_reload = self.last_test = 0
        self.now = 0.0
        self.events[:] = b'\x00' * SIZE
        self.put_int(4, VERSION)
        self.put_int(8, self.epoch)
        self.put_int(0, MAGIC)

    def put_int(self, offset, value):
        self.events[offset:offset + 4] = struct.pack('<I', int(value) & 0xFFFFFFFF)

    def put_float(self, offset, value):
        self.events[offset:offset + 4] = struct.pack('<f', float(value))

    def poll(self, dt):
        self.now = time.monotonic()
        raw = bytes(self.control[:HEADER])
        magic, version, hb, epoch, caps, ready, outlets, played, dropped, errors, command, guard = struct.unpack_from('<12I', raw)
        if magic != MAGIC or version != VERSION or epoch != self.epoch:
            self.last_hb = None
            return dict(alive=False, session=False, changes=None, reload=False, test=False,
                        outlets=0, played=played, dropped=dropped, errors=errors, caps=caps)
        if hb != self.last_hb:
            self.hb_time = self.now
            self.last_hb = hb
        alive = ready == 1 and self.now - self.hb_time < 0.5
        changes, reload_request, test_request = None, False, False
        # Guard applies only to UI payload; heartbeat/telemetry do not block it.
        guard_after = struct.unpack('<I', self.control[44:48])[0]
        if guard == guard_after and guard % 2 == 0 and command != self.last_command:
            values = {}
            for i, key in enumerate(KEYS):
                fmt = '<I' if key in INT_KEYS else '<f'
                values[key] = struct.unpack_from(fmt, raw, 48 + 4 * i)[0]
                if key in BOOL_KEYS:
                    values[key] = bool(values[key])
            changes = values
            reload_number, test_number = struct.unpack_from('<II', raw, 96)
            reload_request = reload_number != self.last_reload
            test_request = test_number != self.last_test
            self.last_reload, self.last_test = reload_number, test_number
            self.last_command = command
        return dict(alive=alive, session=struct.unpack_from('<I', raw, 104)[0] == 1,
                    changes=changes, reload=reload_request, test=test_request,
                    outlets=outlets, played=played, dropped=dropped,
                    errors=errors, caps=caps)

    def publish(self, settings, now, loaded, reload_generation, active, engine):
        self.heartbeat = (self.heartbeat + 1) & 0xFFFFFFFF
        self.put_int(16, self.heartbeat)
        for i, key in enumerate(KEYS):
            off = 20 + 4 * i
            if key in INT_KEYS:
                self.put_int(off, settings[key])
            else:
                self.put_float(off, settings[key])
        self.put_float(68, now)
        self.put_int(72, loaded)
        self.put_int(76, reload_generation)
        self.put_int(80, active)
        self.put_float(84, engine.activity)
        self.put_float(88, engine.release_strength)
        self.put_float(92, engine.rate)
        self.put_int(96, engine.total_events)

    def send(self, sample, event, settings, now):
        self.seq = (self.seq + 1) & 0xFFFFFFFF
        if self.seq == 0:
            # Wrap practically needs years; consumer uses modular differences.
            self.seq = 1
        off = HEADER + ((self.seq - 1) % SLOTS) * STRIDE
        filename = sample['name'].encode('ascii')
        if len(filename) > 255:
            raise ValueError('Filename exceeds filesystem/protocol capacity')
        gain = settings['volume'] / 100.0
        blob = EVENT.pack(0, self.epoch, now, gain, event['intensity'],
                          sample['duration'], sample['peak'], int(settings['flames']),
                          filename)
        # Publish the producer clock before the committed event sequence. A
        # consumer on another thread must never see a new event with an older
        # header clock and mistake it for a future/stale packet.
        self.put_float(68, now)
        self.events[off:off + STRIDE] = blob
        self.events[off:off + 4] = struct.pack('<I', self.seq)
        self.put_int(12, self.seq)

    def close(self):
        self.put_int(20, 0)
        self.put_int(80, 0)
        self.put_int(0, 0)
        self.control.close()
        self.events.close()
