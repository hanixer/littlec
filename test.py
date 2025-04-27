import os
import subprocess
import time

start_time = time.time()
subprocess.run(["powershell", ".\\compile.ps1"])
end_time = time.time()
tests_duration = end_time - start_time
print(f'Compilation time: {tests_duration:.2f} s')

our_compiler_path = os.path.join(os.getcwd(), 'build', 'littlec.exe')

failed_tests = []

start_time = time.time()

for source in os.listdir('test'):
    if source.endswith('.c'):
        source = os.path.join('test', source)
        our_exe = source + '.exe'
        clang_exe = source + '.clang.exe'
        subprocess.run([our_compiler_path, source, '-o', our_exe])
        subprocess.run(['clang.exe', '-Wno-constant-logical-operand', source, '-o', clang_exe])
        our_result = subprocess.run([our_exe])
        clang_result = subprocess.run([clang_exe])
        if our_result.returncode == clang_result.returncode:
            print('.', end='', flush=True)
        else:
            print('F', end='', flush=True)
            failed_tests.append(source)

end_time = time.time()
tests_duration = end_time - start_time

print()
print()

if len(failed_tests) > 0:
    print('Failed tests:')
    for test in failed_tests:
        print(test)

print(f'Total test duration: {tests_duration:.2f} s')

