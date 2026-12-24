"""Unified AC 1.16 Python app; two original, independent Python 3.3.5 runtimes.

The app shares environmental preferences, NEVER sound gain, source handles or
RPM/activation code. CSP flame colour picker lives in the unified Lua panel.
"""
import os
import sys
import time
import traceback
import shutil
import ac
import acsys

DIRECTORY = os.path.dirname(os.path.abspath(__file__))
if DIRECTORY not in sys.path:
    sys.path.insert(0, DIRECTORY)
from bf_runtime import Runtime as BackfireRuntime
from lc_runtime import Runtime as LaunchRuntime
from lc_binding import binding_label
from car_presets import Presets

APP_NAME = 'Backfire & Launch Control Sound Mod By Liamoxo'
backfire = None
launch = None
car_presets = None
app = None
handles = {}
sections = {'backfire': [], 'launch': [], 'global': []}
controls = {'backfire': {}, 'launch': {}, 'global': {}}
callbacks = []
labels = {}
active_section = 'backfire'
sound_category = 0
sound_page = [0, 0]
sound_rows = []
last_sound_browser_car = None
updating_ui = False
elapsed_ui = 0.0
last_error = -100.0
last_preset_error = -100.0


def _log(message):
    ac.log('[Liamoxo Unified] ' + message)


def _copy_first_run_settings():
    """Read legacy preferences without writing or deleting original installs.

    New config names prevent the two independent Runtime settings objects from
    overwriting each other. Previous user preferences take precedence over the
    supplied launch preset and over built-in defaults.
    """
    parent = os.path.dirname(DIRECTORY)
    for old_id, target in (('BackfireSoundModByLiamoxo', 'backfire_settings.json'),
                           ('LaunchControlSoundModByLiamoxo', 'launch_settings.json')):
        new_path = os.path.join(DIRECTORY, target)
        if os.path.isfile(new_path):
            continue
        old_path = os.path.join(parent, old_id, 'settings.json')
        if os.path.isfile(old_path):
            try:
                shutil.copyfile(old_path, new_path)
                _log('Copied previous preferences: ' + target)
                continue
            except Exception as exc:
                _log('Could not migrate ' + target + ': ' + str(exc))
        if target == 'launch_settings.json':
            preset = os.path.join(DIRECTORY, 'defaults', 'launch_settings_from_supplied_archive.json')
            if os.path.isfile(preset):
                try:
                    shutil.copyfile(preset, new_path)
                    _log('Initial launch preferences loaded from supplied archive')
                except Exception as exc:
                    _log('Could not use launch preset: ' + str(exc))


def label(section, text, x, y, size=13):
    h = ac.addLabel(app, text)
    ac.setPosition(h, x, y)
    ac.setFontSize(h, size)
    sections[section].append(h)
    return h


def button(section, name, text, x, y, width, action, height=27):
    h = ac.addButton(app, text)
    ac.setPosition(h, x, y)
    ac.setSize(h, width, height)
    ac.setFontSize(h, 13)
    callbacks.append(action)
    ac.addOnClickedListener(h, action)
    sections[section].append(h)
    if name:
        controls[section][name] = h
    return h


def spinner(section, key, text, y, lo, hi, step, provider, handler, ms=False):
    label(section, text, 20, y + 3)
    h = ac.addSpinner(app, '')
    ac.setPosition(h, 302, y)
    ac.setSize(h, 191, 26)
    ac.setRange(h, lo, hi)
    ac.setStep(h, step)
    current = provider()[key]
    if ms:
        current = current * 1000
    ac.setValue(h, current)
    def on_value(*args):
        if not updating_ui:
            value = ac.getValue(h)
            if ms:
                value = value / 1000.0
            handler({key: value})
    callbacks.append(on_value)
    ac.addOnValueChangeListener(h, on_value)
    sections[section].append(h)
    controls[section][key] = h


def change_backfire(changes):
    # Backfire and launch have independent flame ON/OFF states. Their flame
    # appearance continues to come from the same CSP colour-picker settings.
    if backfire is not None and not updating_ui:
        backfire.settings.update(changes)


def change_launch(changes):
    if launch is not None and not updating_ui:
        launch.change(changes)
        _sync_environment()


def _sync_environment():
    """One reverb enable switch for the two *unchanged* audio engines.

    The rest of the global reverb values already flow through LaunchRuntime's
    existing shared-memory command and the CSP shared module. Do not sync gain.
    """
    if backfire is not None and launch is not None:
        value = bool(launch.settings.values['reverb'])
        if backfire.settings.values['reverb'] != value:
            backfire.settings.update({'reverb': value})


