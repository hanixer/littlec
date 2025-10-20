import os
import subprocess
import time
import concurrent.futures

start_time = time.time()
subprocess.run(["powershell", ".\\compile.ps1"])
end_time = time.time()
tests_duration = end_time - start_time
#print(f'Compilation time: {tests_duration:.2f} s')

our_compiler_path = os.path.join(os.getcwd(), 'build', 'littlec.exe')

failed_tests = []

def handle_file(source):
    our_exe = source + '.exe'
    clang_exe = source + '.clang.exe'
    subprocess_result = subprocess.run([our_compiler_path, source, '-o', our_exe])
    if not os.path.exists(our_exe):
        print()
        print()
        print('Our compiler has not created a program. Compiler\'s output:')
        print(subprocess_result.stdout)
        print()
        print()
        return source, False
    subprocess.run(['clang.exe', '-Wno-constant-logical-operand', source, '-o', clang_exe])
    our_result = subprocess.run([our_exe])
    clang_result = subprocess.run([clang_exe])
    #print(f'\n\nsource {source}, our {our_result.returncode}, clang {clang_result.returncode}, equal {our_result.returncode == clang_result.returncode}\n\n')
    return source, our_result.returncode == clang_result.returncode

start_time = time.time()

for file in os.listdir('test'):
    if file.endswith('.exe'):
        os.remove(os.path.join('test', file))

executor = concurrent.futures.ThreadPoolExecutor(max_workers=8)
futures = []

for source in os.listdir('test'):
    if source.endswith('.c'):
        source = os.path.join('test', source)
        future = executor.submit(handle_file, source)
        futures.append(future)

total_count = len(futures)
completed_count = 0
failed_count = 0
for future in concurrent.futures.as_completed(futures):
    completed_count += 1
    source, result = future.result()
    if not result:
        failed_count += 1
        failed_tests.append(source)
    print(f'\rCompleted [{completed_count}/{total_count}], failed {failed_count}', end='')

end_time = time.time()
tests_duration = end_time - start_time

print()
print()

if len(failed_tests) > 0:
    print('Failed tests:')
    for test in sorted(failed_tests):
        print(test)

print(f'Completed {total_count}, failed {len(failed_tests)}')
print(f'Total test duration: {tests_duration:.2f} s')

