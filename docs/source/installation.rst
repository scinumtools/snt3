Installation
============

SciNumTools v3 can be installed in several ways, depending on how it is
intended to be used. Command-line users can download a precompiled ``snt``
executable from GitHub Releases. Python users can install the Python bindings
from PyPI or Conda, Rust users can add the published crates from crates.io,
while C++ users can use vcpkg, Conan, Homebrew, or build the library directly
from source.

For most users, installing a pre-built package is recommended. Building
from source is useful when developing SciNumTools itself, requiring specific
build options, or integrating a development version of the library.


Precompiled ``snt`` executable
------------------------------

Download either multi-platform bundle (``.tar.gz`` or ``.zip``) from the
`latest GitHub release <https://github.com/scinumtools/snt3/releases/latest>`_,
or use the installer for Linux x86-64 and macOS ARM64. It selects the matching
platform archive from the bundle and installs
``snt`` under ``~/.local`` without administrator rights:

.. code-block:: console

   curl -fsSL https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh | sh

The Linux executable requires system runtime libraries, including libcurl,
libsz.so.2 (Ubuntu package ``libsz2``), and libGL.so.1 (Ubuntu package
``libgl1``). The installer lists missing Linux libraries before activating the
executable, and checks that it runs. If ``~/.local/bin`` is not already on
``PATH``, add it to your shell configuration:

.. code-block:: console

   export PATH="$HOME/.local/bin:$PATH"

To pass options through the pipeline, use ``sh -s --`` followed by the installer
arguments. For example, to select a release and installation directory:

.. code-block:: console

   curl -fsSL https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh | sh -s -- --version vX.Y.Z --prefix /path/to/prefix

You can also save the installer and run it separately. For offline cluster
installation, download the script on a login node with network access:

.. code-block:: console

   curl -fsSLo install-cli.sh https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh

Copy the script and ``snt-vX.Y.Z-bundle.tar.gz`` to the offline node, then run:

.. code-block:: console

   sh install-cli.sh --archive /path/to/snt-vX.Y.Z-bundle.tar.gz

The shell installer also accepts the ZIP bundle when ``unzip`` is available.
Separate platform archives from older releases are accepted as well.

To remove all releases installed by this script, run:

.. code-block:: console

   curl -fsSL https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh | sh -s -- --uninstall

Add ``--version vX.Y.Z`` to remove only one release, and use the same
``--prefix`` value used for installation when installing outside ``~/.local``.
Removing the active release also removes its ``snt`` command symlink. Other
files in the prefix are preserved.
With a saved copy of the script, ``sh install-cli.sh --uninstall`` also works
without network access.

On Windows x86-64, use the PowerShell installer. It installs into the current
user's profile and adds its command directory to the user ``PATH``:

.. code-block:: powershell

   Invoke-WebRequest https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.ps1 -OutFile install-cli.ps1 -UseBasicParsing
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\install-cli.ps1

Use ``-Version vX.Y.Z``, ``-Prefix C:\path\to\prefix``, or ``-Archive
C:\path\to\snt-vX.Y.Z-bundle.zip`` for the corresponding options. Separate
Windows archives from older releases are also accepted. The PowerShell
installer can also read the ``.tar.gz`` bundle when Windows ``tar.exe`` is
available.
Open a new terminal after installation to use ``snt`` by name.

To remove all releases installed by the PowerShell script, run:

.. code-block:: powershell

   powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\install-cli.ps1 -Uninstall

Add ``-Version vX.Y.Z`` to remove only one release, and pass the original
``-Prefix`` if you used a custom location. The installer removes its managed
command shim and the user ``PATH`` entry it added when no installed command
remains. Open a new terminal to see the updated ``PATH``.

Updating the installed CLI
~~~~~~~~~~~~~~~~~~~~~~~~~~

Once you have installed a release that includes the updater, use the same
commands on Linux, macOS, and Windows:

.. code-block:: console

   snt update --check
   snt update

``--check`` reports the installed and latest stable versions without changing
files. ``snt update`` downloads the selected release's installer and installs
into the existing prefix, including custom prefixes. The installer activates
the new version after checking it can run; older release directories remain.
You do not need to copy installer commands again when the installer's download
or extraction steps change.

Self-updating supports installations made with the shell or PowerShell CLI
installer. For Homebrew, Conda, other package managers, or source builds, use
the original installation method to update; ``snt update --check`` still works.
Older releases without ``snt update`` need one installation using the installer
above to gain this command.

