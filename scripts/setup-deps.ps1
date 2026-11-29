# Builds nampower's third-party dependencies into <repo>/deps:
#   deps/hadesmem-v142-Release-Win32  hadesmem v1.7.0, with asmjit/udis86 rebuilt with /MT
#   deps/boost_1_80_0                 Boost 1.80 headers (boost/) + static filesystem/program_options (stage/lib)
# Each dependency is skipped when its folder already exists; delete the folder to rebuild it.
# Requires git, python and tar on PATH, and Visual Studio 2022 or newer with the C++ x86 tools.
# CMakePresets.json points the build at these folders.

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue' # Invoke-WebRequest is very slow with the progress bar
# Boost's build scripts call sibling .bat files by bare name, which cmd stops resolving when this is set
$env:NoDefaultCurrentDirectoryInExePath = $null

$HadesmemVersion = 'v1.7.0'
$HadesmemDir = 'hadesmem-v142-Release-Win32'
$BoostVersion = '1.80.0'
$BoostDir = 'boost_1_80_0'

$Deps = Join-Path (Split-Path $PSScriptRoot -Parent) 'deps'

function Invoke-Checked([string]$What, [scriptblock]$Command) {
    & $Command
    if ($LASTEXITCODE -ne 0) { throw "$What failed (exit code $LASTEXITCODE)" }
}

# Downloads and intermediate builds go to the system temp folder, outside the repo, so editors and
# indexers watching the workspace don't lock files there; only finished dependencies move into deps/.
function New-WorkDir([string]$Name) {
    $dir = Join-Path ([IO.Path]::GetTempPath()) "nampower-deps-$Name"
    if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
    New-Item -ItemType Directory $dir | Out-Null
    return $dir
}

