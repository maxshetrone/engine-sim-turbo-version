"""Read local car 0 and the documented AC graphics shared-memory prefix."""
import mmap
import struct
import time
from bf_core import Frame


class Telemetry(object):
    def __init__(self, ac, acsys, log):
        self.ac, self.cs, self.log = ac, acsys.CS, log
        self.graphics = mmap.mmap(-1, 12, tagname='acpmf_graphics', access=mmap.ACCESS_READ)
        self.packet = self.session = self.car_name = None
        self.last_progress = time.monotonic()
        self.last_position = None
        self.was_active = False

    def read(self, companion_live):
        packet, status, session = struct.unpack('<iii', self.graphics[:12])
        now = time.monotonic()
        changed = False
        if packet != self.packet:
            if self.packet is not None and packet < self.packet:
                changed = True
            self.packet, self.last_progress = packet, now
        name = self.ac.getCarName(0)
        if name != self.car_name or session != self.session:
            changed = True
            self.car_name, self.session = name, session
        live = status == 2 and companion_live and now - self.last_progress < 0.5
        if live != self.was_active:
            changed = True
            self.was_active = live
        try:
            p = self.ac.getCarState(0, self.cs.WorldPosition)
            p = tuple(float(x) for x in p)
            if self.last_position is not None:
                if sum((a - b) ** 2 for a, b in zip(p, self.last_position)) > 100 ** 2:
                    changed = True
            self.last_position = p
        except Exception:
            pass
        boost = 0.0
        try:
            boost = self.ac.getCarState(0, self.cs.TurboBoost)
        except Exception:
            pass
        frame = Frame(self.ac.getCarState(0, self.cs.RPM),
                      self.ac.getCarState(0, self.cs.Gas),
                      self.ac.getCarState(0, self.cs.SpeedKMH),
                      self.ac.getCarState(0, self.cs.Gear), boost, live)
        return frame, changed

    def close(self):
        self.graphics.close()
