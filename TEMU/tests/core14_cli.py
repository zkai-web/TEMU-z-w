import os
import re
import resource
import subprocess
import tempfile
from pathlib import Path


def run(commands, valid=True):
    result = subprocess.run(
        ['./build/core14/temu', 'core14'], input=commands,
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
    'make', '-B', 'build/core14/temu', 'BUILD_DIR=build/core14/', 'DEBUG=true',
    'CC=gcc -fsanitize=undefined -fno-sanitize-recover=undefined',
], check=True)
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=wlj_core14',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
nm_output = subprocess.run([
    cross_compile + 'nm', '-n', 'loongarch_sc/build/wlj_core14',
], text=True, capture_output=True, check=True).stdout
symbols = {}
for line in nm_output.splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)

expected_words = [
    ('addi positive', 123), ('addi negative', 100),
    ('addi minimum si12', 0xfffff800), ('addi maximum si12', 2047),
    ('addi signed positive overflow', 0x80000000), ('addi unsigned wrap', 0),
    ('addi signed negative overflow', 0x7fffffff), ('addi rd equals rj', 0xffffffff),
    ('addi write to r0', 0), ('read r0 after discarded write', 1),
]
for label, immediate in [
    ('core_pc_zero', 0), ('core_pc_positive', 1), ('core_pc_negative', -1),
    ('core_pc_max', 0x7ffff), ('core_pc_min', -0x80000),
]:
    assert symbols[label] & 0xfff, f'{label} must exercise a PC within a page'
    expected_words.append((label, (symbols[label] + immediate * 4096) & 0xffffffff))
expected_words.extend([
    ('pcaddu write to r0', 0), ('taken branches skip failure bits', 0),
    ('untaken branches execute fall-through', 7), ('backward bne loop', 3),
    ('backward beq loop', 2),
])
output = run('c\nx 20 0x80010000\ninfo r\nq\n')
words = [
    int(word, 16)
    for row in re.findall(r'(?m)^0x[0-9a-f]{8}:((?: 0x[0-9a-f]{8})+)$', output)
    for word in row.split()
]
assert len(words) == len(expected_words), output
for actual, (label, expected) in zip(words, expected_words):
    assert actual == expected, f'{label}: {actual:#010x} != {expected:#010x}\n{output}'
assert re.search(r'(?m)^\$zero\s+0x00000000\s', output), output
assert re.search(rf'HIT GOOD TRAP.*at \$pc = 0x{symbols["core_trap"]:08x}', output), output
print('PASS 20 result words: addi/pcaddu limits, virtual PC, r0 and both branch directions (UBSan)')

steps = (symbols['core_beq_probe'] - 0x80000000) // 4
output = run(f'si {steps}\nw $pc\nsi 2\np $pc\nsi 2\np $pc\ninfo w\nd 0\nc\nq\n')
assert output.count('triggered at PC') == 2, output
for branch, target in [('core_beq_probe', 'core_beq_target'), ('core_bne_probe', 'core_bne_target')]:
    assert f'triggered at PC 0x{symbols[branch]:08x}: $pc' in output, output
    assert f'New value = {symbols[target]} (0x{symbols[target]:08x})' in output, output
    assert re.search(rf'(?m)^{symbols[target]} \(0x{symbols[target]:08x}\)$', output), output
assert re.search(rf'HIT GOOD TRAP.*at \$pc = 0x{symbols["core_trap"]:08x}', output), output
print('PASS taken beq/bne pause after one instruction, reporting source virtual PC and target PC')

with tempfile.TemporaryDirectory(prefix='core14-', dir='build') as directory:
    for mnemonic, opcode in [('beq', 0x16), ('bne', 0x17)]:
        for displacement in [-131072, 131068]:
            setup = '' if mnemonic == 'beq' else 'addi.w $t0, $zero, 1\n'
            left = '$zero' if mnemonic == 'beq' else '$t0'
            binary = assemble(
                setup + f'{mnemonic} {left}, $zero, {displacement}\nHIT_GOOD_TRAP', directory
            )
            branch_offset = 0 if mnemonic == 'beq' else 4
            encoding = int.from_bytes(binary[branch_offset:branch_offset + 4], 'little')
            assert encoding >> 26 == opcode, f'{mnemonic}: {encoding:#010x}'
            assert (encoding >> 10) & 0xffff == ((displacement // 4) & 0xffff), hex(encoding)
            assert (encoding >> 5) & 31 == (0 if mnemonic == 'beq' else 12), hex(encoding)
            assert encoding & 31 == 0, hex(encoding)
            # Execute the branch once, then inspect PC without fetching its far-away target.
            commands = '' if mnemonic == 'beq' else 'si 1\n'
            output = run(commands + 'si 1\np $pc\nq\n')
            target = (0x80000000 + branch_offset + displacement) & 0xffffffff
            assert re.search(rf'(?m)^{target} \(0x{target:08x}\)$', output), output
            assert 'HIT GOOD TRAP' not in output, output
    print('PASS real branch encodings and taken targets at both signed offs16 limits')

    for mnemonic, different, taken in [
        ('beq', False, True), ('beq', True, False),
        ('bne', False, False), ('bne', True, True),
    ]:
        setup = 'addi.w $t0, $zero, 1\n' if different else ''
        left = '$t0' if different else '$zero'
        assemble(setup + f'{mnemonic} {left}, $zero, 0\nHIT_GOOD_TRAP', directory)
        commands = 'si 1\n' if different else ''
        output = run(commands + f'w $pc\nsi {3 if taken else 1}\np $pc\nq\n')
        expected_pc = 0x80000000 + (4 if different else 0) + (0 if taken else 4)
        assert re.search(rf'(?m)^{expected_pc} \(0x{expected_pc:08x}\)$', output), output
        assert output.count('triggered at PC') == (0 if taken else 1), output
        assert 'HIT GOOD TRAP' not in output, output
    print('PASS zero-offset beq/bne both taken and untaken, including bounded self-loops')

    assemble(
        'addi.w $t0, $zero, 2\ncore_loop:\naddi.w $t0, $t0, -1\n'
        'bne $t0, $zero, core_loop\nHIT_GOOD_TRAP', directory
    )
    output = run('si 2\np $t0\np $pc\nsi\np $pc\nsi\np $t0\nsi\np $pc\nc\nq\n')
    values = [int(value, 16) for value in re.findall(r'(?m)^\d+ \(0x([0-9a-f]{8})\)$', output)]
    assert values == [1, 0x80000008, 0x80000004, 0, 0x8000000c], output
    assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x8000000c', output), output
    print('PASS single-stepping a backward loop and its final untaken branch')

    for encoding in [0x16000004, 0x1e000004]:
        assemble(f'.word 0x{encoding:08x}\nHIT_GOOD_TRAP', directory)
        output = run('si 1\nq\n', valid=False)
        assert 'inv: Assertion' in output, output
        assert 'HIT GOOD TRAP' not in output, output
    print('PASS lu32i.d/pcaddu18i neighboring encodings remain unsupported')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
print('Restored logic.S inst.bin and data.bin')
