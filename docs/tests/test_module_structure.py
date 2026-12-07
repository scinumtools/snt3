"""Check module and interface documentation precedence."""

import json
from pathlib import Path
import re
import unittest


MODULES = Path(__file__).resolve().parents[1] / 'source' / 'modules'
FEATURE_CATALOG = Path(__file__).resolve().parents[1] / 'source' / '_data' / 'feature_matrix.json'
FEATURE_MODULES = ('puq', 'mat', 'dip', 'api', 'exs', 'val')
LANGUAGE_INTERFACES = {'cpp', 'python', 'c', 'rust', 'web'}
APPLICATION_INTERFACES = {'cli', 'viewer', 'rest', 'mcp', 'cmake'}

MODULE_INTERFACES = {
    'puq': LANGUAGE_INTERFACES | APPLICATION_INTERFACES,
    'mat': LANGUAGE_INTERFACES | APPLICATION_INTERFACES,
    'dip': LANGUAGE_INTERFACES | APPLICATION_INTERFACES,
    'api': {'cpp', 'python', 'cli', 'rest', 'mcp', 'cmake'},
    'exs': {'cpp', 'python', 'cli', 'viewer', 'cmake'},
    'val': {'cpp', 'python', 'cli', 'cmake'},
}

REQUIRED_FEATURE_DOCS = {
    'puq': {'quantities', 'calculation', 'conversion'},
    'mat': {'model', 'matter', 'workflows', 'limits'},
    'dip': {
        'getting-started', 'basic-usage', 'inspection', 'persistence',
        'traceability', 'generation', 'patterns', 'adapters', 'report',
        '../../integrations/devtools',
    },
    'api': {'concepts', 'puq', 'mat', 'dip'},
    'exs': {'basic-usage', 'operators-and-order', 'custom-operations', 'settings'},
    'val': {'concepts', 'workflows'},
}

MODULE_MENU_DOCS = {
    'puq': ('quantities', 'getting-started', 'limits'),
    'mat': ('model', 'usage', 'limits'),
    'dip': ('concepts', 'getting-started', 'limits'),
    'api': ('concepts', 'getting-started', 'limits'),
    'exs': ('concepts', 'getting-started', 'limits'),
    'val': ('concepts', 'getting-started', 'limits'),
}

MODULE_LEADS = {
    'puq': ('quantities', 'getting-started', 'workflows'),
    'mat': ('model', 'usage', 'workflows'),
    'dip': ('concepts', 'getting-started', 'workflows'),
    'api': ('concepts', 'getting-started', 'workflows'),
    'exs': ('concepts', 'getting-started', 'workflows'),
    'val': ('concepts', 'getting-started', 'workflows'),
}

INTERFACE_PAGES = {
    'puq': ('python', 'c', 'rust', 'web', 'cli'),
    'mat': ('python', 'c', 'rust', 'web', 'cli'),
    'dip': ('python', 'c', 'rust', 'web', 'cli'),
}

