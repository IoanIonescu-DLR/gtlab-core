# Native Stack Clean Rebuild Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Reconfigure, compile, validate, and install all seven maintained GTlab C++ projects from fresh Ninja build directories in dependency-safe order.

**Architecture:** Treat every installed package as the input boundary for the next project. Clean and rebuild only the seven named build trees, process them serially because six projects share the `Bin` prefix, and stop immediately on a failed configure, build, test, install, or artifact check.

**Tech Stack:** PowerShell, CMake 3.31.6, Ninja 1.12.1, MSVC 2022 x64, Qt 6.8.3, Python 3.10.20 from `GTlab_py310`.

## Global Constraints

- Source root: `C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Src`.
- Build root: `C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc`.
- Shared install prefix: `C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Bin`.
- HDF5 install prefix: `C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Deps/hdf5-1.12.1`.
- Generator and configuration: Ninja and `CMAKE_BUILD_TYPE=Release`.
- Qt root: `C:/Qt/6.8.3/msvc2022_64`.
- Python interpreter: `C:/Users/ione_ia/AppData/Local/miniforge3/envs/GTlab_py310/python.exe`.
- Visual Studio environment: `C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Auxiliary/Build/vcvars64.bat`.
- Rebuild order: HDF5, GenH5, GTlab Core, IntelliGraph, Python Module, Python Node Module, ExecUnits.
- Run all builds, installs, unit tests, and GTlab processes serially.
- Never erase `Bin`, `Deps`, any source repository, or `Build/qt6-msvc/execunits-wrapperex-clean`.
- Do not install a project after a failed required test.
- No source commits are expected during execution; build outputs live outside the repositories.

---

### Task 1: Preflight and preserve configuration evidence

**Files:**
- Read: all seven source repositories
- Copy: seven existing `CMakeCache.txt` files to `C:/Users/ione_ia/AppData/Local/Temp/gtlab-native-stack-rebuild-20260803/cache`

**Interfaces:**
- Consumes: the currently configured native stack and its clean Git repositories
- Produces: verified toolchain state, recorded commits, and cache snapshots used to audit the fresh configuration

- [ ] **Step 1: Initialize exact workspace variables**

Run in one PowerShell session:

```powershell
$workspace = 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core'
$sourceRoot = "$workspace/Src"
$buildRoot = "$workspace/Build/qt6-msvc"
$installRoot = "$workspace/Bin"
$hdf5Prefix = "$workspace/Deps/hdf5-1.12.1"
$qtRoot = 'C:/Qt/6.8.3/msvc2022_64'
$pythonRoot = 'C:/Users/ione_ia/AppData/Local/miniforge3/envs/GTlab_py310'
$pythonExe = "$pythonRoot/python.exe"
$vcvars = 'C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Auxiliary/Build/vcvars64.bat'
$snapshotRoot = 'C:/Users/ione_ia/AppData/Local/Temp/gtlab-native-stack-rebuild-20260803/cache'
$commonPrefix = "$installRoot;$qtRoot;$pythonRoot"
$rebuildStarted = Get-Date

function Invoke-VsCommand {
    param([Parameter(Mandatory = $true)][string]$Command)
    $wrapped = "call `"$vcvars`" && $Command"
    & cmd.exe /d /s /c $wrapped
    if ($LASTEXITCODE -ne 0) {
        throw "MSVC command failed with exit code $LASTEXITCODE`: $Command"
    }
}
```

Expected: all variables resolve to the paths listed under Global Constraints.

- [ ] **Step 2: Verify every source repository is clean and record its commit**

```powershell
$repos = @(
    'hdf5',
    'genh5',
    'gtlab-core',
    'intelligraph-module',
    'python-module',
    'python-node-module',
    'execunits'
)

