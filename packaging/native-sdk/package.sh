#!/usr/bin/env bash
set -euo pipefail

usage() {
    echo "usage: $0 <install-prefix> <release-tag> <target> <compiler> <hdf5-provider> <output-dir> <license>" >&2
    exit 2
}

test "$#" -eq 7 || usage

prefix=$1
release_tag=$2
target=$3
compiler=$4
hdf5_provider=$5
output_dir=$6
license=$7

test -d "$prefix"
test -f "$license"
test -n "$release_tag"
test -n "$target"

version=${release_tag#v}
package_name="snt3-sdk-${release_tag}-${target}"
stage_root="$output_dir/stage"
package="$stage_root/$package_name"
archive="$output_dir/$package_name.tar.gz"

rm -rf "$package"
mkdir -p "$package" "$output_dir"
cp -R "$prefix"/. "$package"/
cp "$license" "$package/LICENSE"

runtime=unknown
case "$target" in
    *windows-gnu) runtime=stdc++ ;;
    *windows*) runtime=msvc ;;
    *darwin*) runtime=libc++ ;;
esac
runtime_file="$package/lib/cmake/snt/snt-cxx-runtime.txt"
if test -f "$runtime_file"; then
    runtime=$(sed -n '1p' "$runtime_file")
fi

library_extension=a
case "$target" in
    *windows-msvc) library_extension=lib ;;
esac

library_files=$(find "$package/lib" -maxdepth 1 -type f \
    \( -name "libsnt-*.${library_extension}" -o -name "snt-*.${library_extension}" \) | sort)
test -n "$library_files" || {
    echo "No SNT static libraries found in $package/lib" >&2
    exit 1
}

for name in snt-c snt-api snt-mat snt-dip snt-puq snt-val snt-exs snt-core; do
    found=0
    while IFS= read -r library; do
        case "$(basename "$library")" in
            "lib${name}.a"|"${name}.lib") found=1 ;;
        esac
    done <<EOF
$library_files
EOF
    test "$found" -eq 1 || {
        echo "Missing SDK library $name in $package/lib" >&2
        exit 1
    }
done

libraries_json=$(printf '%s\n' "$library_files" | sed 's#^.*/##' | sed 's/.*/"&"/' | paste -sd, -)
built_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)

cat > "$package/SDK_MANIFEST.json" <<EOF
{
  "format": "snt3-native-sdk/1",
  "version": "$version",
  "release": "$release_tag",
  "target": "$target",
  "compiler": "$compiler",
  "cxx_runtime": "$runtime",
  "hdf5_provider": "$hdf5_provider",
  "cmake_package": "lib/cmake/snt",
  "c_abi_headers": "include/snt/c",
  "libraries": [$libraries_json],
  "built_at": "$built_at"
}
EOF

cat > "$package/README.md" <<EOF
# SNT3 native SDK $release_tag

Target: \`$target\`  
Compiler: \`$compiler\`  
C++ runtime: \`$runtime\`  
HDF5 provider: \`$hdf5_provider\`

Use this directory as an install prefix:

\`\`\`sh
export SNT3_PREFIX="\$(pwd)/$package_name"
\`\`\`

CMake consumers can use \`find_package(snt CONFIG REQUIRED)\` and link the
exported \`snt-c\` target. HDF5 C development libraries must be available to
the consumer and ABI-compatible with the build used for this SDK.

See \`SDK_MANIFEST.json\` for the exact target, runtime, and library list.
EOF

(
    cd "$stage_root"
    tar -czf "$archive" "$package_name"
)

(
    cd "$output_dir"
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$(basename "$archive")" > "$(basename "$archive").sha256"
    else
        shasum -a 256 "$(basename "$archive")" > "$(basename "$archive").sha256"
    fi
)

rm -rf "$stage_root"
printf '%s\n' "$archive"
