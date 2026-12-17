import os
import re
import subprocess


def run(commands):
    result = subprocess.run(
        ['./build/temu', 'logic'], input=commands,
        text=True, capture_output=True, timeout=45, check=True,
    )
    return result.stdout


cross_compile = os.environ.get('CROSS_COMPILE', 'loongarch32r-linux-gnusf-')
subprocess.run(['make', '-B', 'build/temu', 'DEBUG=true'], check=True)
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)

output = run('p 4+3*2\np (4+3)*2\np -1\np 0xffffffff+1\np $pc\np\np 1/0\np $bad\nq\n')
for expected in [
    '10 (0x0000000a)', '14 (0x0000000e)',
    '4294967295 (0xffffffff)', '0 (0x00000000)', '2147483648 (0x80000000)',
]:
    assert re.search(rf'(?m)^{re.escape(expected)}$', output), output
assert output.count('Usage: p EXPR') == 1, output
assert output.count('Invalid expression:') == 2, output
print('PASS p precedence, unsigned arithmetic, register values and invalid expressions')

output = run('w $pc\nc\np $pc\ninfo w\nd 0\nc\nc\nq\n')
assert output.count('triggered at PC') == 1, output
assert 'Watchpoint 0 triggered at PC 0x80000000: $pc' in output, output
assert 'Old value = 2147483648 (0x80000000)' in output, output
assert 'New value = 2147483652 (0x80000004)' in output, output
assert re.search(r'(?m)^2147483652 \(0x80000004\)$', output), output
assert 'Deleted watchpoint 0.' in output, output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
assert output.count('Program execution has ended.') == 1, output
print('PASS c pauses after exactly one instruction; deletion resumes through trap')

output = run('w $pc\nsi 4\np $pc\nsi 3\np $pc\ninfo w\nd 0\nc\nq\n')
assert output.count('triggered at PC') == 2, output
assert 'triggered at PC 0x80000000: $pc' in output, output
assert 'triggered at PC 0x80000004: $pc' in output, output
for expected in ['2147483652 (0x80000004)', '2147483656 (0x80000008)']:
    assert re.search(rf'(?m)^{re.escape(expected)}$', output), output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
print('PASS si stops at each changed instruction instead of exhausting its count')

output = run('w $a0\nw $pc\nsi 4\ninfo w\np $pc\nd 0\nd 1\nc\nq\n')
assert output.count('triggered at PC 0x80000000:') == 2, output
assert 'Watchpoint 0 triggered at PC 0x80000000: $a0' in output, output
assert 'Watchpoint 1 triggered at PC 0x80000000: $pc' in output, output
assert 'New value = 2151677952 (0x80400000)' in output, output
assert 'New value = 2147483652 (0x80000004)' in output, output
assert re.search(r'(?m)^2147483652 \(0x80000004\)$', output), output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
print('PASS one instruction updates every changed watchpoint before pausing')

output = run('w 1/($pc-0x80000004)\nc\ninfo w\nc\nc\nq\n')
assert output.count('disabled at PC 0x80000000:') == 1, output
assert 'Expression is invalid; last value = 0 (0x00000000)' in output, output
assert re.search(r'(?m)^\s*0\s+disabled\s+', output), output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
assert output.count('Program execution has ended.') == 1, output
print('PASS runtime division failure disables once and subsequent c reaches trap')

output = run('si 4\nw $pc\nc\nc\nsi\ninfo w\nq\n')
assert 'triggered at PC' not in output, output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
assert output.count('Program execution has ended.') == 2, output
assert re.search(r'(?m)^\s*0\s+enabled\s+.*0x80000010.*\$pc', output), output
print('PASS trap END takes priority over watchpoint changes and remains terminal')

output = run('w $zero\nc\ninfo w\nq\n')
assert 'triggered at PC' not in output, output
assert re.search(r'HIT GOOD TRAP.*at \$pc = 0x80000010', output), output
assert re.search(r'(?m)^\s*0\s+enabled\s+.*0x00000000.*\$zero', output), output
print('PASS unchanged watchpoint leaves c uninterrupted')

output = run(
    'd\nd -1\nd 32\nd 1x\nd 0 extra\nd 999999999999999999999999\nd +1\nd 0\n'
    'info\ninfo z\ninfo r extra\ninfo w extra\nw\nw 1+\nw 1/0\ninfo w\nq\n'
)
assert output.count('Usage: d N') == 7, output
assert output.count('Usage: info r|w') == 4, output
assert 'Watchpoint 0 does not exist.' in output, output
assert output.count('Invalid watchpoint expression.') == 3, output
assert 'No watchpoints.' in output, output
print('PASS invalid delete/info/create commands leave an empty usable pool')