foreach ($repo in $repos) {
    $repoPath = Join-Path $sourceRoot $repo
    $dirty = @(git -C $repoPath status --porcelain=v1)
    if ($LASTEXITCODE -ne 0) { throw "git status failed for $repo" }
    if ($dirty.Count -ne 0) { throw "$repo has uncommitted changes: $($dirty -join '; ')" }
    $branch = git -C $repoPath branch --show-current
    $commit = git -C $repoPath rev-parse HEAD
    Write-Output ("{0}: branch={1} commit={2}" -f $repo, $(if ($branch) { $branch } else { '(detached)' }), $commit)
}
```

Expected: seven clean repositories; HDF5 may legitimately report `(detached)`.

- [ ] **Step 3: Verify no process can lock build or installed files**

```powershell
$blocking = @(Get-Process -Name GTlab,GTlabConsole,cmake,ninja,cl,link,MSBuild -ErrorAction SilentlyContinue)
if ($blocking.Count -ne 0) {
    $blocking | Select-Object Id,ProcessName
    throw 'Stop the listed GTlab/build processes before continuing.'
}
```

Expected: no listed process.

- [ ] **Step 4: Verify the compiler, CMake, Ninja, Qt, and Python inputs**

```powershell
Invoke-VsCommand 'where cl && cmake --version && ninja --version'
& $pythonExe --version
if ($LASTEXITCODE -ne 0) { throw 'GTlab_py310 Python is not runnable.' }

