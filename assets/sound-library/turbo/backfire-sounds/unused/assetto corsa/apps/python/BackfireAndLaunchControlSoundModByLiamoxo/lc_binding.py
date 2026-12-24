"""Validated device bindings and fixed-size transport; Python 3.3.5 compatible."""
import re
import struct

KINDS = {'joystick': 1, 'pov': 2, 'gamepad': 3, 'keyboard': 4}
WIRE_KINDS = dict((number, name) for name, number in KINDS.items())
BINDING_SIZE = 336
GUID = re.compile(r'^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\Z')
GAMEPAD_NAMES = ('D-pad Up', 'D-pad Down', 'D-pad Left', 'D-pad Right',
                 'Start', 'Back', 'Left Stick', 'Right Stick', 'Left Shoulder',
                 'Right Shoulder', 'L2', 'R2', 'A / Cross', 'B / Circle',
                 'X / Square', 'Y / Triangle', 'Home', 'Microphone / SL',
                 'Touchpad / Capture', 'SR')


def integer(value, lo, hi):
    return isinstance(value, int) and not isinstance(value, bool) and lo <= value <= hi


def normalise_binding(value):
    if not isinstance(value, dict) or not isinstance(value.get('kind'), str) or value['kind'] not in KINDS:
        return None
    kind, button = value['kind'], value.get('button')
    if not integer(button, 0, 4095 if kind == 'joystick' else 15 if kind == 'pov'
                   else 0x80000 if kind == 'gamepad' else 254):
        return None
    result = dict(kind=kind, button=button)
    if kind in ('joystick', 'pov'):
        device = value.get('device', '')
        if not isinstance(device, str):
            return None
        device = device.lower()
        bare = device[1:-1] if device.startswith('{') and device.endswith('}') else device
        if GUID.match(bare) is None:
            return None
        result['device'] = device
        if kind == 'pov':
            direction = value.get('direction')
            if not integer(direction, 0, 3):
                return None
            result['direction'] = direction
    elif kind == 'gamepad':
        slot = value.get('slot')
        if not integer(slot, 0, 7) or button < 1 or button & (button - 1):
            return None
        result['slot'] = slot
    elif button < 8 or button == 27:
        # Mouse buttons never capture the UI click; Escape is cancellation.
        return None
    name = value.get('name', '')
    if not isinstance(name, str) or '\x00' in name:
        return None
    try:
        result['name'] = name.encode('utf-8')[:255].decode('utf-8', 'ignore')
    except UnicodeError:
        return None
    return result


def encode_binding(value):
    value = normalise_binding(value)
    if value is None:
        return b'\x00' * BINDING_SIZE
    guid = value.get('device', '').encode('ascii')
    name = value['name'].encode('utf-8')
    return (struct.pack('<4I', KINDS[value['kind']], value['button'],
                        value.get('slot', 0), value.get('direction', 0))
            + guid + b'\x00' * (64 - len(guid))
            + name + b'\x00' * (256 - len(name)))


def decode_binding(raw):
    kind, button, slot, direction = struct.unpack_from('<4I', raw)
    if kind == 0:
        return None
    value = dict(kind=WIRE_KINDS.get(kind), button=button, slot=slot,
                 direction=direction,
                 device=raw[16:80].split(b'\x00', 1)[0].decode('ascii', 'replace'),
                 name=raw[80:336].split(b'\x00', 1)[0].decode('utf-8', 'replace'))
    result = normalise_binding(value)
    if result is None:
        raise ValueError('Invalid device binding snapshot')
    return result


def binding_label(value):
    value = normalise_binding(value)
    if value is None:
        return 'Not assigned'
    kind, button = value['kind'], value['button']
    if kind == 'joystick':
        return '{0} - Button {1}'.format(value['name'] or 'DirectInput device', button + 1)
    if kind == 'pov':
        return '{0} - D-pad {1} {2}'.format(value['name'] or 'DirectInput device',
                    button + 1, ('Up', 'Right', 'Down', 'Left')[value['direction']])
    if kind == 'gamepad':
        index = button.bit_length() - 1
        return 'Controller {0} - {1}'.format(value['slot'] + 1, GAMEPAD_NAMES[index])
    return 'Keyboard - ' + (value['name'] or 'Key {0}'.format(button))