REDUCED_MODULES = {
    'core': ('concepts', 'getting-started', 'workflows'),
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


def menu_doc_links(text):
    """Return menu links before the first hidden toctree."""

    menu = text.split('.. toctree::', 1)[0]
    return tuple(re.findall(r'^\* :doc:`[^<`]+<([^>]+)>`', menu, re.MULTILINE))


class ModulePagePrecedenceTest(unittest.TestCase):
    def test_matrix_modules_end_with_limits_then_feature_matrix(self):
        for module in FEATURE_MODULES:
            with self.subTest(module=module):
                text = read_page(module, 'index')
                trees = toctrees(text)
                lead = MODULE_LEADS[module]
                self.assertGreaterEqual(len(trees), 1)
                self.assertEqual(trees[0][:len(lead)], lead)
                self.assertEqual(trees[0][-1], 'limits')
                self.assertIn(':doc:`Limits and compatibility <limits>`', text)
                self.assertEqual(top_level_sections(text)[-1], 'Feature matrix')
                self.assertNotIn('Interfaces', top_level_sections(text))
                self.assertIn(f'.. feature-matrix:: {module}', text)
                self.assertEqual(menu_doc_links(text), MODULE_MENU_DOCS[module])
                if module in INTERFACE_PAGES:
                    expected = tuple(
                        f'interfaces/{page}' for page in INTERFACE_PAGES[module]
                    )
                    self.assertEqual(trees[-1], expected)
                else:
                    self.assertEqual(len(trees), 1)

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
                self.assertNotIn('Feature matrix', headings)
                self.assertNotIn('References', headings)


class FeatureMatrixCatalogTest(unittest.TestCase):
    def test_catalog_defines_complete_checked_matrices(self):
        catalog = json.loads(FEATURE_CATALOG.read_text(encoding='utf-8'))
        self.assertEqual(set(catalog), set(FEATURE_MODULES))
        for module, spec in catalog.items():
            with self.subTest(module=module):
                interfaces = spec['interfaces']
                interface_ids = [interface['id'] for interface in interfaces]
                self.assertEqual(len(interface_ids), len(set(interface_ids)))
                self.assertEqual(set(interface_ids), MODULE_INTERFACES[module])
                self.assertLessEqual(
                    set(interface_ids),
                    LANGUAGE_INTERFACES | APPLICATION_INTERFACES,
                )
                boundary_labels = spec.get('boundary_labels', {})
                self.assertLessEqual(set(boundary_labels), set(interface_ids))
                for label in boundary_labels.values():
                    self.assertIsInstance(label, str)
                    self.assertTrue(label.strip())
                if boundary_labels:
                    self.assertTrue(spec.get('boundary_note', '').strip())
                self.assertIn('cpp', interface_ids)
                if 'viewer' in interface_ids:
                    self.assertEqual(
                        [interface['label'] for interface in interfaces
                         if interface['id'] == 'viewer'],
                        ['GUI Viewer'],
                    )
                self.assertTrue(spec['caption'])
                self.assertEqual(len(spec['widths']), len(interfaces) + 1)
                for interface in interfaces:
                    if 'doc' in interface:
                        path = MODULES / module / f"{interface['doc']}.rst"
                        self.assertTrue(path.is_file(), path)
                feature_docs = set()
                for feature in spec['features']:
                    self.assertRegex(feature['id'], rf'^{module.upper()}-\d{{2}}$')
                    self.assertTrue(feature['label'])
                    self.assertTrue(feature['description'].strip())
                    path = (MODULES / module / feature['doc']).with_suffix('.rst')
                    self.assertTrue(path.is_file(), path)
                    feature_docs.add(feature['doc'])
                    self.assertEqual(set(feature['support']), set(interface_ids))
                    self.assertLessEqual(
                        set(feature['support'].values()),
                        {'yes', 'partial', 'no'},
                    )
                    for interface_id, status in feature['support'].items():
                        if boundary_labels and status == 'no':
                            self.assertIn(interface_id, boundary_labels)
                self.assertLessEqual(REQUIRED_FEATURE_DOCS[module], feature_docs)

    def test_partial_support_links_to_limitations_documentation(self):
        catalog = json.loads(FEATURE_CATALOG.read_text(encoding='utf-8'))
        for module, spec in catalog.items():
            docs = {
                interface['id']: MODULES / module / f"{interface['doc']}.rst"
                for interface in spec['interfaces'] if interface.get('doc')
            }
            partial = {
                interface_id
                for feature in spec['features']
                for interface_id, status in feature['support'].items()
                if status == 'partial'
            }
            for interface_id in partial:
                with self.subTest(module=module, interface=interface_id):
                    self.assertIn('Current limitations and differences',
                                  docs[interface_id].read_text(encoding='utf-8'))


class InterfacePagePrecedenceTest(unittest.TestCase):
    def test_interface_pages_use_workflow_and_lookup_order(self):
        for module, interface_pages in INTERFACE_PAGES.items():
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