$requiredInputs = @(
    "$qtRoot/lib/cmake/Qt6/Qt6Config.cmake",
    "$qtRoot/plugins/platforms/qwindows.dll",
    $pythonExe,
    $vcvars
)
$missingInputs = @($requiredInputs | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missingInputs.Count -ne 0) { throw "Missing toolchain inputs: $($missingInputs -join ', ')" }
```

Expected: MSVC 2022 x64, CMake 3.31.6, Ninja 1.12.1, Python 3.10.20, and no missing path.

- [ ] **Step 5: Copy the old cache files before deleting the build trees**

```powershell
New-Item -ItemType Directory -Path $snapshotRoot -Force | Out-Null
foreach ($repo in $repos) {
    $cache = Join-Path (Join-Path $buildRoot $repo) 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cache)) { throw "Missing cache for $repo`: $cache" }
    Copy-Item -LiteralPath $cache -Destination (Join-Path $snapshotRoot "$repo-CMakeCache.txt") -Force
}
Get-ChildItem -LiteralPath $snapshotRoot -Filter '*-CMakeCache.txt' | Select-Object Name,Length,LastWriteTime
```

Expected: exactly seven non-empty cache snapshots.

### Task 2: Remove only the approved build directories

**Files:**
- Delete: the seven exact build directories under `Build/qt6-msvc`
- Preserve: source repositories, install prefixes, cache snapshots, and `execunits-wrapperex-clean`

**Interfaces:**
- Consumes: clean-process preflight and cache snapshots from Task 1
- Produces: absent approved build paths ready for fresh CMake generation

- [ ] **Step 1: Resolve and validate every destructive target**

```powershell
$approvedBuildNames = @(
    'hdf5',
    'genh5',
    'gtlab-core',
    'intelligraph-module',
    'python-module',
    'python-node-module',
    'execunits'
)
$resolvedBuildRoot = [System.IO.Path]::GetFullPath($buildRoot).TrimEnd('\', '/')

foreach ($name in $approvedBuildNames) {
    $target = [System.IO.Path]::GetFullPath((Join-Path $resolvedBuildRoot $name))
    $parent = [System.IO.Path]::GetDirectoryName($target).TrimEnd('\', '/')
    if ($parent -ne $resolvedBuildRoot -or [System.IO.Path]::GetFileName($target) -ne $name) {
        throw "Refusing unexpected build target: $target"
    }
    Write-Output "Approved build target: $target"
}
```

Expected: seven targets, all direct children of `Build/qt6-msvc`.

- [ ] **Step 2: Delete the seven exact targets**

```powershell
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/hdf5' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/genh5' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/gtlab-core' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/intelligraph-module' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/python-module' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/python-node-module' -Recurse -Force
Remove-Item -LiteralPath 'C:/Users/ione_ia/Workspace/GTlab/GTlab-Core/Build/qt6-msvc/execunits' -Recurse -Force
```

Expected: all seven targets are absent. `Build/qt6-msvc/execunits-wrapperex-clean`, `Bin`, and `Deps` still exist.

### Task 3: Clean-build and install HDF5

**Files:**
- Create: `Build/qt6-msvc/hdf5`
- Install: `Deps/hdf5-1.12.1`

**Interfaces:**
- Consumes: MSVC/Ninja and the HDF5 source tree
- Produces: static HDF5 package consumed by GenH5

- [ ] **Step 1: Configure HDF5 with the preserved static/minimal feature set**

```powershell
$hdf5Configure = "cmake -S `"$sourceRoot/hdf5`" -B `"$buildRoot/hdf5`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$hdf5Prefix`" -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DHDF5_ALLOW_EXTERNAL_SUPPORT=NO -DHDF5_BUILD_CPP_LIB=OFF -DHDF5_BUILD_DOC=OFF -DHDF5_BUILD_EXAMPLES=OFF -DHDF5_BUILD_FORTRAN=OFF -DHDF5_BUILD_GENERATORS=OFF -DHDF5_BUILD_HL_LIB=OFF -DHDF5_BUILD_JAVA=OFF -DHDF5_BUILD_TOOLS=OFF -DHDF5_BUILD_UTILS=ON -DHDF5_ENABLE_ALL_WARNINGS=ON -DHDF5_ENABLE_ANALYZER_TOOLS=OFF -DHDF5_ENABLE_ASSERTS=OFF -DHDF5_ENABLE_CODESTACK=OFF -DHDF5_ENABLE_COVERAGE=OFF -DHDF5_ENABLE_DEBUG_APIS=OFF -DHDF5_ENABLE_DEPRECATED_SYMBOLS=ON -DHDF5_ENABLE_EMBEDDED_LIBINFO=ON -DHDF5_ENABLE_FORMATTERS=OFF -DHDF5_ENABLE_HDFS=OFF -DHDF5_ENABLE_HSIZET=ON -DHDF5_ENABLE_MAP_API=OFF -DHDF5_ENABLE_MIRROR_VFD=OFF -DHDF5_ENABLE_OPTIMIZATION=OFF -DHDF5_ENABLE_PARALLEL=OFF -DHDF5_ENABLE_PLUGIN_SUPPORT=OFF -DHDF5_ENABLE_PREADWRITE=ON -DHDF5_ENABLE_PROFILING=OFF -DHDF5_ENABLE_ROS3_VFD=OFF -DHDF5_ENABLE_SANITIZERS=OFF -DHDF5_ENABLE_SYMBOLS=OFF -DHDF5_ENABLE_SZIP_SUPPORT=OFF -DHDF5_ENABLE_THREADSAFE=OFF -DHDF5_ENABLE_TRACE=OFF -DHDF5_ENABLE_USING_MEMCHECKER=OFF -DHDF5_ENABLE_Z_LIB_SUPPORT=OFF -DHDF5_IGNORE_DISABLED_FILE_LOCKS=ON -DHDF5_USE_FILE_LOCKING=ON -DHDF5_WANT_DATA_ACCURACY=ON -DHDF5_WANT_DCONV_EXCEPTION=ON"
Invoke-VsCommand $hdf5Configure
```

Expected: Ninja files are generated and CMake reports the install prefix `Deps/hdf5-1.12.1`.

- [ ] **Step 2: Compile HDF5**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/hdf5`" --parallel"
```

Expected: build exit code 0. Tests are intentionally disabled.

- [ ] **Step 3: Install and verify HDF5**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/hdf5`""
$required = @(
    "$hdf5Prefix/lib/libhdf5.lib",
    "$hdf5Prefix/share/cmake/hdf5/hdf5-config.cmake"
)
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "HDF5 install incomplete: $($missing -join ', ')" }
```

Expected: static library and CMake package config exist.

### Task 4: Clean-build and install GenH5

**Files:**
- Create: `Build/qt6-msvc/genh5`
- Install: GenH5 artifacts under `Bin`

**Interfaces:**
- Consumes: installed static HDF5 package
- Produces: installed GenH5 DLL, import library, and CMake package

- [ ] **Step 1: Configure GenH5 against the fresh HDF5 installation**

```powershell
$genh5Configure = "cmake -S `"$sourceRoot/genh5`" -B `"$buildRoot/genh5`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -Dhdf5_DIR=`"$hdf5Prefix/share/cmake/hdf5`" -DGENH5_HDF5_STATIC=ON -DBUILD_UNITTESTS=OFF -DBUILD_WITH_COVERAGE=OFF"
Invoke-VsCommand $genh5Configure
```

Expected: CMake resolves HDF5 from `Deps/hdf5-1.12.1` and generates Ninja files.

- [ ] **Step 2: Compile GenH5**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/genh5`" --parallel"
```

Expected: build exit code 0. Unit tests are intentionally disabled.

- [ ] **Step 3: Install and verify GenH5**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/genh5`""
$required = @(
    "$installRoot/bin/genhfive4.dll",
    "$installRoot/lib/genhfive4.lib",
    "$installRoot/lib/cmake/GenH5/GenH5Config.cmake"
)
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "GenH5 install incomplete: $($missing -join ', ')" }
```

Expected: all three GenH5 artifacts exist.

### Task 5: Clean-build, test, and install GTlab Core

**Files:**
- Create: `Build/qt6-msvc/gtlab-core`
- Install: GTlab Core, Logging, applications, and CMake packages under `Bin`

**Interfaces:**
- Consumes: Qt 6.8.3, bundled GTlabLogging source fetched by CPM, and Python 3.10
- Produces: installed GTlab runtime and development package used by every module

- [ ] **Step 1: Configure GTlab Core with the current feature contract**

```powershell
$coreConfigure = "cmake -S `"$sourceRoot/gtlab-core`" -B `"$buildRoot/gtlab-core`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -DPython3_EXECUTABLE=`"$pythonExe`" -DBUILD_WITH_HDF5=OFF -DBUILD_UNITTESTS=ON -DBUILD_TESTMODULES=OFF -DBUILD_WITH_COVERAGE=OFF -DGTLAB_USE_BUNDLED_LOGGING=ON -DGTLAB_USE_BUNDLED_GENH5=ON"
Invoke-VsCommand $coreConfigure
```

Expected: Qt 6.8.3 is found, bundled GTlabLogging is prepared, and GTlab unit-test targets are generated. If CPM network access fails, stop and retry the same configuration with network approval; do not silently change dependency mode.

- [ ] **Step 2: Compile GTlab Core and its unit-test runner**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/gtlab-core`" --parallel"
```

Expected: `Build/qt6-msvc/gtlab-core/GTlabUnitTest.exe` exists.

- [ ] **Step 3: Run all 735 configured GTlab Core tests**

```powershell
$savedPath = $env:PATH
$savedPlatform = $env:QT_QPA_PLATFORM
$savedPluginPath = $env:QT_QPA_PLATFORM_PLUGIN_PATH
try {
    $env:PATH = "$buildRoot/gtlab-core;$installRoot/bin;$qtRoot/bin;$pythonRoot;$savedPath"
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = "$qtRoot/plugins/platforms"
    Push-Location "$buildRoot/gtlab-core"
    & './GTlabUnitTest.exe' --gtest_brief=1
    if ($LASTEXITCODE -ne 0) { throw "GTlabUnitTest failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
    $env:PATH = $savedPath
    $env:QT_QPA_PLATFORM = $savedPlatform
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $savedPluginPath
}
```

Expected: 735 tests pass and the runner exits 0.

- [ ] **Step 4: Install and verify GTlab Core**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/gtlab-core`""
$required = @(
    "$installRoot/bin/GTlab.exe",
    "$installRoot/bin/GTlabConsole.exe",
    "$installRoot/bin/GTlabCore.dll",
    "$installRoot/bin/GTlabLogging.dll",
    "$installRoot/lib/cmake/GTlab/GTlabConfig.cmake",
    "$installRoot/lib/cmake/GTlabLogging/GTlabLoggingConfig.cmake"
)
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "GTlab Core install incomplete: $($missing -join ', ')" }
```

Expected: applications, runtime DLLs, and CMake packages exist.

### Task 6: Clean-build and install IntelliGraph

**Files:**
- Create: `Build/qt6-msvc/intelligraph-module`
- Install: IntelliGraph module and CMake package under `Bin`

**Interfaces:**
- Consumes: installed GTlab Core and Logging packages
- Produces: installed IntelliGraph package consumed by Python Node Module and ExecUnits

- [ ] **Step 1: Configure IntelliGraph against installed GTlab Core**

```powershell
$intelliConfigure = "cmake -S `"$sourceRoot/intelligraph-module`" -B `"$buildRoot/intelligraph-module`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -DGTlab_DIR=`"$installRoot/lib/cmake/GTlab`" -DGenH5_DIR=`"$installRoot/lib/cmake/GenH5`" -DBUILD_UNITTESTS=OFF -DINTELLIGRAPH_DEBUG_NODE_GRAPHICS=OFF -DINTELLIGRAPH_DEBUG_CONNECTION_GRAPHICS=OFF -DINTELLIGRAPH_DEBUG_NODE_EXECUTION=OFF -DINTELLIGRAPH_DEBUG_NODE_PROPERTIES=OFF -DINTELLIGRAPH_ENABLE_EXPERIMENTAL_NODES=OFF"
Invoke-VsCommand $intelliConfigure
```

Expected: CMake resolves the freshly installed GTlab package and generates Ninja files.

- [ ] **Step 2: Compile IntelliGraph**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/intelligraph-module`" --parallel"
```

Expected: build exit code 0. Unit tests are intentionally disabled.

- [ ] **Step 3: Install and verify IntelliGraph**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/intelligraph-module`""
$required = @(
    "$installRoot/bin/modules/GTlabIntelliGraph.dll",
    "$installRoot/lib/GTlabIntelliGraph.lib",
    "$installRoot/lib/cmake/GTlabIntelliGraph/GTlabIntelliGraphConfig.cmake"
)
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "IntelliGraph install incomplete: $($missing -join ', ')" }
```

Expected: module DLL, import library, and CMake package exist.

### Task 7: Clean-build and install the Python Module

**Files:**
- Create: `Build/qt6-msvc/python-module`
- Install: PythonQt and GTlab Python module artifacts under `Bin`

**Interfaces:**
- Consumes: installed GTlab Core, Qt 6.8.3, and Python 3.10 development files
- Produces: installed GTlabPython package consumed by Python Node Module and ExecUnits

- [ ] **Step 1: Configure the Python Module with bundled PythonQt**

```powershell
$pythonConfigure = "cmake -S `"$sourceRoot/python-module`" -B `"$buildRoot/python-module`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -DGTlab_DIR=`"$installRoot/lib/cmake/GTlab`" -DGenH5_DIR=`"$installRoot/lib/cmake/GenH5`" -DPython3_EXECUTABLE=`"$pythonExe`" -DBUILD_BUNDLED_PYTHONQT=ON -DBUILD_TESTING=ON -DBUILD_UNITTESTS=OFF -DBUILD_WITH_COVERAGE=OFF -DPythonQt_BUILD_TESTING=OFF -DPythonQt_DEBUG=OFF -DPythonQt_Wrap_QtAll=OFF"
Invoke-VsCommand $pythonConfigure
```

Expected: CMake finds Python 3.10 development files, GTlab Core, Qt 6.8.3, and generates bundled PythonQt targets.

- [ ] **Step 2: Compile the Python Module**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/python-module`" --parallel"
```

Expected: build exit code 0. Project unit tests remain intentionally disabled.

- [ ] **Step 3: Install and verify the Python Module**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/python-module`""
$required = @(
    "$installRoot/bin/PythonQt-Qt6-Python3.10.dll",
    "$installRoot/bin/modules/GTlabPython310.dll",
    "$installRoot/bin/modules/GTlabPythonSetup.dll",
    "$installRoot/lib/cmake/PythonQt/PythonQtConfig.cmake",
    "$installRoot/lib/cmake/GTlabPython/GTlabPythonConfig.cmake"
)
$missing = @($required | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "Python Module install incomplete: $($missing -join ', ')" }
```

Expected: PythonQt, GTlabPython, and setup-module artifacts exist.

### Task 8: Clean-build and install the Python Node Module

**Files:**
- Create: `Build/qt6-msvc/python-node-module`
- Install: Python Node module under `Bin`

**Interfaces:**
- Consumes: installed GTlab Core, IntelliGraph, GTlabPython, Qt, and Python 3.10
- Produces: installed `PythonNode.dll`

- [ ] **Step 1: Configure the Python Node Module against fresh installed packages**

```powershell
$pythonNodeConfigure = "cmake -S `"$sourceRoot/python-node-module`" -B `"$buildRoot/python-node-module`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -DGTlab_DIR=`"$installRoot/lib/cmake/GTlab`" -DGenH5_DIR=`"$installRoot/lib/cmake/GenH5`" -DGTlabIntelliGraph_DIR=`"$installRoot/lib/cmake/GTlabIntelliGraph`" -DGTlabPython_DIR=`"$installRoot/lib/cmake/GTlabPython`" -DPython3_EXECUTABLE=`"$pythonExe`" -DBUILD_UNITTESTS=OFF -DBUILD_WITH_COVERAGE=OFF"
Invoke-VsCommand $pythonNodeConfigure
```

Expected: CMake resolves all three freshly installed GTlab packages.

- [ ] **Step 2: Compile the Python Node Module**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/python-node-module`" --parallel"
```

Expected: build exit code 0. Unit tests are intentionally disabled.

- [ ] **Step 3: Install and verify the Python Node Module**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/python-node-module`""
if (-not (Test-Path -LiteralPath "$installRoot/bin/modules/PythonNode.dll")) {
    throw 'Python Node Module installation is missing PythonNode.dll.'
}
```

Expected: `Bin/bin/modules/PythonNode.dll` exists.

### Task 9: Clean-build, test, and install ExecUnits

**Files:**
- Create: `Build/qt6-msvc/execunits`
- Install: ExecUnits module under `Bin`

**Interfaces:**
- Consumes: installed GTlab Core, IntelliGraph, GTlabPython, Qt, and Python 3.10
- Produces: tested and installed `GteuExecUnits.dll`

- [ ] **Step 1: Configure ExecUnits and its unit tests against fresh packages**

```powershell
$execUnitsConfigure = "cmake -S `"$sourceRoot/execunits`" -B `"$buildRoot/execunits`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=`"$installRoot`" -DCMAKE_PREFIX_PATH=`"$commonPrefix`" -DQt6_DIR=`"$qtRoot/lib/cmake/Qt6`" -DGTlab_DIR=`"$installRoot/lib/cmake/GTlab`" -DGenH5_DIR=`"$installRoot/lib/cmake/GenH5`" -DGTlabIntelliGraph_DIR=`"$installRoot/lib/cmake/GTlabIntelliGraph`" -DGTlabPython_DIR=`"$installRoot/lib/cmake/GTlabPython`" -DPython3_EXECUTABLE=`"$pythonExe`" -DBUILD_UNITTESTS=ON"
Invoke-VsCommand $execUnitsConfigure
```

Expected: CMake resolves installed IntelliGraph and GTlabPython and generates the ExecUnits unit-test target.

- [ ] **Step 2: Compile ExecUnits and its unit-test runner**

```powershell
Invoke-VsCommand "cmake --build `"$buildRoot/execunits`" --parallel"
```

