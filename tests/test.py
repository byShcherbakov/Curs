"""Differential and negative tests; Python standard library only."""
from pathlib import Path
import json
import random
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / ('py2cpp.exe' if sys.platform == 'win32' else 'py2cpp')
CXX = shutil.which('g++')
results = []

def run(command, **kwargs):
    return subprocess.run(command, capture_output=True, text=True,
                          encoding='utf-8', timeout=15, **kwargs)

positive = {
    'demo': (ROOT / 'input.txt').read_text(encoding='utf-8'),
    'precedence': 'print(2 + 3 * 4, (2 + 3) * 4, 20 - 5 - 2)\n',
    'logic': 'print(not False and True or False)\n',
    'short_circuit': 'print(False and 1 / 0 > 0, True or 1 / 0 > 0)\n',
    'true_division': 'print(7 / 2, 8 / 2, -7 / 2)\n',
    'negative_floor_mod': 'print(-7 // 3, -7 % 3, 7 // -3, 7 % -3)\n',
    'strings': 'x = "Hello"\ny = ", world"\nprint(x + y, x == "Hello")\n',
    'escapes': 'print("a\\nb", "quote: \\\"", "slash: \\\\")\n',
    'unicode': 'print("Привет, Илья!")\n',
    'floats': 'x = .5\ny = 2e1\nprint(x + y, x * 2, 1.25)\n',
    'descending_range': 's = 0\nfor i in range(5, 0, -2):\n    s = s + i\nprint(s)\n',
    'empty_range': 'i = 42\nfor i in range(0):\n    print(i)\nprint(i)\n',
    'range_capture': 'n = 4\nfor i in range(n):\n    n = 0\n    print(i)\n',
    'loop_variable': 'i = 0\nfor i in range(3):\n    pass\nprint(i)\n',
    'changed_loop_variable': 'i = 0\nfor i in range(3):\n    i = 9\nprint(i)\n',
    'continue_break': 'for i in range(8):\n    if i == 2:\n        continue\n    if i == 5:\n        break\n    print(i)\n',
    'nested_loops': 's = 0\nfor i in range(3):\n    for j in range(2):\n        s = s + i * j\nprint(s)\n',
    'branches': 'if False:\n    x = 1\nelif True:\n    x = 2\nelse:\n    x = 3\nprint(x)\n',
    'cpp_keyword': 'classify = 4\nnamespace = 5\nprint(classify + namespace)\n',
    'blank_comments': '# first\n\nx = 2\nif x == 2:\n    # comment\n\n    print(x) # end\n',
    'no_final_newline': 'x = 2\nprint(x)',
    'crlf': 'x = 1\r\nif x == 1:\r\n    print(x)\r\n',
    'bom': '\ufeffprint(3)\n',
    'int_limit': 'print(9223372036854775807)\n',
}
negative = {
    'reserved_keyword': 'class = 3\n',
    'unknown_name': 'print(missing)\n',
    'type_change': 'x = 1\nx = "str"\n',
    'possible_unassigned': 'if False:\n    x = 1\nprint(x)\n',
    'while_unassigned': 'while False:\n    x = 1\nprint(x)\n',
    'for_unassigned': 'for i in range(0):\n    pass\nprint(i)\n',
    'numeric_condition': 'if 1:\n    pass\n',
    'numeric_and': 'print(1 and 2)\n',
    'bad_arithmetic': 'print("abc" - 2)\n',
    'break_outside': 'break\n',
    'continue_outside': 'continue\n',
    'bad_range_type': 'for i in range(2.5):\n    pass\n',
    'bad_range_arity': 'for i in range(1,2,3,4):\n    pass\n',
    'chained_compare': 'print(1 < 2 < 3)\n',
    'bad_indent': 'if True:\n  print(1)\n',
    'tab_indent': 'if True:\n\tprint(1)\n',
    'bad_character': 'x = 1 @ 2\n',
    'unclosed_string': 'print("abc)\n',
    'unsupported_escape': 'print("\\q")\n',
    'leading_zero': 'x = 012\n',
    'integer_overflow': 'x = 9223372036854775808\n',
    'float_overflow': 'x = 1e999\n',
    'two_syntax_errors': 'x = * 4\nprint(1 + )\n',
}
# One generated program tests 240 arithmetic results with signed divisors.
rng = random.Random(744)
random_lines = []
for _ in range(120):
    a, b = rng.randint(-10000, 10000), rng.choice([i for i in range(-19,20) if i])
    random_lines.append(f'print({a} // {b}, {a} % {b})')
positive['random_floor_mod_120'] = '\n'.join(random_lines) + '\n'

if not CXX:
    raise SystemExit('g++ is required')
with tempfile.TemporaryDirectory() as temporary:
    temp = Path(temporary)
    for name, source in positive.items():
        src, cpp, exe = temp/'input.txt', temp/'output.cpp', temp/'run'
        src.write_text(source, encoding='utf-8', newline='')
        translated = run([str(BIN), str(src), str(cpp)])
        assert translated.returncode == 0, (name, translated.stderr)
        built = run([CXX, '-std=c++17', '-Wall', '-Wextra', str(cpp), '-o', str(exe)])
        assert built.returncode == 0, (name, built.stderr)
        native, reference = run([str(exe)]), run([sys.executable, str(src)])
        assert native.returncode == reference.returncode == 0, (name, native.stderr)
        assert native.stdout == reference.stdout, (name, native.stdout, reference.stdout)
        results.append({'name': name, 'kind': 'differential', 'status': 'PASS'})
    for name, source in negative.items():
        src, dst = temp/'invalid.txt', temp/'preserved.txt'
        src.write_text(source, encoding='utf-8')
        dst.write_text('PRESERVE', encoding='utf-8')
        result = run([str(BIN), str(src), str(dst)])
        assert result.returncode == 1 and 'error:' in result.stderr, (name, result.stderr)
        assert dst.read_text() == 'PRESERVE', name
        if name == 'two_syntax_errors':
            assert result.stderr.count('syntax error:') == 2, result.stderr
        results.append({'name': name, 'kind': 'negative', 'status': 'PASS'})
    for name, source in {
        'division_zero': 'x = 0\nprint(1 / x)\n',
        'floor_zero': 'print(1 // 0)\n',
        'mod_zero': 'print(1 % 0)\n',
        'zero_step': 'for i in range(1, 5, 0):\n    pass\n',
    }.items():
        src, cpp, exe = temp/'runtime.txt', temp/'runtime.cpp', temp/'runtime'
        src.write_text(source)
        assert run([str(BIN), str(src), str(cpp)]).returncode == 0
        assert run([CXX, '-std=c++17', str(cpp), '-o', str(exe)]).returncode == 0
        result = run([str(exe)])
        assert result.returncode == 2 and 'runtime error:' in result.stderr, result.stderr
        results.append({'name': name, 'kind': 'runtime', 'status': 'PASS'})
    result = run([str(BIN), str(temp/'missing.txt'), str(temp/'out.txt')])
    assert result.returncode == 2
    results.append({'name': 'missing_file', 'kind': 'io', 'status': 'PASS'})
    src = temp/'same.txt'; src.write_text('print(1)\n')
    assert run([str(BIN), str(src), str(src)]).returncode == 2
    assert src.read_text() == 'print(1)\n'
    results.append({'name': 'same_path', 'kind': 'io', 'status': 'PASS'})
(ROOT/'test_results.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
print(f'PASS: {len(results)} tests; 120 random signed division pairs included')
