"""Check bookmark routing without requiring a browser or a published site."""

from pathlib import Path
import shutil
import subprocess
import unittest


@unittest.skipUnless(shutil.which('node'), 'Node.js is required')
class LegacyLinkTest(unittest.TestCase):
    def test_mat_bookmarks(self):
        script = (Path(__file__).resolve().parents[1]
                  / 'source/_static/mat-legacy-links.js')
        result = subprocess.run(['node', '-e', r'''
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const source = fs.readFileSync(process.argv[1], 'utf8');
function visit(href) {
  const url = new URL(href);
  const replacements = [];
  const events = {};
  const location = {
    href, pathname: url.pathname, hash: url.hash, search: url.search,
    replace: target => replacements.push(target),
  };
  const window = {location, addEventListener: (name, fn) => events[name] = fn};
  vm.runInNewContext(source, {window, URL});
  return {location, replacements, events};
}
const base = 'https://example.test/snt3/modules/mat/';
const bookmarks = {
  model: 'model.html#model',
  'formula-syntax': 'model.html#formula-syntax',
  normalization: 'matter.html#normalization',
  'matter-semantics': 'matter.html#matter-semantics',
  'typed-results': 'matter.html#typed-results',
  'standalone-use': 'usage.html#standalone-use',
  'application-facade-python-and-cli': 'workflows.html#use-the-application-facade',
  'physical-assumptions-and-limits': 'limits.html',
  'compiled-reference-data': 'limits.html#compiled-reference-data',
  'model-limits': 'limits.html#model-limits',
};
for (const [fragment, destination] of Object.entries(bookmarks)) {
  for (const page of ['', 'index.html']) {
    const visitResult = visit(base + page + '#' + fragment);
    assert.deepEqual(visitResult.replacements, [base + destination]);
  }
}
for (const fragment of ['', '#interfaces', '#unknown', '#__proto__']) {
  assert.deepEqual(visit(base + 'index.html' + fragment).replacements, []);
}
assert.deepEqual(visit('https://example.test/modules/puq/index.html#model')
  .replacements, []);
assert.deepEqual(visit(base + 'index.html?highlight=water#normalization')
  .replacements, [base + 'matter.html?highlight=water#normalization']);
const changed = visit(base + 'index.html');
changed.location.hash = '#formula-syntax';
changed.events.hashchange();
assert.deepEqual(changed.replacements, [base + 'model.html#formula-syntax']);
''', str(script)], text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