function Enter-X86DevShell {
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x86') { return } # already in an x86 developer environment (CI)

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    # the newest Visual Studio, the one CMake's default generator also picks
    $vsPath = & $vswhere -products * -version '[17.0,' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath
    if (-not $vsPath) { throw 'Visual Studio 2022 or newer with the C++ x86/x64 build tools was not found' }

    $env:PATH = "$(Split-Path $vswhere);$env:PATH" # VsDevCmd calls vswhere.exe by name
    Import-Module (Join-Path $vsPath 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments '-arch=x86 -host_arch=x64' | Out-Null
}

# The asmjit.lib and udis86.lib in the hadesmem prebuilt are compiled with /MD. nampower statically links
# the CRT (/MT) so it runs without the VC++ redist, so rebuild both from the exact commits hadesmem pins.
function Install-Hadesmem {
    $target = Join-Path $Deps $HadesmemDir
    if (Test-Path $target) { Write-Host "hadesmem: already in $target"; return }

    $work = New-WorkDir 'hadesmem'
    Push-Location $work
    Write-Host 'hadesmem: downloading prebuilt'
    Invoke-WebRequest "https://github.com/namreeb/hadesmem/releases/download/$HadesmemVersion/$HadesmemDir.zip" -OutFile hadesmem.zip
    Invoke-Checked 'hadesmem extract' { tar -xf hadesmem.zip }

    # The pinned udis86 commit is not on any upstream branch, so let hadesmem's submodules resolve the pins.
    Write-Host 'hadesmem: fetching asmjit and udis86 sources'
    Invoke-Checked 'hadesmem clone' { git clone --quiet --depth 1 --branch $HadesmemVersion https://github.com/namreeb/hadesmem hadesmem-src }
    Invoke-Checked 'submodule update' { git -C hadesmem-src submodule update --quiet --init --depth 1 deps/asmjit deps/udis86 }

    $asmjitSrc = Join-Path $work 'hadesmem-src/deps/asmjit/asmjit/src'
    $udis86Root = Join-Path $work 'hadesmem-src/deps/udis86/udis86'
    Invoke-Checked 'udis86 table generation' { python "$udis86Root/scripts/ud_itab.py" "$udis86Root/docs/x86/optable.xml" "$udis86Root/libudis86" }

    $cflags = @(
        '/c', '/MT', '/O2', '/GS-', '/DNDEBUG', '/D_LIB', '/DWIN32',
        '/D_CRT_SECURE_NO_WARNINGS', '/wd4503', '/wd4345',
        '/Zc:strictStrings', '/volatile:iso', '/Gw', '/Gy', '/nologo',
        '/MP' # compile the files in parallel
    )

    Write-Host 'hadesmem: building asmjit (/MT)'
    New-Item -ItemType Directory build_asmjit | Out-Null
    Push-Location build_asmjit
    $asmjitCpps = Get-ChildItem "$asmjitSrc/asmjit" -Recurse -Include *.cpp |
                  Where-Object { $_.FullName -match '\\(base|x86)\\' }
    Invoke-Checked 'asmjit compile' { cl.exe @cflags /DASMJIT_STATIC /DASMJIT_BUILD_X86 /DASMJIT_BUILD_X64 /I $asmjitSrc @($asmjitCpps.FullName) }
    Invoke-Checked 'asmjit lib' { lib.exe /nologo /OUT:asmjit.lib @((Get-ChildItem *.obj).FullName) }
    Pop-Location

    Write-Host 'hadesmem: building udis86 (/MT)'
    New-Item -ItemType Directory build_udis86 | Out-Null
    Push-Location build_udis86
    $udis86Srcs = 'decode.c', 'itab.c', 'syn-att.c', 'syn-intel.c', 'syn.c', 'udis86.c' |
                  ForEach-Object { "$udis86Root/libudis86/$_" }
    Invoke-Checked 'udis86 compile' { cl.exe @cflags /I $udis86Root /I "$udis86Root/libudis86" /TC @udis86Srcs }
    Invoke-Checked 'udis86 lib' { lib.exe /nologo /OUT:udis86.lib @((Get-ChildItem *.obj).FullName) }
    Pop-Location

    Copy-Item -Force build_asmjit/asmjit.lib "$HadesmemDir/lib/asmjit.lib"
    Copy-Item -Force build_udis86/udis86.lib "$HadesmemDir/lib/udis86.lib"
    Move-Item $HadesmemDir $target
    Pop-Location
    Remove-Item -Recurse -Force $work
    Write-Host "hadesmem: installed to $target"
}

# Static libs with a static CRT (the -mt-s-x32 variant), matching Boost_USE_STATIC_RUNTIME in CMakeLists.txt.
function Install-Boost {
    $target = Join-Path $Deps $BoostDir
    if (Test-Path $target) { Write-Host "boost: already in $target"; return }

    $work = New-WorkDir 'boost'
    Push-Location $work
    Write-Host 'boost: downloading source'
    # the .tar.gz, not the .zip: Windows' tar (bsdtar) rejects some entries in boost's zip
    Invoke-WebRequest "https://archives.boost.io/release/$BoostVersion/source/$BoostDir.tar.gz" -OutFile boost.tar.gz
    Invoke-Checked 'boost extract' { tar -xzf boost.tar.gz }

    # Boost 1.80's build system knows MSVC toolsets only up to 14.3, so a newer compiler is driven as
    # 14.3 and its libs carry the vc143 tag. MSVC 14.x is binary compatible, and CMake's FindBoost
    # accepts vc143 libs for any 14.x toolset.
    Push-Location $BoostDir
    Write-Host 'boost: building b2'
    Push-Location tools/build/src/engine
    Invoke-Checked 'b2 build' { cmd /c 'build.bat vc143' }
    Pop-Location
    Copy-Item tools/build/src/engine/b2.exe .

    $cl = Join-Path $env:VCToolsInstallDir 'bin\Hostx86\x86\cl.exe'
    $vcvars = Join-Path $env:VCINSTALLDIR 'Auxiliary\Build\vcvarsall.bat'
    Set-Content project-config.jam "using msvc : 14.3 : `"$cl`" : <setup>`"$vcvars`" ;" -Encoding ascii

    Write-Host 'boost: building filesystem and program_options'
    Invoke-Checked 'boost build' {
        .\b2.exe "-j$env:NUMBER_OF_PROCESSORS" --with-filesystem --with-program_options link=static threading=multi runtime-link=static architecture=x86 address-model=32 variant=release stage
    }
    Pop-Location

    # keep only what the build uses: the headers and the built libs (the source tree is several hundred MB)
    $install = Join-Path $work 'install'
    New-Item -ItemType Directory "$install/stage" | Out-Null
    Move-Item "$BoostDir/boost" "$install/boost"
    Move-Item "$BoostDir/stage/lib" "$install/stage/lib"
    Move-Item $install $target
    Pop-Location
    Remove-Item -Recurse -Force $work
    Write-Host "boost: installed to $target"
}

$startLocation = Get-Location
try {
    New-Item -ItemType Directory -Force $Deps | Out-Null
    Enter-X86DevShell
    Install-Hadesmem
    Install-Boost
} finally {
    Set-Location $startLocation
}
