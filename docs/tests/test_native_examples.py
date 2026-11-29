"""Compile documented first-run examples against the public C++ headers."""

from pathlib import Path
import os
import re
import shlex
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
COMPILER = shlex.split(os.environ.get('CXX', 'c++'))


def cpp_blocks(page):
    for block in re.findall(
            r'\.\. code-block:: cpp\n\n((?:   .*\n|\n)+)', page.read_text()):
        yield '\n'.join(line[3:] if line.startswith('   ') else line
                        for line in block.splitlines())


@unittest.skipUnless(COMPILER and shutil.which(COMPILER[0]),
                     'A C++17 compiler is required')
class NativeExampleTest(unittest.TestCase):
    def compile(self, code):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / 'main.cpp'
            source.write_text(code + '\n')
            result = subprocess.run(
                COMPILER + ['-std=c++17', '-fsyntax-only',
                            '-I' + str(ROOT / 'include'), str(source)],
                text=True, capture_output=True,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_getting_started_examples(self):
        for module in ('core', 'val', 'exs', 'puq', 'mat', 'dip', 'api'):
            with self.subTest(module=module):
                name = 'usage' if module == 'mat' else 'getting-started'
                page = ROOT / 'docs/source/modules' / module / f'{name}.rst'
                code = next(cpp_blocks(page))
                self.assertIn('int main()', code)
                self.compile(code)

    def test_exs_settings_initialization(self):
        page = ROOT / 'docs/source/modules/exs/workflows.rst'
        block = next(code for code in cpp_blocks(page)
                     if 'struct Settings' in code)
        # The subsequent solver uses CustomAtom from the linked detailed
        # example. Check the settings declaration and initialization here.
        settings = block.split('snt::exs::Solver<', 1)[0]
        self.compile('#include <snt/exs/settings.h>\n' + settings
                     + '\nint main() {}')


if __name__ == '__main__':
    unittest.main()