def save_car_preset(*args):
    if car_presets is None:
        return
    try:
        car_presets.save_current()
    except Exception as exc:
        _log('Car preset save failed (sound engines unaffected): ' + str(exc))
    refresh_ui()


def toggle_bf(key):
    def action(*args):
        change_backfire({key: not backfire.settings.values[key]})
    return action


def toggle_lc(key):
    def action(*args):
        change_launch({key: not launch.settings.values[key]})
    return action


def next_style(*args):
    change_backfire({'style': (backfire.settings.values['style'] + 1) % 3})


def select_section(name):
    def action(*args):
        global active_section
        active_section = name
        for section in sections:
            for handle in sections[section]:
                ac.setVisible(handle, 1 if section == name else 0)
        refresh_ui()
    return action


def choose_category(category):
    def action(*args):
        global sound_category
        sound_category = category
        refresh_ui()
    return action


def change_page(delta):
    def action(*args):
        sound_page[sound_category] += delta
        refresh_ui()
    return action


def choose_row(index):
    def action(*args):
        if launch is None:
            return
        group = launch.library.sounds[sound_category]
        chosen = sound_page[sound_category] * 4 + index
        if chosen < len(group):
            launch.choose(sound_category, group[chosen]['name'])
            refresh_ui()
    return action


def open_companion(*args):
    if launch is not None:
        launch.open_companion()


def assign_button(*args):
    if launch is not None:
        launch.assign_button()
        refresh_ui()


def reload_backfire(*args):
    if backfire is not None:
        backfire.reload()


def test_backfire(*args):
    if backfire is not None:
        backfire.test_pending = True


def reload_launch(*args):
    if launch is not None:
        launch.reload()
        sound_page[0] = sound_page[1] = 0
        refresh_ui()