Expected: `Build/qt6-msvc/execunits/GteuExecUnitsUnitTests.exe` exists.

- [ ] **Step 3: Run all 10 discovered ExecUnits tests**

```powershell
$savedPath = $env:PATH
$savedPlatform = $env:QT_QPA_PLATFORM
$savedPluginPath = $env:QT_QPA_PLATFORM_PLUGIN_PATH
$savedPythonHomeExists = Test-Path Env:PYTHONHOME
$savedPythonHome = $env:PYTHONHOME
try {
    $env:PATH = "$buildRoot/execunits;$installRoot/bin;$installRoot/bin/modules;$qtRoot/bin;$pythonRoot;$savedPath"
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = "$qtRoot/plugins/platforms"
    $env:PYTHONHOME = $pythonRoot
    ctest --test-dir "$buildRoot/execunits" -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "ExecUnits CTest failed with exit code $LASTEXITCODE" }
} finally {
    $env:PATH = $savedPath
    $env:QT_QPA_PLATFORM = $savedPlatform
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $savedPluginPath
    if ($savedPythonHomeExists) {
        $env:PYTHONHOME = $savedPythonHome
    } else {
        Remove-Item Env:PYTHONHOME -ErrorAction SilentlyContinue
    }
}
```

Expected: 10 of 10 tests pass and CTest exits 0.

