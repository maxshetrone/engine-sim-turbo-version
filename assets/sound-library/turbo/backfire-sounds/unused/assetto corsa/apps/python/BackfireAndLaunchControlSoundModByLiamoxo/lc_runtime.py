"""Python owns preferences/library/UI; CSP owns frame-synchronous driving work."""
import os
import time
from lc_settings import Settings
from lc_sounds import Library, Analysis
from lc_bridge import Bridge


class Runtime(object):
    def __init__(self, directory, log, bridge=None):
        self.log = log
        self.settings = Settings(os.path.join(directory, 'launch_settings.json'), log)
        self.library = Library(directory)
        self.bridge = bridge if bridge is not None else Bridge()
        self.analysis, self.selected_key, self.error = None, None, ''
        self.health, self.changed = dict(alive=False), True
        self.capture_pending = False
        self.binding_error = ''
        self.save_time = time.monotonic()
        for category, key in ((0, 'car_sound'), (1, 'generic_sound')):
            if not self.settings.values[key] and self.library.sounds[category]:
                self.settings.update({key: self.library.sounds[category][0]['name']})
        self.select_current()
        self.bridge.publish(self.settings.values, self.analysis)
        self.changed = False

    def select_current(self):
        values = self.settings.values
        name = values['car_sound' if values['category'] == 0 else 'generic_sound']
        key = (values['category'], name, self.bridge.reload)
        if key == self.selected_key:
            return
        if self.analysis:
            self.analysis.close()
        self.analysis, self.selected_key, self.error = None, key, ''
        info = self.library.find(values['category'], name)
        if info:
            try:
                self.analysis = Analysis(info)
            except Exception as exc:
                self.error = str(exc)
        elif name:
            self.error = 'Selected sound is missing or incompatible: ' + name
        else:
            self.error = 'No sound selected; add WAVs and reload the library'
        self.changed = True

    def change(self, changes):
        if self.settings.update(changes):
            self.select_current()
            self.changed = True
            # Publish UI disable/RPM/input changes immediately, not on UI refresh.
            self.bridge.publish(self.settings.values, self.analysis)
            self.changed = False

    def choose(self, category, name):
        if self.library.find(category, name):
            self.change({'category': category,
                         'car_sound' if category == 0 else 'generic_sound': name})

    def reload(self):
        self.library.scan()
        self.bridge.reload = (self.bridge.reload + 1) & 0xFFFFFFFF
        self.select_current()
        self.bridge.publish(self.settings.values, self.analysis)
        self.changed = False

    def open_companion(self):
        self.bridge.focus = (self.bridge.focus + 1) & 0xFFFFFFFF
        self.changed = True

    def assign_button(self):
        if self.capture_pending:
            self.bridge.cancel_capture()
            self.capture_pending = False
        else:
            self.bridge.begin_capture()
            self.capture_pending = True
        self.bridge.publish(self.settings.values, self.analysis)
        self.changed = False

    def update(self, dt):
        self.health = self.bridge.poll()
        capture = self.health.get('capture', {})
        if capture.get('request') == self.bridge.capture_request:
            assignment = self.health.get('assignment')
            if assignment is not None:
                self.change({'binding': assignment})
                if self.settings.save():
                    self.binding_error = ''
                else:
                    self.binding_error = 'Button assigned; save failed. Check logs/py_log.txt.'
                self.bridge.capture_ack = capture['sequence']
                self.bridge.capture_active = False
                self.changed = True
                self.capture_pending = False
            elif capture.get('state') in (3, 4, 5):
                self.capture_pending = False
                if self.bridge.capture_active:
                    self.bridge.capture_active = False
                    self.changed = True
        if self.health.get('changes') is not None:
            self.change(self.health['changes'])
            # Acknowledgment is needed even when sanitisation makes this a no-op.
            self.changed = True
        if self.analysis and not self.analysis.done:
            try:
                if self.analysis.advance():
                    self.changed = True
            except Exception as exc:
                self.analysis.close()
                self.analysis, self.error = None, str(exc)
                self.changed = True
                self.log('Sound analysis failed: ' + self.error)
        if self.changed:
            self.bridge.publish(self.settings.values, self.analysis)
            self.changed = False
        self.bridge.tick(0 < dt <= 0.25)
        now = time.monotonic()
        if now - self.save_time >= 1.0:
            if self.settings.save():
                self.binding_error = ''
            self.save_time = now

    @property
    def status(self):
        if not self.health.get('alive'):
            return self.health.get('message', 'Waiting for CSP companion')
        return self.health.get('message', 'Initialising')

    def close(self):
        self.bridge.close()
        if self.analysis:
            self.analysis.close()
        self.settings.save()
