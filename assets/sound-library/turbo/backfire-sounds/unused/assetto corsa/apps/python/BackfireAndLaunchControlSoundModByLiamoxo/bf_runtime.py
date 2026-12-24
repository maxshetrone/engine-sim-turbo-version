import os
import random
import time
from bf_bridge import Bridge
from bf_core import Engine
from bf_samples import Library
from bf_settings import Settings
from bf_telemetry import Telemetry


class Runtime(object):
    def __init__(self, directory, ac, acsys):
        self.ac = ac
        self.directory = directory
        self.settings = Settings(os.path.join(directory, 'backfire_settings.json'), self.log)
        self.engine = Engine(random.Random())
        self.library = Library(os.path.join(directory, 'Backfire Sounds'),
                               random.Random(), self.log)
        self.library.scan()
        self.bridge = Bridge(self.log)
        try:
            self.telemetry = Telemetry(ac, acsys, self.log)
        except Exception:
            self.bridge.close()
            raise
        self.reload_generation = 1
        self.elapsed = 0.0
        self.save_time = time.monotonic()
        self.error_time = -100.0
        self.health = dict(alive=False, played=0, errors=0, outlets=0, dropped=0)
        self.frame = None
        self.status = 'Waiting for CSP companion'
        self.test_pending = False
        self.was_alive = False
        self.log('Engine ready; player-only telemetry; no vehicle writes')

    def log(self, message):
        self.ac.log('[Backfire Sound Mod By Liamoxo] ' + message)

    def reload(self):
        self.library.scan()
        self.reload_generation += 1
        self.engine.reset('Sound library reloaded')

    def update(self, dt):
        self.elapsed += max(0.0, min(float(dt), 0.25))
        self.health = self.bridge.poll(dt)
        if self.health.get('changes'):
            self.settings.update(self.health['changes'])
        if self.health.get('reload'):
            self.reload()
        if self.health.get('test'):
            self.test_pending = True
        if self.health['alive'] != self.was_alive:
            self.engine.reset('Companion connection changed')
            self.was_alive = self.health['alive']
        self.frame, changed = self.telemetry.read(self.health['alive'] and self.health['session'])
        if changed:
            self.engine.reset('Vehicle / session / position changed')
        settings = self.settings.values
        events = self.engine.update(self.frame, dt, settings)
        if self.test_pending:
            # Test only while live and enabled. Test audio bypasses RPM/release;
            # always suppress flames so it cannot be mistaken for simulation.
            if self.frame.active and settings['enabled']:
                events.append(dict(intensity=0.65, flame_time=0.0, initial=True, test=True))
            self.test_pending = False
        for event in events:
            sample = self.library.choose(event['intensity'])
            if sample:
                output_settings = settings
                if event.get('test'):
                    output_settings = dict(settings, flames=False)
                self.bridge.send(sample, event, output_settings, self.elapsed)
                if settings['debug']:
                    self.log('Event: {0}, intensity {1:.2f}, RPM {2:.0f}'.format(
                        sample['name'], event['intensity'], self.frame.rpm))
        if not self.health['alive']:
            self.status = 'Enable the CSP companion'
        elif not self.library.samples:
            self.status = 'No compatible backfire WAV files'
        elif not settings['enabled']:
            self.status = 'Disabled'
        elif not self.frame.active:
            self.status = 'Paused / menu / replay / inactive'
        else:
            self.status = self.engine.reason
        self.bridge.publish(settings, self.elapsed, len(self.library.samples),
                            self.reload_generation, self.frame.active, self.engine)
        if time.monotonic() - self.save_time > 1.0:
            self.settings.save()
            self.save_time = time.monotonic()

    def close(self):
        self.settings.save()
        self.bridge.close()
        self.telemetry.close()
