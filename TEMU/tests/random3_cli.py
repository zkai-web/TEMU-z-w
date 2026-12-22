import os
import re
import resource
import subprocess
import tempfile
from pathlib import Path


def run(commands, valid=True):
    result = subprocess.run(
        ['./build/random3/temu', 'rand3'], input=commands,
        text=True, capture_output=True, timeout=45,
    )
    output = result.stdout + result.stderr
    assert 'runtime error:' not in output, output
    assert (result.returncode == 0) == valid, output
    return output


def assemble(text, directory):
    source = Path(directory) / 'case.S'
    obj = source.with_suffix('.o')
    elf = source.with_suffix('.elf')
    source.write_text(
        '#include "trap.h"\n.text\n.global _start\n_start:\n' + text + '\n'
    )
    subprocess.run([
        cross_compile + 'gcc', '-mabi=ilp32s', '-nostdinc', '-nostdlib',
        '-Iloongarch_sc/include', '-c', str(source), '-o', str(obj),
    ], check=True)
    subprocess.run([
        cross_compile + 'ld', '-T', 'loongarch_sc/default.ld', str(obj), '-o', str(elf),
    ], check=True)
    for section, filename in [('.text', 'inst.bin'), ('.data', 'data.bin')]:
        subprocess.run([
            cross_compile + 'objcopy', '-O', 'binary', '-j', section, str(elf), filename,
        ], check=True)
    return Path('inst.bin').read_bytes()


cross_compile = os.environ.get('CROSS_COMPILE', 'loongarch32r-linux-gnusf-')
resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
subprocess.run([
    'make', '-B', 'build/random3/temu', 'BUILD_DIR=build/random3/', 'DEBUG=true',
    'CC=gcc -fsanitize=undefined -fno-sanitize-recover=undefined',
], check=True)
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=rand3',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
nm_output = subprocess.run([
    cross_compile + 'nm', '-n', 'loongarch_sc/build/rand3',
], text=True, capture_output=True, check=True).stdout
symbols = {}
for line in nm_output.splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)

# 第25组随机指令：slti / srl.w / bgeu，结果表见 loongarch_sc/src/rand3.S
expected_words = [
    ('slti negative less', 1),
    ('slti negative equal', 0),
    ('slti negative greater', 0),
    ('slti INT_MAX vs -1', 0),
    ('slti INT_MIN vs -1', 1),
    ('slti INT_MIN vs 2047', 1),
    ('slti -2048 vs -2048', 0),
    ('slti -2049 vs -2048', 1),
    ('slti rd==rj true', 1),
    ('slti rd==rj false overwrites', 0),
    ('slti write to r0 discarded', 0),
    ('slti rj==r0 false', 0),
    ('slti rj==r0 true', 1),
    ('srl.w 0x80000000 >> 1', 0x40000000),
    ('srl.w 0x80000000 >> 31', 1),
    ('srl.w logical not arithmetic', 0x0fffffff),
    ('srl.w shift 0', 0x12345678),
    ('srl.w shift amount 32 masked to 0', 0x80000000),
    ('srl.w shift amount 33 masked to 1', 0x40000000),
    ('srl.w rd==rj', 0x08000000),
    ('srl.w rd==rk', 0x08000000),
    ('srl.w write to r0 discarded', 0),
    ('srl.w rj==r0', 0),
    ('srl.w shift amount high bits ignored', 0x0fffffff),
    ('bgeu equal taken', 0x55),
    ('bgeu greater taken', 0x55),
    ('bgeu less not taken', 0xaa),
    ('bgeu unsigned 0xffffffff >= 1 taken', 0x55),
    ('bgeu unsigned 0 >= 0xffffffff not taken', 0xaa),
    ('bgeu r0 r0 taken', 0x55),
    ('bgeu backward loop count', 6),
]
output = run('c\nx 31 0x80010000\ninfo r\nq\n')
words = [
    int(word, 16)
    for row in re.findall(r'(?m)^0x[0-9a-f]{8}:((?: 0x[0-9a-f]{8})+)$', output)
    for word in row.split()
]
assert len(words) == len(expected_words), output
for actual, (label, expected) in zip(words, expected_words):
    assert actual == expected, f'{label}: {actual:#010x} != {expected:#010x}\n{output}'
assert re.search(r'(?m)^\$zero\s+0x00000000\s', output), output
assert re.search(rf'HIT GOOD TRAP.*at \$pc = 0x{symbols["rand3_trap"]:08x}', output), output
print(f'PASS {len(expected_words)} result words: slti / srl.w / bgeu via real ELF (UBSan)')

with tempfile.TemporaryDirectory(prefix='random3-', dir='build') as directory:
    for displacement in [-131072, 131068]:
        binary = assemble(f'bgeu $zero, $zero, {displacement}\nHIT_GOOD_TRAP', directory)
        encoding = int.from_bytes(binary[0:4], 'little')
        assert encoding >> 26 == 0x1b, f'bgeu: {encoding:#010x}'
        assert (encoding >> 10) & 0xffff == ((displacement // 4) & 0xffff), hex(encoding)
        assert (encoding >> 5) & 31 == 0 and encoding & 31 == 0, hex(encoding)
        # Execute the branch once, then inspect PC without fetching its far-away target.
        output = run('si 1\np $pc\nq\n')
        target = (0x80000000 + displacement) & 0xffffffff
        assert re.search(rf'(?m)^{target} \(0x{target:08x}\)$', output), output
        assert 'HIT GOOD TRAP' not in output, output
    print('PASS real bgeu encodings and taken targets at both signed offs16 limits')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
print('Restored logic.S inst.bin and data.bin')
