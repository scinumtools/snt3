# Configuration file for the Sphinx documentation builder.
#
# For the full list of built-in configuration values, see the documentation:
# https://www.sphinx-doc.org/en/master/usage/configuration.html

# -- Project information -----------------------------------------------------
# https://www.sphinx-doc.org/en/master/usage/configuration.html#project-information

project = 'scinumtools3'
copyright = '2025, Ondrej Pego Jaura'
author = 'Ondrej Pego Jaura'

# -- General configuration ---------------------------------------------------
# https://www.sphinx-doc.org/en/master/usage/configuration.html#general-configuration

import os
import re
import sys
import glob
import sysconfig
from importlib.util import find_spec

# Use the installed package (as in CI), or a compiled in-tree package for
# local builds. Source-only wrappers cannot expose the pybind11 API.
_docs_root = os.path.abspath(os.path.join(os.path.dirname(__file__), '../..'))


def _read_release():
   settings = os.path.join(_docs_root, 'settings.env')
   with open(settings, encoding='utf-8') as stream:
      for line in stream:
         match = re.fullmatch(r'CODE_VERSION=(\S+)\s*', line)
         if match:
            return match.group(1)
   raise RuntimeError(f'CODE_VERSION is missing from {settings}')


release = _read_release()
version = release

_dipl_highlight = os.path.join(_docs_root, 'docs', 'dipl', 'highlight', 'pygments')
sys.path.insert(0, _dipl_highlight)
_python_builds = [os.path.join(_docs_root, 'build', 'python')]
_python_builds.extend(glob.glob(os.path.join(_docs_root, 'build', '*', 'python')))
if find_spec('scinumtools3') is None:
   _extension_suffix = sysconfig.get_config_var('EXT_SUFFIX') or ''
   for _python_build in _python_builds:
      if os.path.isfile(os.path.join(_python_build, 'scinumtools3', '_snt' + _extension_suffix)):
         sys.path.insert(0, _python_build)
         break

try:
   from scinumtools3 import _snt
except ImportError as exc:
   raise RuntimeError(
      'Python API documentation requires the compiled scinumtools3 package. '
      'Run python -m pip install ".[docs]" or build the Python bindings '
      'with the same Python interpreter used by Sphinx.'
   ) from exc

extensions = [
   'sphinx.ext.autodoc',
   'breathe',
   'breathe_workarounds',
   'cpp_topics',
   'feature_matrix',
   'code_tabs',
]

sys.path.insert(0, os.path.join(_docs_root, 'docs', 'source', '_ext'))

breathe_projects = {'snt': os.path.join(_docs_root, 'docs', 'doxy', 'xml')}
breathe_default_project = 'snt'

from sphinx.highlighting import lexers
from syntax_lexer import SyntaxLexer

lexers['dipl'] = SyntaxLexer()

templates_path = ['_templates']
exclude_patterns = []



# -- Options for HTML output -------------------------------------------------
# https://www.sphinx-doc.org/en/master/usage/configuration.html#options-for-html-output

html_theme = 'sphinx_rtd_theme'
html_logo = '_static/snt-logo-dark.png'
html_static_path = ['_static']
html_extra_path = ['../dipl/cheatsheet/dipl-cheatsheet.pdf']
html_css_files = ['dipl.css', 'puq-converter.css']
html_js_files = [
    'mat-legacy-links.js',
    ('puq-converter.js', {'type': 'module'}),
    ('//gc.zgo.at/count.js', {'async': 'async', 'data-goatcounter': 'https://snt.goatcounter.com/count'}),
]