def acMain(ac_version):
    global app, backfire, launch, car_presets
    app = ac.newApp(APP_NAME)
    ac.setTitle(app, APP_NAME)
    ac.setSize(app, 514, 742)
    ac.setBackgroundOpacity(app, 0.94)
    # Tab controls stay visible on all three pages.
    for name, text, x, width in (('backfire', 'Exhaust Backfire', 12, 158),
                                  ('launch', 'Launch Control', 176, 158),
                                  ('global', 'Global Settings', 340, 161)):
        h = ac.addButton(app, text)
        ac.setPosition(h, x, 38)
        ac.setSize(h, width, 30)
        callbacks.append(select_section(name))
        ac.addOnClickedListener(h, callbacks[-1])
        handles[name] = h
    try:
        _copy_first_run_settings()
        backfire = BackfireRuntime(DIRECTORY, ac, acsys)
        launch = LaunchRuntime(DIRECTORY, lambda line: _log('[Launch Control] ' + line))
        _sync_environment()
        # Preset failure must not stop either of the two original sound mods.
        try:
            car_presets = Presets(DIRECTORY, backfire, launch, _log)
        except Exception as exc:
            car_presets = None
            _log('Car preset manager unavailable: ' + str(exc))
    except Exception:
        _log('Initialisation failed:\n' + traceback.format_exc())
        if backfire is not None:
            try:
                backfire.close()
            except Exception:
                pass
        backfire, launch = None, None
        error = ac.addLabel(app, 'Startup failed. See logs/py_log.txt')
        ac.setPosition(error, 18, 94)
        return APP_NAME

    # BACKFIRE: sound engine and its enable/volume parameters remain independent.
    label('backfire', 'EXHAUST BACKFIRE SETTINGS', 20, 82, 15)
    labels['bf_status'] = label('backfire', '', 20, 107, 12)
    button('backfire', 'enabled', 'Mod: ON', 20, 139, 229, toggle_bf('enabled'))
    button('backfire', 'flames', 'Exhaust Flames: ON', 264, 139, 229, toggle_bf('flames'))
    for key, title, y, lo, hi, step in (
            ('volume', 'Backfire Volume (%)', 180, 0, 500, 1),
            ('interior', 'Backfire Cockpit Volume (%)', 216, 0, 500, 1),
            ('activity', 'Backfire Activity (%)', 252, 0, 100, 1),
            ('min_rpm', 'Minimum RPM', 288, 0, 12000, 50),
            ('max_rpm', 'Maximum RPM', 324, 0, 12000, 50),
            ('density', 'Event Density (%)', 402, 25, 200, 1),
            ('duration', 'Initial Burst Decay (%)', 438, 25, 200, 1)):
        spinner('backfire', key, title, y, lo, hi, step,
                lambda: backfire.settings.values, change_backfire)
    button('backfire', 'style', 'Style: Street Performance', 20, 363, 473, next_style)
    button('backfire', 'debug', 'Debug: OFF', 20, 481, 473, toggle_bf('debug'))
    button('backfire', 'reload', 'Reload Backfire WAVs', 20, 523, 229, reload_backfire)
    button('backfire', 'test', 'Test Backfire Audio', 264, 523, 229, test_backfire)
    labels['bf_library'] = label('backfire', '', 20, 570, 12)
    labels['bf_telemetry'] = label('backfire', '', 20, 593, 12)
    labels['bf_backend'] = label('backfire', '', 20, 616, 12)
    label('backfire', 'Flame colour, size and reverb are in Global Settings.', 20, 663, 12)

    # LAUNCH: original limiter/sound controls and independent volume controls.
    label('launch', 'LAUNCH CONTROL SETTINGS', 20, 82, 15)
    labels['lc_status'] = label('launch', '', 20, 107, 12)
    button('launch', 'enabled', 'Mod: OFF', 20, 135, 229, toggle_lc('enabled'))
    button('launch', 'flames', 'Exhaust Flames: ON', 264, 135, 229, toggle_lc('flames'))
    button('launch', 'assign', 'PRESS ANY BUTTON TO ASSIGN LAUNCH CONTROL',
           20, 172, 473, assign_button, 31)
    labels['lc_binding'] = label('launch', '', 20, 208, 11)
    for key, title, y, lo, hi, step in (
            ('rpm', 'Launch Control RPM', 236, 1500, 18000, 50),
            ('volume', 'Launch Volume (%)', 273, 0, 500, 1),
            ('interior', 'Launch Cockpit Volume (%)', 310, 0, 500, 1)):
        spinner('launch', key, title, y, lo, hi, step,
                lambda: launch.settings.values, change_launch)
    labels['lc_selected'] = label('launch', '', 20, 352, 12)
    button('launch', 'car_category', 'Engine Launch Sounds', 20, 385, 229, choose_category(0))
    button('launch', 'generic_category', 'Generic 2-Step Sounds', 264, 385, 229, choose_category(1))
    for i in range(4):
        h = button('launch', 'sound_%d' % i, '(sound)', 20, 421 + 35*i, 473, choose_row(i), 31)
        sound_rows.append(h)
    button('launch', 'previous', '< Previous', 20, 570, 164, change_page(-1))
    labels['sound_page'] = label('launch', '', 219, 574, 12)
    button('launch', 'next', 'Next >', 329, 570, 164, change_page(1))
    button('launch', 'reload', 'Reload Launch WAVs', 20, 608, 473, reload_launch)
    labels['lc_telemetry'] = label('launch', '', 20, 648, 12)
    labels['lc_backend'] = label('launch', '', 20, 675, 11)

    # GLOBAL: one owner of reverb/tunnel preferences, in LaunchRuntime settings.
    label('global', 'GLOBALLY SHARED SETTINGS', 20, 82, 15)
    label('global', 'Applies equally to backfire and launch control.', 20, 110, 12)
    button('global', 'reverb', 'Environmental Reverb: ON', 20, 143, 229, toggle_lc('reverb'))
    button('global', 'tunnel', 'Tunnel Reverb: ON', 264, 143, 229, toggle_lc('tunnel'))
    for key, title, y, lo, hi, step, ms in (
            ('strength', 'Extra Reverb Strength (%)', 198, 0, 100, 1, False),
            ('decay', 'Reverb Decay (ms)', 239, 200, 3000, 50, True),
            ('reflection_delay', 'Reflection Delay (ms)', 280, 5, 80, 1, False),
            ('tunnel_intensity', 'Tunnel Intensity (%)', 321, 0, 200, 1, False)):
        spinner('global', key, title, y, lo, hi, step,
                lambda: launch.settings.values, change_launch, ms=ms)
    button('global', 'csp', 'OPEN COLOUR PICKER / FLAME CUSTOMISATION',
           20, 385, 473, open_companion, 34)
    label('global', 'The CSP window contains the original full-colour spectrum', 20, 435, 12)
    label('global', 'picker, HEX/RGB controls, flame length/size/brightness,', 20, 455, 12)
    label('global', 'tunnel probes, DSP diagnostics and reverb tuning.', 20, 475, 12)
    label('global', 'Volume and cockpit volume are NOT linked.', 20, 521, 13)
    labels['global_health'] = label('global', '', 20, 557, 12)
    label('global', 'VEHICLE-SPECIFIC CAR PRESETS', 20, 587, 15)
    labels['preset_car'] = label('global', '', 20, 616, 12)
    button('global', 'save_preset', 'SAVE CAR PRESET',
           20, 644, 473, save_car_preset, 33)
    labels['preset_status'] = label('global', '', 20, 688, 12)
    # Hide inactive sections; no second Python app or selection popup.
    select_section('backfire')()
    return APP_NAME


