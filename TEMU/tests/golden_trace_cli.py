"""Compare TEMU writebacks with the hand-computed wlj_trace.S result."""
import os
from pathlib import Path
import subprocess
import tempfile


def run(commands, error=None):
    result = subprocess.run(
        [executable, 'wlj_trace'], cwd=directory, input=commands,
        text=True, capture_output=True, timeout=45,
    )
    assert 'runtime error:' not in result.stderr, result.stderr
    if error is None:
        assert result.returncode == 0, result.stderr
    else:
        assert result.returncode != 0 and error in result.stderr, result
    return result.stdout


cross = os.environ.get('CROSS_COMPILE', 'loongarch32r-linux-gnusf-')
executable = Path('build/trace/temu').resolve()
expected = Path('tests/wlj_trace.expected').read_text(encoding='ascii').encode('ascii')
subprocess.run([
    'make', '-B', 'build/trace/temu', 'BUILD_DIR=build/trace/',
    'CC=gcc -fsanitize=undefined -fno-sanitize-recover=undefined',
], check=True)
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=wlj_trace',
    'CROSS_COMPILE=' + cross, 'build/wlj_trace',
], check=True)

# Run in a private directory so the user's images, log and trace stay intact.
with tempfile.TemporaryDirectory(prefix='temu-trace-') as directory:
    trace = Path(directory) / 'golden_trace.txt'
    for section, filename in [('.text', 'inst.bin'), ('.data', 'data.bin')]:
        subprocess.run([
            cross + 'objcopy', '-O', 'binary', '-j', section,
            'loongarch_sc/build/wlj_trace', Path(directory) / filename,
        ], check=True)

    for name, commands in [
        ('continue', 'c\nc\nq\n'),
        ('single step', 'si\n' * 24 + 'q\n'),
        ('watchpoint', 'w $a0\nc\np $a0\nx 1 0x80010000\nd 0\nsi 2\nc\nq\n'),
    ]:
        output = run(commands)
        assert 'HIT GOOD TRAP' in output and '0x80000058' in output, output
        if name == 'watchpoint':
            assert 'Watchpoint 0 triggered at PC 0x80000000' in output, output
        actual = trace.read_bytes()
        assert actual == expected, (name, actual, expected)
        print('PASS', name, 'matches all 15 writebacks')

    run('si 3\n')  # EOF after two identical writes and a discarded write to r0.
    assert trace.read_bytes() == b''.join(expected.splitlines(keepends=True)[:2])
    run('info r\nq\n')
    assert trace.read_bytes() == b''
    print('PASS early EOF, new session and no writes from debugger commands')

    trace.unlink()
    trace.mkdir()
    run('q\n', 'open golden_trace.txt')
    trace.rmdir()
    trace.symlink_to('/dev/full')
    run('si\nq\n', 'write golden_trace.txt')
    print('PASS trace open and write failures return nonzero')