The bundle contains platform-specific command-line applications, not the C++ development
libraries or Python bindings. The ``snt hub`` command additionally requires
Git and Python 3 to fetch and run project adapters.
The bundled executables include the ``snt view`` desktop viewer. It requires a
working graphical desktop and OpenGL support on the target machine.


Python
------

The Python bindings are available as a regular Python package on PyPI:

.. code-block:: console

   pip install scinumtools3

SciNumTools is also available through conda-forge:

.. code-block:: console

   conda install conda-forge::scinumtools3

After installation, the Python interface can be imported directly:

.. code-block:: python

   from scinumtools3.puq import Quantity
   from scinumtools3.dip import DIP


Rust
----

The safe Rust API is published as the ``scinumtools3`` crate on crates.io:

.. code-block:: console

   cargo add scinumtools3

For compile-time DIPL evaluation in a Cargo build script, add the dedicated
build dependency:

.. code-block:: console

   cargo add --build scinumtools3-build

The ``scinumtools3-sys`` crate contains the raw C ABI declarations used by the
safe crate and is normally an implementation detail; depend on it directly
only when raw C ABI access is required.

The Rust crates build the bundled native C++ library automatically, so a
separate SciNumTools installation is not required. Cargo still needs a C++17
compiler, CMake, and HDF5 development libraries. To reuse an existing native
installation, set ``SNT3_PREFIX`` to its prefix; in a source checkout,
``SNT3_BUILD_DIR`` can point to a CMake build directory. See the
:doc:`Rust binding <integrations/rust>` for linking and platform details.


C++
---

For C++ projects, SciNumTools can be installed using several package
managers, including vcpkg and Conan.


vcpkg
~~~~~

SciNumTools is available as a vcpkg package:

.. code-block:: console

   git clone https://github.com/microsoft/vcpkg.git
   cd vcpkg

   ./bootstrap-vcpkg.sh

   ./vcpkg install scinumtools3

On Windows, use ``bootstrap-vcpkg.bat`` instead of
``bootstrap-vcpkg.sh``.


Conan
~~~~~

SciNumTools can also be created as a local Conan package directly from the
source repository:

.. code-block:: console

   git clone --recurse-submodules https://github.com/scinumtools/snt3.git
   cd snt3

   conan create .

The Conan package installs the C++ libraries and the ``snt`` executable with
server, viewer, and report support enabled by default. The viewer requires the
platform's OpenGL and window-system development libraries. Conan options
``with_server=False``, ``with_viewer=False``, and ``with_reports=False`` disable
the corresponding feature and its bundled dependency. For example, create a
package without the three features using:

.. code-block:: console

   conan create . -o 'scinumtools3/*:with_server=False' -o 'scinumtools3/*:with_viewer=False' -o 'scinumtools3/*:with_reports=False'

To put ``snt`` on ``PATH`` in a consuming project, add the versioned
``scinumtools3`` package created above under ``[tool_requires]`` in its
``conanfile.txt`` and generate ``VirtualBuildEnv``. A regular library
requirement still provides the executable in the package's ``bin`` directory,
but does not add that directory to the runtime environment.


macOS / Homebrew
~~~~~~~~~~~~~~~~

On macOS, SciNumTools can be installed using the project Homebrew tap:

.. code-block:: console

   brew tap scinumtools/tap
   brew install scinumtools3


Building from Source
--------------------

SciNumTools is built using CMake and requires a C++17-compatible compiler.
Building from source provides full access to the C++ library, command-line
applications, tests, and other components of the project.
For a summary of required and included build dependencies, see
:doc:`dependencies`.

With DIP enabled (the default), install HDF5 development headers and the
HDF5 C library before configuring. The HDF5 C++ library is not required.
If HDF5 is installed outside the standard search paths, pass its installation
prefix as ``-DHDF5_ROOT=/path/to/hdf5`` when running CMake. The commands below
also require the Ninja build tool.

