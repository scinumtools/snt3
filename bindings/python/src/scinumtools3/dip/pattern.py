"""Native scientific file patterns; no Python file-format backend is required."""
from .._snt import dip as _dip

Options = _dip.pattern.Options
Flags = _dip.pattern.Flags
Datatype = _dip.pattern.Datatype
Field = _dip.pattern.Field
Dataset = _dip.pattern.Dataset
Dimension = _dip.pattern.Dimension
Group = _dip.pattern.Group
Pattern = _dip.pattern.Pattern
Reader = _dip.pattern.Reader
Extractor = _dip.pattern.Extractor
Checker = _dip.pattern.Checker
Difference = _dip.pattern.Difference
CheckResult = _dip.pattern.CheckResult
compare = _dip.pattern.compare
