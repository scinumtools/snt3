# MAT examples

`Standalone` is built with the project examples and demonstrates formula,
mixture, and matter calculations using only public MAT headers.

`InstalledConsumer` is intentionally not part of the in-tree example build.
It checks the exported CMake package after installation and links only
`snt-mat`.

```bash
cmake -S . -B build-stage-a \
  -DENABLE_DIP=OFF -DENABLE_API=OFF -DENABLE_UNIT_TESTS=OFF \
  -DENABLE_EXEC_APPS=OFF -DENABLE_BINDING_PYTHON=OFF -DENABLE_BINDING_C=OFF
cmake --build build-stage-a -j 8
cmake --install build-stage-a --prefix /tmp/snt-stage-a

cmake -S examples/mat/InstalledConsumer -B /tmp/snt-mat-consumer \
  -DCMAKE_PREFIX_PATH=/tmp/snt-stage-a
cmake --build /tmp/snt-mat-consumer -j 8
/tmp/snt-mat-consumer/snt-mat-consumer
```
