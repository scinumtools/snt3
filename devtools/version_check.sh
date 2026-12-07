#!/usr/bin/env bash

# Check that versions derived from settings.env are synchronized.

set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
PYTHON=${PYTHON:-python3}

cd "$ROOT"

echo "pyproject.toml                   version from settings.env (dynamic metadata)"
echo "settings.env                    " "$(sed -n 's/^CODE_VERSION=/CODE_VERSION=/p' settings.env)"
echo "docs/dipl/specification.md      " "$(sed -n 's/^version:/version:/p' docs/dipl/specification.md)"
echo "docs/puel/specification.md      " "$(sed -n 's/^version:/version:/p' docs/puel/specification.md)"

"$PYTHON" bindings/rust/sync_version.py
cmake -P bindings/web/package.cmake
"$PYTHON" docs/dipl/cheatsheet/check_resource.py