- [ ] **Step 4: Install and verify ExecUnits**

```powershell
Invoke-VsCommand "cmake --install `"$buildRoot/execunits`""
if (-not (Test-Path -LiteralPath "$installRoot/bin/modules/GteuExecUnits.dll")) {
    throw 'ExecUnits installation is missing GteuExecUnits.dll.'
}
```

Expected: `Bin/bin/modules/GteuExecUnits.dll` exists.

### Task 10: Verify the complete installed stack and source state

**Files:**
- Read: fresh build trees, installed artifacts, and all seven repositories
- Temporarily copy: GTlab user settings into a unique directory below `C:/Users/ione_ia/AppData/Local/Temp/gtlab-native-stack-rebuild-20260803`

**Interfaces:**
- Consumes: all seven successful installations
- Produces: final evidence that the native stack is fresh, internally resolvable, runnable, and source-clean

- [ ] **Step 1: Verify all build caches and key installed artifacts**

```powershell
$expectedCaches = $repos | ForEach-Object { Join-Path (Join-Path $buildRoot $_) 'CMakeCache.txt' }
$expectedArtifacts = @(
    "$hdf5Prefix/lib/libhdf5.lib",
    "$installRoot/bin/genhfive4.dll",
    "$installRoot/bin/GTlab.exe",
    "$installRoot/bin/GTlabConsole.exe",
    "$installRoot/bin/modules/GTlabIntelliGraph.dll",
    "$installRoot/bin/modules/GTlabPython310.dll",
    "$installRoot/bin/modules/PythonNode.dll",
    "$installRoot/bin/modules/GteuExecUnits.dll"
)
$missing = @(($expectedCaches + $expectedArtifacts) | Where-Object { -not (Test-Path -LiteralPath $_) })
if ($missing.Count -ne 0) { throw "Final stack verification is missing: $($missing -join ', ')" }
Get-Item -LiteralPath $expectedArtifacts | Select-Object FullName,Length,LastWriteTime
```

Expected: seven fresh caches and all eight key installed artifacts exist.

- [ ] **Step 2: Deploy the Qt runtime for the installed GTlab application**

```powershell
& "$qtRoot/bin/windeployqt.exe" --force --release --qmldir "$sourceRoot/gtlab-core/src/resources/qml" --dir "$installRoot/bin" "$installRoot/bin/GTlab.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE" }
```

Expected: `windeployqt` exits 0 and refreshes the required Qt runtime files in `Bin/bin`. `qopensslbackend` and OpenSSL runtime files are optional for OpenSSL-specific behavior; ordinary TLS can use the Windows Schannel backend.

- [ ] **Step 3: Run an isolated installed GTlabConsole startup smoke check**

```powershell
$smokeRoot = 'C:/Users/ione_ia/AppData/Local/Temp/gtlab-native-stack-rebuild-20260803/smoke-' + [guid]::NewGuid().ToString('N')
$smokeRoaming = "$smokeRoot/Roaming"
$smokeLocal = "$smokeRoot/Local"
New-Item -ItemType Directory -Path $smokeRoaming,$smokeLocal -Force | Out-Null
if (Test-Path -LiteralPath 'C:/Users/ione_ia/AppData/Roaming/DLR') {
    Copy-Item -LiteralPath 'C:/Users/ione_ia/AppData/Roaming/DLR' -Destination "$smokeRoaming/DLR" -Recurse -Force
}
if (Test-Path -LiteralPath 'C:/Users/ione_ia/AppData/Local/DLR') {
    Copy-Item -LiteralPath 'C:/Users/ione_ia/AppData/Local/DLR' -Destination "$smokeLocal/DLR" -Recurse -Force
}