Clone the repository with its submodules and configure the build. The
``briefpp`` submodule provides the header-only renderer for DIP reports.
Alternatively, set ``SNT_BRIEFPP_INCLUDE_DIR`` to a directory containing
``briefpp/report.hpp``. The ``cpp-httplib`` submodule provides the optional REST
server. Alternatively, install cpp-httplib 0.46.0 or newer and set
``SNT_HTTPLIB_INCLUDE_DIR`` to its header directory. Builds with
``-DENABLE_SNT_SERVER=OFF`` do not need cpp-httplib.
Builds with ``-DENABLE_SNT_REPORT=OFF`` omit report generation and do not need
Brief++. The report option defaults to on when DIP is enabled.

.. code-block:: console

   git clone --recurse-submodules https://github.com/scinumtools/snt3.git
   cd snt3

   cmake -G Ninja -B build
   cmake --build build

The test suite can then be executed using CTest:

.. code-block:: console

   ctest --test-dir build

Finally, install the compiled library and associated components:

.. code-block:: console

   cmake --install build

Package-managed build dependencies
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Bundled JSON, GLFW, and ImGui remain the default. Package maintainers can
select installed CMake packages instead:

.. code-block:: console

   cmake -S . -B build -DSNT_USE_SYSTEM_NLOHMANN_JSON=ON \
     -DSNT_USE_SYSTEM_VIEWER_DEPENDENCIES=ON

The JSON option requires ``nlohmann_json::nlohmann_json``. The viewer option
applies when ``ENABLE_SNT_VIEW`` is enabled and requires ``glfw`` and
``imgui::imgui`` targets, with ImGui's GLFW and OpenGL3 backends included.
For vcpkg, these correspond to ``nlohmann-json``, ``glfw3``, and
``imgui[glfw-binding,opengl3-binding]``. Use the package manager's CMake
toolchain or ``CMAKE_PREFIX_PATH`` to locate the packages. These options do not
add dependencies to the default build.

Native CLI builds generate and install Bash and Zsh completions. Set
``SNT_GENERATE_COMPLETIONS=OFF`` to omit them. Cross-builds default to omitting
completions unless ``SNT_HOST_EXECUTABLE`` names an existing host ``snt`` or
``CMAKE_CROSSCOMPILING_EMULATOR`` supplies a runner for the target executable.
Explicitly enabling generation without either stops configuration with an
error. A host executable should match the version being built so that its
completion metadata matches the installed CLI.


Using the Setup Script
~~~~~~~~~~~~~~~~~~~~~~

The repository also provides a convenience setup script for building,
testing, and installing SciNumTools:

.. code-block:: console

   sudo ./setup.sh -b -t -i

Here ``-b`` builds the project, ``-t`` runs the tests, and ``-i`` installs
the resulting components.


.. _cmake-consumer:

Using SciNumTools from CMake
----------------------------

Once installed, SciNumTools can be discovered from another CMake project
using ``find_package``:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.22)
   project(snt_example LANGUAGES C CXX)

   find_package(snt CONFIG REQUIRED)
   add_executable(application main.cpp)
   target_compile_features(application PRIVATE cxx_std_17)

Individual SciNumTools modules can then be linked to an executable:

.. code-block:: cmake

   add_executable(${EXEC_NAME} ${SOURCE_FILES})

   target_link_libraries(
       ${EXEC_NAME}
       PRIVATE
       snt-exs
       snt-puq
       snt-dip
   )

Configure with the installed package prefix, build, and run:

.. code-block:: console

   cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/snt
   cmake --build build
   ./build/application

Replace ``/path/to/snt`` with the installation prefix, or omit the option when
CMake already finds SNT. ``C`` is enabled in the project declaration so that
CMake can discover HDF5 for packages built with DIP support.

The ``snt-dip`` target has no HDF5 dependency. Add ``snt-dip-hdf5`` when the
application loads or saves DIPH5 snapshots, compares snapshot files, or uses
adapter snapshots.

This modular approach allows an application to link only the SciNumTools
components it requires.


Choosing an Installation Method
-------------------------------

The recommended installation method depends on the intended use:

* **Python application:** install ``scinumtools3`` from PyPI or Conda.
* **Rust application:** add ``scinumtools3`` with Cargo; use
  ``scinumtools3-build`` for compile-time DIPL evaluation.
* **Command-line application:** download the precompiled ``snt`` executable
  from GitHub Releases.
* **C++ application:** use vcpkg, Conan, Homebrew, or a system installation.
* **SciNumTools development:** build directly from source.
* **Reproducible development environment:** use the :doc:`Docker integration
  <integrations/docker>`.

After installation, continue with :doc:`quickstart` to start using
SciNumTools.
