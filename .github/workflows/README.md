# Workflow layout

## Normal code changes

- `ci-build.yml` builds and tests the native project on Linux, macOS, Windows, and Windows x86 (vcpkg/gtest/32-bit Python).
- `ci-coverage.yml` builds with coverage enabled, runs `ctest`, uploads HTML/LCOV artifacts, and reports to Codecov.
- `ci-rust.yml` tests the Rust workspace with GCC, Clang/libc++, Apple Clang, MSVC, and MinGW/UCRT64.
- `ci-docs.yml` builds HTML, Doxygen, and the specification PDFs on documentation changes. It deploys GitHub Pages only from `main` and only for non-PR runs.
- `build-sdk.yml` builds the native SDK on demand. It is a thin dispatcher over `_native-sdk.yml`.

## Release

`release.yml` is intentionally `workflow_dispatch` only. GitHub does not emit a release event when a draft is created, so a draft never triggers this workflow by itself.

1. Create or push the release tag and create a **draft** GitHub release for it.
2. Run **Release** from `main` with `tag=vX.Y.Z` and `publish=false`.
3. The workflow builds the full native SDK first, then wheels, CLI, crate tests, and PDFs.
   Wheel builds unpack the matching platform SDK artifact and compile only the CPython extension.
   Crate verification unpacks the Linux SDK artifact from that run instead of rebuilding SNT3.
   PDF builds install the Linux cp312 wheel from that run instead of rebuilding the Python package.
4. All assets are attached to the draft. Nothing is published to PyPI or crates.io.
5. Inspect the draft. Rerun with `publish=true` to publish to crates.io and PyPI, and finally publish the draft release.

`replace=false` protects a draft from accidentally overwriting existing assets. `publish=true` always replaces draft assets so a dry run can be followed by a real run.

### Typical dry run

```sh
git tag -a v0.11.2 -m v0.11.2 <commit>
git push origin v0.11.2
gh release create v0.11.2 --draft --title v0.11.2 --notes-file NOTES.md
gh workflow run release.yml -f tag=v0.11.2 -f publish=false
```

Rerun with `-f publish=true` to publish. Use `-f replace=true` when a dry run needs to replace assets already attached to the draft, and `-f expected_commit=<sha>` to assert the tag target explicitly.

### Release assets

- Four `snt3-sdk-vX.Y.Z-<target>.tar.gz` archives with checksums
- Windows/Linux/macOS CLI archives bundled as `snt-vX.Y.Z-bundle.zip` and `snt-vX.Y.Z-bundle.tar.gz`
- `dipl-specification.pdf`, `puel-specification.pdf`, `diph5-specification.pdf`, and `dipl-cheatsheet.pdf`
- A combined `SHA256SUMS`

Wheels and crates are published to PyPI and crates.io, not attached to the release.

### Required repository settings

- `CRATES_IO_TOKEN` secret for crates.io.
- A `pypi` environment configured for PyPI trusted publishing.
- `CODECOV_TOKEN` secret for coverage reporting.

Set `expected_commit` when you want the run to verify that the tag still points at a specific commit before any builds start.

## Tags and failed builds

- Do not move a tag after it has been published or consumed.
- If the bug is only in a workflow or release helper on `main`, fix `main` and rerun the same tag.
- If the tagged source is wrong and nothing has been published, bump the patch version and create a new tag.
- Before publication, deleting and recreating a draft and its tag is acceptable as an emergency cleanup.
- Once PyPI or crates.io has accepted a version, publish a new patch version instead.

## Reusable workflows

- `_native-sdk.yml` builds the report-enabled SDK for four targets. Linux is
  built in `manylinux_2_28` so the same artifact is compatible with wheel builds.
- `_wheels.yml` consumes the Linux, macOS, and Windows SDK artifacts, then
  compiles the 15-wheel CPython matrix and the source distribution. Its three
  SDK artifact inputs are supplied by `release.yml` from the `sdk` job.
- `_cli.yml` builds the three CLI targets and creates the universal bundles.
- `_crates.yml` builds and verifies the Rust crates without publishing them. Pass `sdk_artifact` to reuse a prebuilt SDK; without it the workflow builds SNT3 from source.
- `_pdfs.yml` builds and verifies the four release PDFs.

### Reusing the SDK workflow

`_native-sdk.yml` has a stable `workflow_call` interface. Callers can use it from
another workflow in this repository or from another repository:

```yaml
jobs:
  sdk:
    uses: scinumtools/snt3/.github/workflows/_native-sdk.yml@main
    with:
      tag: v0.11.2

  consume:
    needs: sdk
    runs-on: ubuntu-22.04
    steps:
      - uses: actions/download-artifact@v4
        with:
          name: ${{ needs.sdk.outputs.linux_x86_64 }}
          path: sdk-artifact
```

The outputs are `linux_x86_64`, `macos_arm64`, `windows_msvc`, and
`windows_gnu`; each value is the corresponding `sdk-<target>` artifact name.
Set the optional `ref` input to build source other than the tag.

The CLI still compiles from source because it needs static HDF5/curl and a
different executable configuration. The Python wheels reuse the release SDK
artifacts and compile only the CPython-specific extension for each Python
version. Building the Linux SDK in manylinux keeps its glibc and C++ ABI
compatible with the `manylinux_2_28` wheel container.

The legacy workflows remain under `.github/workflows_old` for reference and are ignored by GitHub Actions.
