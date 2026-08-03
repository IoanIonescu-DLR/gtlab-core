# Native Stack Clean Rebuild Design

**Date:** 2026-08-03

## Objective

Reconfigure, compile, validate, and install every currently maintained C++ project in the GTlab workspace from fresh Ninja build directories. The rebuild must respect package dependencies and leave all source repositories unchanged apart from this design document.

## Scope

The rebuild covers these source and build directory pairs:

| Project | Source | Build | Install prefix |
| --- | --- | --- | --- |
| HDF5 | `Src/hdf5` | `Build/qt6-msvc/hdf5` | `Deps/hdf5-1.12.1` |
| GenH5 | `Src/genh5` | `Build/qt6-msvc/genh5` | `Bin` |
| GTlab Core | `Src/gtlab-core` | `Build/qt6-msvc/gtlab-core` | `Bin` |
| IntelliGraph | `Src/intelligraph-module` | `Build/qt6-msvc/intelligraph-module` | `Bin` |
| Python Module | `Src/python-module` | `Build/qt6-msvc/python-module` | `Bin` |
| Python Node Module | `Src/python-node-module` | `Build/qt6-msvc/python-node-module` | `Bin` |
| ExecUnits | `Src/execunits` | `Build/qt6-msvc/execunits` | `Bin` |

The temporary `Build/qt6-msvc/execunits-wrapperex-clean` directory is not a maintained project build and is excluded. The shared `Bin` and `Deps` installation prefixes will not be erased; fresh builds will install over their existing project artifacts.

## Dependency Order

The strict sequential order is:

1. HDF5
2. GenH5, using the installed HDF5 package
3. GTlab Core, with its current HDF5 integration disabled
4. IntelliGraph, using the installed GTlab Core package
5. Python Module, using the installed GTlab Core package and the selected Python interpreter
6. Python Node Module, using the installed IntelliGraph and Python Module packages
7. ExecUnits, using the installed IntelliGraph and Python Module packages

IntelliGraph and Python Module are logically independent after GTlab Core. Python Node Module and ExecUnits are logically independent after both prerequisites. They will nevertheless be processed sequentially because they share the `Bin` installation prefix.

## Toolchain and Configuration

Every project uses:

- Ninja
- `CMAKE_BUILD_TYPE=Release`
- Qt 6.8.3 from `C:/Qt/6.8.3/msvc2022_64`
- Python 3.10 from the `GTlab_py310` Conda environment
- `CMAKE_PREFIX_PATH` containing `Bin`, Qt, and `GTlab_py310`

The fresh configurations reproduce the current intentional project options:

- HDF5: static libraries, tests/tools/examples/language bindings disabled, utilities enabled
- GenH5: unit tests disabled
- GTlab Core: HDF5 integration disabled, unit tests enabled, and test modules disabled
- IntelliGraph: unit tests disabled
- Python Module: `BUILD_TESTING=ON`, unit tests disabled
- Python Node Module: unit tests disabled
- ExecUnits: unit tests enabled

Explicit package directory hints will be supplied where the current configurations require them, including HDF5, Qt, GTlab, GenH5, GTlabIntelliGraph, and GTlabPython. GenH5 remains a separately rebuilt workspace dependency, although the current GTlab Core configuration does not consume it while `BUILD_WITH_HDF5=OFF`.

## Execution Procedure

Before deleting anything, the procedure will verify that all seven source repositories are clean, record their current commits, preserve the relevant CMake cache settings, and confirm that GTlab and build-tool processes are stopped.

Only the seven exact build directories listed in the scope will then be removed. Each project will be configured into a newly created build directory. It will be built, validated, and installed before configuring the next dependent project.

The procedure is fail-fast:

- A configure or build failure stops the sequence.
- A project with enabled tests is not installed unless its required tests pass.
- A failed project is left in place for diagnosis.
- No downstream project is configured against an unverified upstream installation.

## Validation

Validation is proportional to each configured project:

- HDF5, GenH5, IntelliGraph, and Python Node Module: successful clean configure, build, and install because their unit-test options are disabled.
- GTlab Core: run its complete configured `GTlabUnitTest` suite before installation.
- Python Module: validate its configured build targets and installation; unit tests remain intentionally disabled.
- ExecUnits: run the complete configured `GteuExecUnitsUnitTests` suite before installation.

Test processes will receive the installed GTlab and Qt runtime paths. After all installations, final smoke checks will verify the expected CMake package files, libraries, executables, and GTlab module artifacts in the installation prefixes. The GTlab embedded Python configuration must still point at `GTlab_py310`, whose editable Python packages remain outside this native rebuild.

## Success Criteria

The rebuild is complete when:

1. All seven projects configure and compile from fresh build directories.
2. All required enabled test suites pass.
3. Every project installs successfully to its designated prefix.
4. Downstream projects resolve the freshly installed upstream packages.
5. Final installed-artifact checks pass.
6. Source repository status is clean, except for this committed design document in GTlab Core.