def refresh_ui():
    global updating_ui
    if backfire is None or launch is None:
        return
    updating_ui = True
    try:
        for name, h in handles.items():
            ac.setText(h, ('[ ' + {'backfire':'Exhaust Backfire',
                                    'launch':'Launch Control',
                                    'global':'Global Settings'}[name] + ' ]')
                       if name == active_section else
                       {'backfire':'Exhaust Backfire', 'launch':'Launch Control',
                        'global':'Global Settings'}[name])
        bv, lv = backfire.settings.values, launch.settings.values
        for key in ('volume','interior','activity','min_rpm','max_rpm','density','duration'):
            h = controls['backfire'][key]
            if ac.getValue(h) != bv[key]: ac.setValue(h, bv[key])
        for key in ('rpm','volume','interior'):
            h = controls['launch'][key]
            if ac.getValue(h) != lv[key]: ac.setValue(h, lv[key])
        for key in ('strength','decay','reflection_delay','tunnel_intensity'):
            h = controls['global'][key]
            value = lv[key] * 1000 if key == 'decay' else lv[key]
            if ac.getValue(h) != value: ac.setValue(h, value)
        for key, title in (('enabled','Mod'),('flames','Exhaust Flames'),('debug','Debug')):
            ac.setText(controls['backfire'][key], title + ': ' + ('ON' if bv[key] else 'OFF'))
        ac.setText(controls['backfire']['style'], 'Style: ' +
                   ('Subtle','Street Performance','Aggressive')[bv['style']])
        for key, title in (('enabled','Mod'),('flames','Exhaust Flames')):
            ac.setText(controls['launch'][key], title + ': ' + ('ON' if lv[key] else 'OFF'))
        for key, title in (('reverb','Environmental Reverb'),('tunnel','Tunnel Reverb')):
            ac.setText(controls['global'][key], title + ': ' + ('ON' if lv[key] else 'OFF'))
        ac.setText(labels['bf_status'], backfire.status[:90])
        ac.setText(labels['bf_library'], 'WAVs: {0} valid / {1} rejected  |  Events: {2}'.format(
            len(backfire.library.samples),len(backfire.library.rejected),backfire.engine.total_events))
        if backfire.frame:
            ac.setText(labels['bf_telemetry'], 'RPM {0:.0f} | Throttle {1:.0f}% | Activity {2:.0f}%'.format(
                backfire.frame.rpm,backfire.frame.gas*100,backfire.engine.activity*100))
        bh = backfire.health
        ac.setText(labels['bf_backend'], 'CSP {0} | Outlets {1} | Played {2} | Errors {3}'.format(
            'connected' if bh.get('alive') else 'waiting',bh.get('outlets',0),
            bh.get('played',0),bh.get('errors',0)))
        h = launch.health
        ac.setText(labels['lc_status'], launch.status[:85])
        ac.setText(controls['launch']['assign'],
                   'LISTENING... CLICK AGAIN TO CANCEL' if launch.capture_pending
                   else 'PRESS ANY BUTTON TO ASSIGN LAUNCH CONTROL')
        binding = binding_label(lv['binding'])
        capture = h.get('capture', {})
        if launch.capture_pending:
            binding = capture.get('message') or 'Listening for a controller button'
        ac.setText(labels['lc_binding'], binding[:90])
        selected = lv['car_sound' if lv['category']==0 else 'generic_sound']
        ac.setText(labels['lc_selected'], 'Selected: ' + (selected or 'No sound selected'))
        group = launch.library.sounds[sound_category]
        pages = max(1, (len(group) + 3)//4)
        sound_page[sound_category] = max(0,min(pages - 1,sound_page[sound_category]))
        ac.setText(labels['sound_page'], '{0} / {1}'.format(sound_page[sound_category]+1,pages))
        for i, control in enumerate(sound_rows):
            idx = sound_page[sound_category]*4 + i
            valid = idx < len(group)
            ac.setVisible(control, int(valid and active_section == 'launch'))
            if valid:
                item = group[idx]
                chosen = lv['category'] == sound_category and selected == item['name']
                ac.setText(control, ('[SELECTED] ' if chosen else '') + item['label'])
        ac.setVisible(controls['launch']['previous'],
                      int(active_section == 'launch' and sound_page[sound_category] > 0))
        ac.setVisible(controls['launch']['next'],
                      int(active_section == 'launch' and sound_page[sound_category]+1 < pages))
        ac.setText(controls['launch']['car_category'],
                   ('[ ' if sound_category == 0 else '') + 'Engine Launch Sounds' +
                   (' ]' if sound_category == 0 else ''))
        ac.setText(controls['launch']['generic_category'],
                   ('[ ' if sound_category == 1 else '') + 'Generic 2-Step Sounds' +
                   (' ]' if sound_category == 1 else ''))
        ac.setText(labels['lc_telemetry'], 'RPM {0:.0f} | Target {1:.0f} | Throttle {2:.0f}%'.format(
            h.get('rpm',0),h.get('effective_rpm',0),h.get('gas',0)*100))
        ac.setText(labels['lc_backend'], 'CSP: {0} | Physics {1} | Loops {2} | WAVs {3}/{4}'.format(
            'connected' if h.get('alive') else 'waiting',
            'available' if h.get('caps',0)&1 else 'unavailable',h.get('starts',0),
            len(launch.library.sounds[0]),len(launch.library.sounds[1])))
        ac.setText(labels['global_health'],
                   'Backfire CSP: {0}  |  Launch CSP: {1}'.format(
            'connected' if bh.get('alive') else 'waiting',
            'connected' if h.get('alive') else 'waiting'))
        if car_presets is None:
            ac.setText(labels['preset_car'], 'Car: Preset service unavailable')
            ac.setText(labels['preset_status'], 'See logs/py_log.txt for details')
        else:
            ac.setText(labels['preset_car'], 'Car ID: ' +
                       (car_presets.car_id or 'Waiting for AC / CSP identification')[:65])
            ac.setText(labels['preset_status'], car_presets.message[:78])
    finally:
        updating_ui = False


def acUpdate(deltaT):
    global elapsed_ui, last_error, last_preset_error
    global last_sound_browser_car, sound_category
    if backfire is None or launch is None:
        return
    try:
        dt = float(deltaT)
        launch.update(dt)
        _sync_environment()
        backfire.update(dt)
        if car_presets is not None:
            try:
                car_presets.update(backfire.telemetry.session)
                if (car_presets.car_id and
                        car_presets.car_id != last_sound_browser_car):
                    last_sound_browser_car = car_presets.car_id
                    sound_category = launch.settings.values['category']
                    selected = launch.settings.values[
                        'car_sound' if sound_category == 0 else 'generic_sound']
                    sound_page[sound_category] = 0
                    for index, sound in enumerate(launch.library.sounds[sound_category]):
                        if sound['name'] == selected:
                            sound_page[sound_category] = index // 4
                            break
            except Exception as exc:
                # Never drop a launch limiter frame for a failed preset lookup.
                car_presets.message = 'Preset read failed; see py_log.txt'
                now = time.monotonic()
                if now - last_preset_error > 5:
                    last_preset_error = now
                    _log('Car preset update failed: ' + str(exc))
        elapsed_ui += max(0.0, dt)
        if elapsed_ui >= 0.12:
            elapsed_ui = 0.0
            refresh_ui()
    except Exception:
        # Do not continue a previously armed launch limiter after a Python error.
        try:
            launch.bridge.tick(False)
        except Exception:
            pass
        try:
            backfire.bridge.put_int(80, 0)
            backfire.engine.reset('Runtime error')
        except Exception:
            pass
        now = time.monotonic()
        if now - last_error > 5:
            last_error = now
            _log('Runtime error:\n' + traceback.format_exc())


def acShutdown():
    if car_presets is not None:
        try:
            car_presets.close()
        except Exception as exc:
            _log('Preset cleanup failed: ' + str(exc))
    if launch is not None:
        launch.close()
    if backfire is not None:
        backfire.close()
