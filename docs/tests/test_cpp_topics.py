"""Build a small C++ reference to check topic filtering and symbol names."""

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from sphinx.util.inventory import InventoryFile


@unittest.skipUnless(shutil.which('doxygen'), 'Doxygen is required')
class TopicReferenceTest(unittest.TestCase):
    def test_qualified_symbols_and_nested_types(self):
        extension = Path(__file__).resolve().parents[1] / 'source' / '_ext'
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / 'docs' / 'source'
            headers = root / 'include' / 'snt'
            source.mkdir(parents=True)
            headers.mkdir(parents=True)
            (headers / 'first.h').write_text('''
namespace snt::sample {
class Thing {
public:
    struct Nested { int value; };
    int answer() const;
private:
    int secret;
};
enum class Mode { First, Second };
int evaluate();
namespace math { int sum(); }
}
''')
            (headers / 'second.h').write_text('''
namespace snt::sample { struct Options { double scale; }; }
''')
            implementation = root / 'first.cpp'
            implementation.write_text('''
#include "include/snt/first.h"
int snt::sample::evaluate() { return 42; }
''')
            subprocess.run(
                ['doxygen', '-'], input=f'''
INPUT = {headers} {implementation}
OUTPUT_DIRECTORY = {root / 'doxy'}
RECURSIVE = YES
EXTRACT_ALL = YES
QUIET = YES
GENERATE_HTML = NO
GENERATE_LATEX = NO
GENERATE_XML = YES
''', text=True, capture_output=True, check=True,
            )
            (source / 'conf.py').write_text(f'''
import sys
sys.path.insert(0, {str(extension)!r})
extensions = ['breathe', 'cpp_topics']
breathe_projects = {{'snt': {str(root / 'doxy' / 'xml')!r}}}
breathe_default_project = 'snt'
nitpick_ignore = [('cpp:identifier', name) for name in
                  ['snt', 'snt::sample', 'snt::sample::math']]
''')
            (source / 'index.rst').write_text('''Reference
=========

.. toctree::

   first
   second

:cpp:class:`snt::sample::Thing`
:cpp:class:`snt::sample::Thing::Nested`
:cpp:class:`snt::sample::Options`
:cpp:func:`snt::sample::Thing::answer`
:cpp:func:`snt::sample::evaluate`
:cpp:func:`snt::sample::math::sum`
:cpp:enum:`snt::sample::Mode`
''')
            for page, header in [('first', 'first.h'), ('second', 'second.h')]:
                (source / f'{page}.rst').write_text(f'''{page}
{'=' * len(page)}

.. doxygentopic:: snt::sample
   :members:
   :undoc-members:
   :headers: include/snt/{header}
''')
            output = root / 'html'
            result = subprocess.run(
                [sys.executable, '-m', 'sphinx', '-E', '-n', '-W', '--keep-going',
                 '-b', 'html', str(source), str(output)],
                text=True, capture_output=True,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            with (output / 'objects.inv').open('rb') as stream:
                inventory = InventoryFile.load(stream, '', lambda uri, location: location)
            names = {name for kind, objects in inventory.items()
                     if kind.startswith('cpp:') for name in objects}
            self.assertIn('snt::sample::Thing::Nested::value', names)
            self.assertNotIn('snt::sample::Thing::secret', names)
            self.assertFalse(any('snt::sample::snt::sample' in name for name in names))
            self.assertNotIn('Options', (output / 'first.html').read_text())


if __name__ == '__main__':
    unittest.main()
