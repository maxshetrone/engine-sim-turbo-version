"""Discover PCM WAV files, measure conservative peaks, avoid recent repeats."""
import array
import collections
from contextlib import closing
import json
import os
import re
import sys
import wave

NAME = re.compile(r'^backfire_([0-9]+)\.wav$', re.IGNORECASE)


class Library(object):
    def __init__(self, directory, rng, log):
        self.directory, self.rng, self.log = directory, rng, log
        self.samples = []
        self.recent = collections.deque()
        self.rejected = []

    def scan(self):
        samples, rejected = [], []
        self.recent.clear()
        try:
            with open(os.path.join(self.directory, 'sounds.json'), 'r', encoding='utf-8') as f:
                metadata = json.load(f)
            if not isinstance(metadata, dict):
                metadata = {}
        except FileNotFoundError:
            metadata = {}
        except Exception as e:
            self.log('Optional sounds.json ignored: ' + str(e))
            metadata = {}
        try:
            names = os.listdir(self.directory)
        except OSError as e:
            self.log('Sound directory unavailable: ' + str(e))
            self.samples = []
            return
        for name in names:
            if not NAME.match(name):
                continue
            try:
                # Wave_read only gained context-manager support in Python 3.4.
                with closing(wave.open(os.path.join(self.directory, name), 'rb')) as w:
                    if (w.getcomptype() != 'NONE' or w.getsampwidth() != 2 or
                            w.getnchannels() not in (1, 2) or
                            not 8000 <= w.getframerate() <= 192000):
                        raise ValueError('use PCM 16-bit mono/stereo WAV, 8-192 kHz')
                    duration = w.getnframes() / float(w.getframerate())
                    if duration <= 0:
                        raise ValueError('empty WAV')
                    peak, frames_read = 0, 0
                    while True:
                        raw = w.readframes(16384)
                        if not raw:
                            break
                        frames_read += len(raw) // (2 * w.getnchannels())
                        data = array.array('h')
                        data.frombytes(raw)
                        if sys.byteorder != 'little':
                            data.byteswap()
                        peak = max(peak, max(abs(v) for v in data))
                    if frames_read != w.getnframes():
                        raise ValueError('truncated WAV')
                    if peak == 0:
                        raise ValueError('silent WAV')
                entry = metadata.get(name, {})
                kind = entry.get('kind', 'any') if isinstance(entry, dict) else 'any'
                if kind not in ('any', 'crackle', 'pop', 'bang'):
                    kind = 'any'
                samples.append(dict(name=name, duration=duration, peak=peak / 32768.0,
                                    kind=kind))
            except Exception as e:
                rejected.append(name)
                self.log('Skipping ' + name + ': ' + str(e))
        self.samples = sorted(samples, key=lambda x: (int(NAME.match(x['name']).group(1)), x['name']))
        self.rejected = rejected
        self.log('Sound scan: {0} accepted, {1} rejected'.format(len(samples), len(rejected)))

    def choose(self, intensity):
        if not self.samples:
            return None
        candidates = [s for s in self.samples if s['name'] not in self.recent]
        if not candidates:
            candidates = self.samples
        target = 'bang' if intensity > 0.65 else ('pop' if intensity > 0.30 else 'crackle')
        weights = [3.0 if s['kind'] == target else (1.5 if s['kind'] == 'any' else 0.35)
                   for s in candidates]
        point = self.rng.random() * sum(weights)
        chosen = candidates[-1]
        for sample, weight in zip(candidates, weights):
            point -= weight
            if point <= 0:
                chosen = sample
                break
        self.recent.append(chosen['name'])
        while len(self.recent) > min(3, len(self.samples) - 1):
            self.recent.popleft()
        return chosen
