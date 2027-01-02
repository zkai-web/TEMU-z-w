import os
import re
import shutil
import subprocess
import sys


if shutil.which('xvfb-run') is None:
    print('SKIP: xvfb-run not found (install xvfb to run the GUI self-test headless)')
    sys.exit(0)

cross_compile = os.environ.get('CROSS_COMPILE', 'loongarch32r-linux-gnusf-')
subprocess.run(['make', '-B', 'gui'], check=True, stdout=subprocess.DEVNULL)
subprocess.run([
    'make', '-C', 'loongarch_sc', 'USER_PROGRAM=logic',
    'CROSS_COMPILE=' + cross_compile,
], check=True, stdout=subprocess.DEVNULL)

result = subprocess.run(
    ['xvfb-run', '-a', '-s', '-screen 0 1280x900x24',
     './build/temu-gui', 'logic', '--selftest'],
    text=True, capture_output=True, timeout=120,
)
assert result.returncode == 0, result.stdout + '\n' + result.stderr
assert 'SELFTEST PASSED: 0 failure(s)' in result.stdout, result.stdout
assert 'SELFTEST FAIL' not in result.stdout, result.stdout
checks = len(re.findall(r'(?m)^SELFTEST PASS: ', result.stdout))
assert checks >= 18, result.stdout
print(f'PASS GUI self-test under Xvfb: {checks} checks (step/trap/reset/watchpoint/trace/expr/memory)')
