import os
import re
import resource
import subprocess
import tempfile
from pathlib import Path

def run(commands):
    result = subprocess.run(
        ['./build/temu', 'logic'], input=commands,
        text=True, capture_output=True, timeout=45, check=True,
    )
    return result.stdout

cross_compile = os.environ.get("CROSS_COMPILE", "loongarch32r-linux-gnusf-")
subprocess.run(["make", "-B", "build/temu", "DEBUG=true"], check=True)
subprocess.run([
    "make", "-C", "loongarch_sc", "USER_PROGRAM=wlj_review_alu",
    "CROSS_COMPILE=" + cross_compile,
], check=True)

output = run('si 11\ninfo r\nc\nq\n')
for name, expected in [
    ('$zero', '0x00000000'), ('$t0', '0xffffffff'),
    ('$t1', '0x00000001'), ('$t2', '0x00000000'),
    ('$t3', '0xfffffffe'), ('$t4', '0x00000800'),
    ('$s0', '0x00000001'), ('$s8', '0xfffffffe'), ('$pc', '0x8000002c'),
]:
    assert re.search(rf'(?m)^{re.escape(name)}\s+{expected}\s', output), output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x8000002c', output), output
print('PASS assembled add.w/xor/andi, overflow, zero extension, r0, r31, trap')

output = run('x 1 -1\nx 1 0xa0000000\nx 1 0x9ffffffd\nx 2 0x9ffffffc\nx 1 0x9ffffffc\nx 1 0x88000000\ninfo r\nq\n')
assert output.count('Memory range out of bounds:') == 4, output
assert '0x9ffffffc: 0x00000000' in output, output
assert '0x88000000: 0x00000000' in output, output
assert '$pc' in output, output
print('PASS invalid addresses, crossing end, final word, upper physical RAM, continued session')

output = run('x\nx 0 0\nx -1 0\nx -18446744073709551615 0\nx 1025 0\nx 4\nx 4abc 0\nx 1 $bad\nx 1 0xzz\nsi 0\nsi -1\nsi 4294967296\nsi 1 2\ninfo\ninfo z\ninfo r extra\nq\n')
assert output.count('Usage: x N EXPR') == 7, output
assert output.count('Invalid expression:') == 2, output
assert output.count('Usage: si [N]') == 4, output
assert output.count('Usage: info r|w') == 3, output
print('PASS malformed command counts, expressions and subcommands')

assert subprocess.run(['./build/temu', 'logic'], input='', text=True, capture_output=True, timeout=45).returncode == 0
print('PASS EOF exits successfully')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
output = run('si 4\ninfo r\nx 4 0x80000000\nx 1 $pc-4\nx 1 0&&(1/0)\nx 1 1||(1/0)\nc\nsi\nq\n')
for name, expected in [
    ('$a0', '0x80400000'), ('$a1', '0x80400100'),
    ('$t0', '0x000000ff'), ('$s0', '0x804001ff'), ('$pc', '0x80000010'),
]:
    assert re.search(rf'(?m)^{re.escape(name)}\s+{expected}\s', output), output
assert '0x80000000: 0x15008004 0x03840085 0x0383fc0c 0x001530b7' in output, output
assert '0x8000000c: 0x001530b7' in output, output
assert 'division by zero' not in output, output
assert 'Program execution has ended.' in output, output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
assert Path('inst.bin').read_bytes().hex() == '04800015850084030cfc8303b730150000000080'
print('PASS logic.S registers, machine code, x expressions, short circuit and end state')
assert re.search(r'(?m)^\s*10:\s+80 00 00 00\s+trap$', Path('log.txt').read_text())

# Leave room for stdio, log.txt and one image at a time. The trace, if
# enabled, can reuse the image descriptor once loading has finished.
with tempfile.TemporaryDirectory(prefix='temu-loader-') as directory:
    exe = Path('build/temu').resolve()
    inst = Path(directory) / 'inst.bin'
    data = Path(directory) / 'data.bin'
    limit = 64 * 1024
    program = Path('inst.bin').read_bytes()
    inst.write_bytes(program.ljust(limit - 4, b'\0') + b'\x11\x22\x33\x44')
    data.write_bytes(bytes(limit - 4) + b'\x55\x66\x77\x88')
    output = subprocess.run(
        [exe, 'logic'], cwd=directory, input='x 1 0x8000fffc\nx 1 0x8001fffc\nsi 5\nq\n',
        text=True, capture_output=True, check=True, timeout=45,
        preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_NOFILE, (5, 5)),
    ).stdout
    assert '0x8000fffc: 0x44332211' in output, output
    assert '0x8001fffc: 0x88776655' in output, output
    assert re.search(r'(?m)^\s*10:\s+80 00 00 00\s+trap$', output), output
    for image in (inst, data):
        with image.open('ab') as stream:
            stream.write(b'\0')
        result = subprocess.run(
            [exe, 'logic'], cwd=directory, input='q\n',
            text=True, capture_output=True, timeout=45,
        )
        assert result.returncode > 0 and image.name in result.stderr, result
        assert '65536' in result.stderr and '(temu)' not in result.stdout, result
        with image.open('r+b') as stream:
            stream.truncate(limit)
print('PASS trap display, exact 64 KiB segments, descriptor reuse and oversized images')
