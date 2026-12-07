import importlib.util
import os
import subprocess
import sys
import textwrap
from pathlib import Path

import pytest

repo = Path(__file__).resolve().parents[3]

sys.path.insert(0, os.environ.get("SNT_TEST_PYTHON_DIR", str(repo / "build/python")))

print("\nFIRST 10 sys.path entries:")
for p in sys.path[:10]:
    print(" ", p)

spec = importlib.util.find_spec("scinumtools3")
print("\nscinumtools3 spec =", spec)

if spec:
    print("origin =", spec.origin)
    print("locations =", spec.submodule_search_locations)


@pytest.fixture
def run_h5py():
    """Use h5py's own HDF5 library to prepare files for the native reader."""
    if importlib.util.find_spec("h5py") is None:
        if os.environ.get("SNT_REQUIRE_H5PY") == "1":
            pytest.fail("h5py is required for independent HDF5 compatibility checks")
        pytest.skip("h5py is unavailable")

    def run(source, *arguments):
        # Windows DLL names are shared; two HDF5 versions make poor roommates.
        program = "import sys\nimport h5py\nimport numpy as np\n" + textwrap.dedent(source)
        result = subprocess.run(
            [sys.executable, "-c", program, *(str(argument) for argument in arguments)],
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=30,
            check=False,
        )
        assert result.returncode == 0, f"h5py fixture failed:\n{result.stdout}\n{result.stderr}"

    return run


@pytest.fixture(scope="session")
def data_dir():
    """ This fixture is used as a prefix path for all test files
    in this pytest directory, e.g.:
    str(data_dir / "dip/example.dip")
    """
    return Path(__file__).parent
