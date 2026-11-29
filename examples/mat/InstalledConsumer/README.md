# Installed MAT consumer

This project validates that an installed SciNumTools package exposes the
public MAT headers and propagates the PUQ dependency through `snt-mat`.

Configure it with `CMAKE_PREFIX_PATH` set to the installation prefix. It does
not require DIPL and does not include any DIP or EXS header directly.
