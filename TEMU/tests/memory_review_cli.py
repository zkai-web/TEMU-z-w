import os
import re
import resource
import subprocess
import tempfile
from pathlib import Path


def run(commands, valid=True):
    result = subprocess.run(
        ['./build/memory-review/temu', 'memory-review'], input=commands,
        text=True, capture_output=True, timeout=45,
    )
    output = result.stdout + result.stderr
    assert 'runtime error:' not in output, output
    assert (result.returncode == 0) == valid, output
    return output


cross_compile = os.environ.get('CROSS_COMPILE', 'loongarch32r-linux-gnusf-')
# Expected assertion failures must not leave 512 MiB core dumps behind.
resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
subprocess.run([
    'make', '-B', 'build/memory-review/temu', 'BUILD_DIR=build/memory-review/',
    'DEBUG=true', 'CC=gcc -fsanitize=undefined -fno-sanitize-recover=undefined',
], check=True)

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=mem',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
output = run('si 11\ninfo r\nx 1 0x80400100\nc\nq\n')
for name, expected in [
    ('$t1', '0x12345678'), ('$t3', '0xffffffab'),
    ('$t4', '0x00000078'), ('$t5', '0x1234ab78'), ('$pc', '0x8000002c'),
]:
    assert re.search(rf'(?m)^{re.escape(name)}\s+{expected}\s', output), output
assert '0x80400100: 0x1234ab78' in output, output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x8000002c', output), output
print('PASS teammate mem.S register values, byte preservation and trap')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=wlj_review_mem',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
instructions = Path('inst.bin').read_bytes()
first_instruction = int.from_bytes(instructions[:4], 'little')
trap_pc = 0x80000000 + len(instructions) - 4
output = run('c\nx 28 0x80010200\ninfo r\nq\n')
words = [
    int(word, 16)
    for row in re.findall(r'(?m)^0x[0-9a-f]{8}:((?: 0x[0-9a-f]{8})+)$', output)
    for word in row.split()
]
expected_words = [
    ('initial data word', 0x11223344),
    ('ld.w offset -2048', 0x11223344),
    ('load destination equals base', 0x55667788),
    ('st.w offset -2048', 0x89abcdef),
    ('physical and virtual aliases', 0x89abcdef),
    ('store from r0', 0),
    ('load to r0 is discarded', 0),
    ('zero base reads physical zero', first_instruction),
    ('effective address wraps to zero', first_instruction),
    ('ld.b sign bit 0x80', 0xffffff80),
    ('ld.b sign bit 0xff', 0xffffffff),
    ('ld.b positive 0x7f', 0x7f),
    ('st.b truncation and neighboring bytes', 0x117fab80),
    ('byte access offset -2048', 0xffffffab),
    ('byte access offset +2047', 0xffffffab),
    ('last byte in an aligned word', 0xab000000),
    ('ld.b offset -1', 0xffffffab),
    ('st.b offset -1 and r0', 0),
    ('byte at burst boundary', 0xab223344),
    ('next burst remains intact', 0x89abcdef),
    ('byte at row boundary', 0xab223344),
    ('next row remains intact', 0x89abcdef),
    ('final physical word', 0x11223344),
    ('final physical byte', 0xffffffab),
    ('final word preserves neighboring bytes', 0xab223344),
    ('maximum positive offset at memory end', 0xffffffab),
    ('store source equals base', 0x80010000),
    ('byte store source equals base', 0),
]
assert len(words) == len(expected_words), output
for actual, (label, expected) in zip(words, expected_words):
    assert actual == expected, f'{label}: {actual:#010x} != {expected:#010x}\n{output}'
assert re.search(r'(?m)^\$zero\s+0x00000000\s', output), output
assert re.search(r'(?m)^\$a0\s+0x80010000\s', output), output
assert re.search(rf'HIT GOOD TRAP.*at \$pc = 0x{trap_pc:08x}', output), output
print('PASS 28 memory results: signed offsets, sign extension, aliases, r0 and memory boundaries (UBSan)')

invalid_cases = [
    ('lu12i.w $a0, -0x7fff0', 'ld.w $t0, $a0, 1',
     'unaligned word access at virtual address 0x80010001'),
    ('lu12i.w $a0, -0x7fff0', 'st.w $t0, $a0, 1',
     'unaligned word access at virtual address 0x80010001'),
    ('lu12i.w $a0, -0x60000', 'ld.w $t0, $a0, 0',
     'memory access out of bounds at virtual address 0xa0000000 (length 4)'),
    ('lu12i.w $a0, -0x60000', 'st.w $t0, $a0, 0',
     'memory access out of bounds at virtual address 0xa0000000 (length 4)'),
    ('lu12i.w $a0, -0x60000', 'ld.b $t0, $a0, 0',
     'memory access out of bounds at virtual address 0xa0000000 (length 1)'),
    ('lu12i.w $a0, -0x60000', 'st.b $t0, $a0, 0',
     'memory access out of bounds at virtual address 0xa0000000 (length 1)'),
    ('lu12i.w $a0, -0x60000', 'st.w $t0, $a0, -2',
     'unaligned word access at virtual address 0x9ffffffe'),
    ('or $a0, $zero, $zero', 'ld.b $t0, $a0, -1',
     'memory access out of bounds at virtual address 0xffffffff (length 1)'),
    ('lu12i.w $a0, -0x60000', 'ld.w $zero, $a0, 0',
     'memory access out of bounds at virtual address 0xa0000000 (length 4)'),
    ('lu12i.w $a0, -0x7fff0', 'ld.bu $t0, $a0, 0', 'inv: Assertion'),
]
with tempfile.TemporaryDirectory(prefix='memory-review-', dir='build') as directory:
    for number, (setup, instruction, diagnostic) in enumerate(invalid_cases):
        source = Path(directory) / f'case_{number}.S'
        obj = source.with_suffix('.o')
        elf = source.with_suffix('.elf')
        source.write_text(
            '#include "trap.h"\n.text\n.global _start\n_start:\n'
            f'    {setup}\n    {instruction}\n    HIT_GOOD_TRAP\n'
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
        output = run('c\nq\n', valid=False)
        assert diagnostic in output, f'{instruction}: missing {diagnostic!r}\n{output}'
        assert 'HIT GOOD TRAP' not in output, output
print('PASS 10 isolated invalid alignment/range/r0/unsupported-opcode cases fail before continuing')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
print('Restored logic.S inst.bin and data.bin')
