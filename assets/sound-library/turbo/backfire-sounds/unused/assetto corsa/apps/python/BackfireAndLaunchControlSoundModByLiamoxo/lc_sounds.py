"""Read-only WAV discovery and incremental amplitude analysis. Never rewrites WAVs."""
import array
import math
import os
import re
import struct
import sys
import time

CATEGORIES = ('Car Engine Launch Sounds', 'Generic 2 Step Sounds')
MAX_BINS = 4096  # Analysis resolution only; no limit on sound count or length.


def inspect_wav(path):
    length = os.path.getsize(path)
    fmt, data = None, None
    with open(path, 'rb') as stream:
        header = stream.read(12)
        if len(header) != 12 or header[:4] != b'RIFF' or header[8:] != b'WAVE':
            raise ValueError('Not a RIFF WAVE file')
        end = struct.unpack_from('<I', header, 4)[0] + 8
        if end > length:
            raise ValueError('Truncated RIFF data')
        while stream.tell() + 8 <= end:
            tag, size = struct.unpack('<4sI', stream.read(8))
            offset = stream.tell()
            if offset + size > end:
                raise ValueError('Truncated WAV chunk')
            if tag == b'fmt ':
                raw = stream.read(min(size, 64))
                if len(raw) < 16:
                    raise ValueError('Incomplete format chunk')
                code, channels, rate, byte_rate, block, bits = struct.unpack_from('<HHIIHH', raw)
                if code == 65534:
                    if len(raw) < 40 or raw[26:40] != b'\x00\x00\x00\x00\x10\x00\x80\x00\x00\xaa\x00\x38\x9b\x71':
                        raise ValueError('Unsupported extensible WAV format')
                    code = struct.unpack_from('<H', raw, 24)[0]
                if channels not in (1, 2) or not 8000 <= rate <= 192000:
                    raise ValueError('Use mono/stereo WAV at 8 to 192 kHz')
                if code not in (1, 3) or bits not in (8, 16, 24, 32) or (code == 3 and bits != 32):
                    raise ValueError('Use PCM 8/16/24/32-bit or float32 WAV')
                if block != channels * (bits // 8) or byte_rate != rate * block:
                    raise ValueError('Invalid WAV block alignment')
                fmt = dict(code=code, channels=channels, rate=rate, block=block, bits=bits)
            elif tag == b'data' and data is None:
                data = (offset, size)
            stream.seek(offset + size + (size & 1))
        if fmt is None or data is None or data[1] == 0 or data[1] % fmt['block']:
            raise ValueError('Missing or incomplete audio frames')
    fmt.update(offset=data[0], frames=data[1] // fmt['block'], path=path,
               name=os.path.basename(path))
    fmt['duration'] = fmt['frames'] / float(fmt['rate'])
    return fmt


def waveform_stats(raw, info):
    bits, code = info['bits'], info['code']
    if bits == 8:
        values, scale = [value - 128 for value in raw], 128.0
    elif bits in (16, 32):
        kind = 'f' if code == 3 else ('h' if bits == 16 else 'i')
        values = array.array(kind)
        values.frombytes(raw)
        if sys.byteorder != 'little':
            values.byteswap()
        if code == 3 and any(not math.isfinite(value) for value in values):
            raise ValueError('Non-finite WAV audio')
        scale = 1.0 if code == 3 else float(1 << (bits - 1))
    else:
        values, scale = [], 8388608.0
        for index in range(0, len(raw), 3):
            value = raw[index] | (raw[index + 1] << 8) | (raw[index + 2] << 16)
            if value & 0x800000:
                value -= 0x1000000
            values.append(value)
    peak = max(abs(value) for value in values) / scale
    square_sum = sum(value * value for value in values) / (scale * scale)
    if not math.isfinite(peak) or not math.isfinite(square_sum):
        raise ValueError('Non-finite WAV audio')
    return peak, square_sum, len(values)


def amplitude(raw, info):
    return waveform_stats(raw, info)[0]


class Analysis(object):
    def __init__(self, info):
        self.info, self.envelope = info, []
        self.frames_per_bin = max(1, int(math.ceil(info['frames'] / float(MAX_BINS))),
                                  int(round(info['rate'] * 0.01)))
        self.step = self.frames_per_bin / float(info['rate'])
        self.stream = open(info['path'], 'rb')
        self.stream.seek(info['offset'])
        self.remaining, self.peak, self.done = info['frames'], 0.0, False
        self.bin_frames, self.bin_squares, self.bin_samples = 0, 0.0, 0

    def advance(self, budget=0.003):
        deadline = time.monotonic() + budget
        while self.remaining and time.monotonic() < deadline:
            count = min(self.frames_per_bin - self.bin_frames, self.remaining, 1024)
            raw = self.stream.read(count * self.info['block'])
            if len(raw) != count * self.info['block']:
                self.close()
                raise ValueError('WAV changed or truncated during analysis')
            try:
                value, squares, samples = waveform_stats(raw, self.info)
            except Exception:
                self.close()
                raise
            self.peak = max(self.peak, value)
            self.bin_squares += squares
            self.bin_samples += samples
            self.bin_frames += count
            self.remaining -= count
            if self.bin_frames == self.frames_per_bin or self.remaining == 0:
                # RMS retains transient changes in heavily compressed files
                # whose maximum peak is identical in every 10 ms window.
                self.envelope.append(math.sqrt(self.bin_squares / self.bin_samples))
                self.bin_frames, self.bin_squares, self.bin_samples = 0, 0.0, 0
        if self.remaining == 0:
            self.close()
            if self.peak < 0.00001:
                raise ValueError('WAV contains only silence')
            envelope_peak = max(self.envelope)
            self.envelope = [min(1.0, value / envelope_peak) for value in self.envelope]
            self.done = True
        return self.done

    def close(self):
        if self.stream is not None:
            self.stream.close()
            self.stream = None


class Library(object):
    def __init__(self, directory):
        self.directory = directory
        self.sounds, self.rejected = [[], []], []
        self.scan()

    def scan(self):
        self.sounds, self.rejected = [[], []], []
        for category, folder in enumerate(CATEGORIES):
            directory = os.path.join(self.directory, 'Sounds', folder)
            if not os.path.isdir(directory):
                continue
            try:
                names = os.listdir(directory)
            except OSError as exc:
                self.rejected.append((folder, str(exc)))
                continue
            for name in names:
                path = os.path.join(directory, name)
                if not name.lower().endswith('.wav') or not os.path.isfile(path):
                    continue
                try:
                    if len(name.encode('utf-8')) >= 2048 or any(c in name for c in ('/', '\\', '\x00')):
                        raise ValueError('Filename cannot be sent to CSP')
                    info = inspect_wav(path)
                    info['category'], info['label'] = category, name[:-4]
                    self.sounds[category].append(info)
                except Exception as exc:
                    self.rejected.append((folder + '/' + name, str(exc)))
            self.sounds[category].sort(key=lambda item: (item['label'].casefold(), item['name']))

    def find(self, category, name):
        for info in self.sounds[category]:
            if info['name'] == name:
                return info
        return None

    def combined(self):
        """Keep folder identity even when two folders contain the same basename."""
        items = [item for group in self.sounds for item in group]
        counts = {}
        for item in items:
            key = item['label'].casefold()
            counts[key] = counts.get(key, 0) + 1
        result = []
        for item in sorted(items, key=lambda x: (x['label'].casefold(), x['name'], x['category'])):
            label = item['label']
            if counts[label.casefold()] > 1:
                label += ' [' + ('Car' if item['category'] == 0 else '2 Step') + ']'
            result.append((label, (item['category'], item['name'])))
        return result

    def menu_categories(self):
        """Group the menu by name, without changing audio's source-folder ID."""
        result = [[], []]
        for label, identity in self.combined():
            basename = identity[1][:-4].strip()
            category = 1 if re.match(r'^sound\s+[0-9]+$', basename, re.I) else 0
            result[category].append((label, identity))
        return result
