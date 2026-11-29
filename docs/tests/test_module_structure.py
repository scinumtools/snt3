"""Check module and interface documentation precedence."""

from pathlib import Path
import unittest


MODULES = Path(__file__).resolve().parents[1] / 'source' / 'modules'

FULL_MODULES = {
    'puq': (('quantities', 'getting-started', 'workflows'),
            ('python', 'c', 'rust', 'web', 'cli')),
    'mat': (('model', 'usage', 'workflows'),
            ('python', 'c', 'rust', 'web', 'cli')),
    'dip': (('concepts', 'getting-started', 'workflows'),
            ('python', 'c', 'rust', 'web', 'cli')),
    'api': (('concepts', 'getting-started', 'workflows'), None),
}

REDUCED_MODULES = {
    'core': ('concepts', 'getting-started', 'workflows'),
    'val': ('concepts', 'getting-started', 'workflows'),
    'exs': ('concepts', 'getting-started', 'workflows'),
}

ADORNMENTS = '=-~^"\'`#*+:._'


def read_page(module, page):
    return (MODULES / module / f'{page}.rst').read_text()


def toctrees(text):
    """Return the entries of each RST toctree in *text*."""
    lines = text.splitlines()
    found = []
    index = 0
    while index < len(lines):
        line = lines[index]
        if line.strip() != '.. toctree::':
            index += 1
            continue
        indent = len(line) - len(line.lstrip())
        entries = []
        index += 1
        while index < len(lines):
            current = lines[index]
            stripped = current.strip()
            if stripped and len(current) - len(current.lstrip()) <= indent:
                break
            if stripped and not stripped.startswith(':'):
                entries.append(stripped)
            index += 1
        found.append(tuple(entries))
    return found


def sections(text):
    """Return (title, level) pairs using the order of RST adornments."""
    lines = text.splitlines()
    styles = {}
    found = []
    for index in range(1, len(lines)):
        underline = lines[index].strip()
        title = lines[index - 1].strip()
        if (len(underline) >= 3 and len(set(underline)) == 1
                and underline[0] in ADORNMENTS and title):
            level = styles.setdefault(underline[0], len(styles))
            found.append((title, level))
    return found


def top_level_sections(text):
    """Return page-level sections, excluding the page title."""
    return [title for title, level in sections(text) if level == 1]


class ModulePagePrecedenceTest(unittest.TestCase):
    def test_full_modules_end_with_limits_then_interfaces(self):
        for module, (lead, interface_pages) in FULL_MODULES.items():
            with self.subTest(module=module):
                text = read_page(module, 'index')
                trees = toctrees(text)
                self.assertGreaterEqual(len(trees), 1)
                self.assertEqual(trees[0][:len(lead)], lead)
                self.assertEqual(trees[0][-1], 'limits')
                self.assertIn(':doc:`Limits and compatibility <limits>`', text)
                self.assertEqual(top_level_sections(text)[-1], 'Interfaces')
                if interface_pages is None:
                    self.assertEqual(len(trees), 1)
                else:
                    expected = tuple(f'interfaces/{page}' for page in interface_pages)
                    self.assertEqual(trees[-1], expected)

    def test_reduced_modules_end_with_limits(self):
        for module, lead in REDUCED_MODULES.items():
            with self.subTest(module=module):
                text = read_page(module, 'index')
                trees = toctrees(text)
                self.assertEqual(len(trees), 1)
                self.assertEqual(trees[0][:len(lead)], lead)
                self.assertEqual(trees[0][-1], 'limits')
                self.assertIn(':doc:`Limits and compatibility <limits>`', text)
                headings = [title for title, _ in sections(text)]
                self.assertNotIn('Interfaces', headings)
                self.assertNotIn('References', headings)


class InterfacePagePrecedenceTest(unittest.TestCase):
    def test_interface_pages_use_workflow_and_lookup_order(self):
        for module, (_, interface_pages) in FULL_MODULES.items():
            if interface_pages is None:
                continue
            interface_dir = MODULES / module / 'interfaces'
            with self.subTest(module=module):
                self.assertFalse((interface_dir / 'index.rst').exists())
                for page in interface_pages:
                    with self.subTest(module=module, page=page):
                        path = interface_dir / f'{page}.rst'
                        self.assertTrue(path.is_file(), path)
                        headings = top_level_sections(path.read_text())
                        reference = ('Command reference' if page == 'cli'
                                     else 'Binding reference')
                        required = [
                            'Basic examples',
                            'Common workflows',
                            'Current limitations and differences',
                            reference,
                        ]
                        self.assertEqual(headings[0], required[0])
                        positions = [headings.index(title) for title in required]
                        self.assertEqual(positions, sorted(positions))
                        self.assertEqual(headings[-1], reference)
                        self.assertNotIn('Call map', headings)
                        self.assertNotIn('Command map', headings)


if __name__ == '__main__':
    unittest.main()
