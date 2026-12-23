"""Run NUT65 USB fault injection against the prepared QMK tree. No device access."""
from pathlib import Path
import os
import re
import shlex
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
qmk = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root / 'build/qmk'
usb = qmk / 'tmk_core/protocol/chibios'
hal = qmk / 'lib/chibios/os/hal'


def section(path, start, stop):
    text = path.read_text()
    begin = text.index(start)
    end = text.index(stop, begin)
    return f'\n#line {text.count(chr(10), 0, begin) + 1} "{path.name}"\n' + text[begin:end] + '\n'


def functions(path, names):
    """Include full definitions from the product source without duplicating their logic."""
    text = path.read_text()
    result = ''
    for name in names.split():
        match = re.search(r'^\w[^;{}\n]*\b' + name + r'\([^;{}]*?\)\s*\{', text, re.M)
        assert match, (path, name)
        begin = match.start()
        end = text.index('\n}', match.end()) + 2
        result += f'\n#line {text.count(chr(10), 0, begin) + 1} "{path.name}"\n' + text[begin:end] + '\n'
    return result


if __name__ == '__main__':
    main = usb / 'usb_main.c'
    reports = usb / 'usb_report_handling.c'
    dest = root / 'build/v6/usb'
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest) as work:
        tmp = Path(work)
        for name in ('hal', 'ch', 'timer', 'usb_descriptor', 'util', 'chibios_config', 'usb_device_state'):
            (tmp / f'{name}.h').touch()
        (tmp / 'hal_tx.inc').write_text(functions(hal / 'src/hal_usb.c', 'usbStartTransmitI'))
        (tmp / 'usb_paths.inc').write_text(
            functions(reports, 'usb_set_report usb_get_report usb_reset_report '
                      'usb_shared_set_report usb_shared_get_report usb_shared_reset_report') +
            section(main, '#define USB_EVENT_QUEUE_SIZE', '/*\n * Appendix G') +
            functions(main, 'send_report send_keyboard send_nkro send_mouse send_extra receive_report raw_hid_task'))
        (tmp / 'protocol_requests.inc').write_text(
            section(main, 'case HID_REQ_GetProtocol:', 'case HID_REQ_GetIdle:') +
            section(main, 'case HID_REQ_SetProtocol:', 'case HID_REQ_SetIdle:'))
        (tmp / 'keys.inc').write_text(
            functions(qmk / 'quantum/bitwise.c', 'biton') +
            functions(qmk / 'tmk_core/protocol/report.c', 'add_key_bit del_key_bit add_key_byte del_key_byte '
                      'nut_fill_boot_keys add_key_to_report del_key_from_report clear_keys_from_report '
                      'has_anykey get_first_key is_key_pressed') +
            functions(qmk / 'keyboards/linker/wireless/transport.c', 'pre_process_record_kb') +
            section(qmk / 'quantum/action_util.c', 'uint16_t nut_chord_mask;', 'void send_6kro_report(') +
            functions(qmk / 'quantum/action_util.c', 'get_mods_for_report send_nkro_report send_6kro_report '
                      'send_keyboard_report get_mods add_mods del_mods clear_mods set_mods '
                      'get_weak_mods set_weak_mods clear_weak_mods') +
            functions(qmk / 'quantum/action.c', 'register_mods unregister_mods clear_keyboard_but_mods_and_keys '
                      'clear_keyboard_but_mods clear_keyboard') +
            functions(qmk / 'quantum/keyboard.c', 'matrix_task'))
        controls = root / 'firmware/nut_controls.inc'
        (tmp / 'socd.inc').write_text(
            section(controls, 'static nut_axis_t axes', 'static uint8_t music_ms') +
            functions(controls, 'nut_direction'))
        (tmp / 'macro.inc').write_text(
            section(root / 'firmware/nut_macro.inc', 'static struct {', 'static uint8_t macro_at('))
        opts = shlex.split(os.environ.get('CFLAGS', ''))
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter',
                        '-Wno-ignored-qualifiers', '-Wno-qualified-void-return-type', *opts, '-I', tmp, '-I', usb, '-I', hal / 'include',
                        '-I', hal / 'src', '-I', qmk / 'keyboards/linker/wireless',
                        root / 'tests/v6_usb_test.c', '-o', tmp / 'usb'], check=True)
        subprocess.run([tmp / 'usb'], check=True)
