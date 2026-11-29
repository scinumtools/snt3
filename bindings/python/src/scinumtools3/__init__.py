from . import _snt

__version__ = _snt.__version__

from ._snt import *

# Prefer the Python package surface over the raw extension submodule. The
# package exposes the native MAT object model together with records and enums
# registered by the API facade.
if hasattr(_snt, "mat"):
    from importlib import import_module as _import_module

    mat = _import_module(__name__ + ".mat")
