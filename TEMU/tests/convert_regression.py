"""Run from TEMU: python3 tests/convert_regression.py (GCC and /dev/full required)."""

from pathlib import Path
import subprocess
import tempfile


source = Path('loongarch_sc/convert.c').resolve()
header = 'memory_initialization_radix = 16;\nmemory_initialization_vector =\n'
normal_count = 0
error_cases = [
    'missing arguments', 'missing instruction input', 'missing data input',
    'directory instruction input', 'directory data input',
    'directory instruction output', 'directory data output',
    'full instruction output buffered', 'full data output buffered',
    'full instruction output immediate', 'full data output immediate',
    'overlong input path',
]

# Use the system temporary directory rather than build/: /dev/full symlinks
# cannot be created on VirtualBox/CIFS shared folders (EPROTO/EACCES).
with tempfile.TemporaryDirectory(prefix='convert-regression-') as temporary:
    scratch = Path(temporary)
    executable = scratch / 'convert'
    subprocess.run([
        'gcc', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined',
        '-fno-sanitize-recover=undefined', str(source), '-o', str(executable),
    ], check=True)

    for data_length in range(8):
        case = scratch / f'normal-{data_length}'
        case.mkdir()
        inst = bytes(range(8))
        data = bytes(range(data_length))
        (case / 'inst.bin').write_bytes(inst)
        (case / 'data.bin').write_bytes(data)
        expected_data = header
        for start in range(0, data_length, 4):
            chunk = data[start:start + 4]
            expected_data += chunk.hex() + ('\n' if len(chunk) == 4 else '')
        result = subprocess.run([str(executable), 'inst.bin', 'data.bin'], cwd=case,
                                text=True, capture_output=True, check=True)
        assert not result.stderr, result.stderr
        assert (case / 'inst_rom.coe').read_text() == header + '00010203\n04050607\n'
        assert (case / 'data_ram.coe').read_text() == expected_data
        normal_count += 1

    if not Path('/dev/full').exists():
        raise RuntimeError('convert regression requires /dev/full to verify output failures')

    for index, name in enumerate(error_cases):
        case = scratch / f'error-{index}'
        case.mkdir()
        inst = bytes(range(4))
        data = bytes(range(4))
        if 'immediate' in name:
            inst *= 10000
            data *= 10000
        if name == 'directory instruction input':
            (case / 'inst.bin').mkdir()
        else:
            (case / 'inst.bin').write_bytes(inst)
        if name == 'directory data input':
            (case / 'data.bin').mkdir()
        else:
            (case / 'data.bin').write_bytes(data)

        args = ['inst.bin', 'data.bin']
        if name == 'missing arguments':
            args = []
        elif name == 'missing instruction input':
            args[0] = 'missing.bin'
        elif name == 'missing data input':
            args[1] = 'missing.bin'
        elif name == 'overlong input path':
            args[0] = 'x' * 256
        elif name == 'directory instruction output':
            (case / 'inst_rom.coe').mkdir()
        elif name == 'directory data output':
            (case / 'data_ram.coe').mkdir()
        elif name.startswith('full instruction output'):
            (case / 'inst_rom.coe').symlink_to('/dev/full')
        elif name.startswith('full data output'):
            (case / 'data_ram.coe').symlink_to('/dev/full')

        result = subprocess.run([str(executable), *args], cwd=case,
                                text=True, capture_output=True)
        assert result.returncode == 1, (name, result)
        assert result.stderr.strip(), (name, result)
        assert 'runtime error:' not in result.stderr, (name, result)
        if name.startswith('directory ') and name.endswith(' input'):
            assert 'I/O failure' in result.stderr, (name, result)
        if name.startswith('full '):
            if name.endswith('buffered'):
                assert 'cannot finish' in result.stderr, (name, result)
            else:
                assert 'I/O failure' in result.stderr, (name, result)
        print('PASS', name)

print(f'PASS convert: {normal_count} normal output cases, {len(error_cases)} failure cases')