$savedAppData = $env:APPDATA
$savedLocalAppData = $env:LOCALAPPDATA
$savedPath = $env:PATH
$savedPlatform = $env:QT_QPA_PLATFORM
$savedPluginPath = $env:QT_QPA_PLATFORM_PLUGIN_PATH
$savedPythonHomeExists = Test-Path Env:PYTHONHOME
$savedPythonHome = $env:PYTHONHOME
try {
    $env:APPDATA = $smokeRoaming
    $env:LOCALAPPDATA = $smokeLocal
    $env:PATH = "$installRoot/bin;$installRoot/bin/modules;$qtRoot/bin;$pythonRoot;$savedPath"
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = "$qtRoot/plugins/platforms"
    $env:PYTHONHOME = $pythonRoot
    & "$installRoot/bin/GTlabConsole.exe" --help
    if ($LASTEXITCODE -ne 0) { throw "Installed GTlabConsole startup failed with exit code $LASTEXITCODE" }
} finally {
    $env:APPDATA = $savedAppData
    $env:LOCALAPPDATA = $savedLocalAppData
    $env:PATH = $savedPath
    $env:QT_QPA_PLATFORM = $savedPlatform
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $savedPluginPath
    if ($savedPythonHomeExists) {
        $env:PYTHONHOME = $savedPythonHome
    } else {
        Remove-Item Env:PYTHONHOME -ErrorAction SilentlyContinue
    }
}
```

Expected: the installed console starts with isolated settings, prints help, and exits 0 without a module-load crash.

- [ ] **Step 4: Confirm all source repositories remain clean**

```powershell
foreach ($repo in $repos) {
    $repoPath = Join-Path $sourceRoot $repo
    $dirty = @(git -C $repoPath status --porcelain=v1)
    if ($LASTEXITCODE -ne 0) { throw "git status failed for $repo" }
    if ($dirty.Count -ne 0) { throw "$repo changed during rebuild: $($dirty -join '; ')" }
    git -C $repoPath status --short --branch
}
git -C "$sourceRoot/gtlab-core" diff --check
if ($LASTEXITCODE -ne 0) { throw 'GTlab Core documentation has whitespace errors.' }
```

Expected: all seven repositories are clean and `git diff --check` exits 0.

- [ ] **Step 5: Report the rebuild result**

Record the seven source commits printed in Task 1, configure/build/install outcomes, GTlab Core `735/735`, ExecUnits `10/10`, installed artifact paths, and isolated GTlabConsole smoke result. If any task stopped early, report the first failing command and leave its fresh build directory intact for diagnosis.
