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

# Bitwise, shift, modulo, unsigned relational operators and C precedence.
output = run(
    'p 0xF0&0x3C\np 0xF0|0x0F\np 0xFF^0x0F\np ~0\np 1<<31\n'
    'p 0x80000000>>31\np 1<<32\np 7%4\np -1>0\np 1+2<<3\n'
    'p 4==4&1\np 1|2^3&1\np 1%0\nq\n'
)
for expected in [
    '48 (0x00000030)', '255 (0x000000ff)', '240 (0x000000f0)',
    '4294967295 (0xffffffff)', '2147483648 (0x80000000)', '1 (0x00000001)',
    '1 (0x00000001)', '3 (0x00000003)', '1 (0x00000001)', '24 (0x00000018)',
    '1 (0x00000001)', '3 (0x00000003)',
]:
    assert re.search(rf'(?m)^{re.escape(expected)}$', output), output
assert 'modulo by zero' in output, output
assert output.count('Invalid expression: 1%0') == 1, output
print('PASS bitwise/shift/modulo/relational precedence via p command')

# Unary '*' dereference vs 'x' output, plus out-of-range rejection.
x_out = run('x 1 0x80000000\nq\n')
m = re.search(r'(?m)^0x80000000: 0x([0-9a-f]{8})$', x_out)
assert m, x_out
first = int(m.group(1), 16)
output = run(
    'p *0x80000000\np *(0x80000000)\np *0x80000000+1\n'
    'p *0x7fffffff\np 0&&*0x7fffffff\nq\n'
)
assert re.search(rf'(?m)^{first} \(0x{first:08x}\)$', output), output
assert re.search(
    rf'(?m)^{(first + 1) & 0xffffffff} \(0x{(first + 1) & 0xffffffff:08x}\)$', output
), output
assert 'cannot dereference 0x7fffffff: address out of memory range' in output, output
assert 'Invalid expression: *0x7fffffff' in output, output
assert re.search(r'(?m)^0 \(0x00000000\)$', output), output
print('PASS unary * dereference matches x, rejects out-of-range, short-circuits safely')

# Watchpoint on a dereferenced memory word triggers when st.w writes it.
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=mem',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
output = run('w *0x80400100\nc\np *0x80400100\ninfo w\nq\n')
assert output.count('Watchpoint 0 triggered at PC 0x80000010: *0x80400100') == 1, output
assert 'Old value = 0 (0x00000000)' in output, output
assert 'New value = 305419896 (0x12345678)' in output, output
assert re.search(r'(?m)^305419896 \(0x12345678\)$', output), output
assert re.search(r'(?m)^\s*0\s+enabled\s+305419896 \(0x12345678\) \*0x80400100$', output), output
print('PASS watchpoint on *0x80400100 triggers when st.w changes memory')

subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True)
