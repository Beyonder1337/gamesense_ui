$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$compiler = Get-Command cl.exe -ErrorAction SilentlyContinue
if (-not $compiler) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $visual_studio = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $visual_studio) {
        throw 'Visual Studio with the C++ x64 build tools is required.'
    }
    $dev_shell = Join-Path $visual_studio 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
    Import-Module $dev_shell
    Enter-VsDevShell -VsInstallPath $visual_studio -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
    $compiler = Get-Command cl.exe -ErrorAction Stop
}

$sources = @(
    'tests\ui_review_tests.cpp'
    'src\demo\demo.cpp'
    'src\ui\config.cpp'
    'src\ui\menu.cpp'
    'src\ui\widgets.cpp'
    'third_party\imgui\imgui.cpp'
    'third_party\imgui\imgui_draw.cpp'
    'third_party\imgui\imgui_tables.cpp'
    'third_party\imgui\imgui_widgets.cpp'
    'third_party\ImAnim\im_anim.cpp'
) | ForEach-Object { Join-Path $project $_ }

$temp_root = [IO.Path]::GetTempPath()
$opencode_temp = Join-Path $temp_root 'opencode'
if (Test-Path -LiteralPath $opencode_temp -PathType Container) {
    $temp_root = $opencode_temp
}
$work = Join-Path $temp_root ('ui_review_tests_' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
Push-Location -LiteralPath $work
try {
    Copy-Item -LiteralPath (Join-Path $project 'assets\font\MapleMono-NF-CN-Light.ttf') -Destination .
    & $compiler.Source /nologo /std:c++20 /permissive- /EHsc /O2 /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /DIMGUI_DEFINE_MATH_OPERATORS /DIMGUI_ENABLE_TEST_ENGINE "/I$project\include" "/I$project\third_party" @sources /Fe:ui_review_tests.exe
    if ($LASTEXITCODE -ne 0) {
        throw 'UI review test build failed.'
    }
    & .\ui_review_tests.exe
    if ($LASTEXITCODE -ne 0) {
        throw "UI review test executable exited with code $LASTEXITCODE. See the test output."
    }
}
finally {
    Pop-Location
    Remove-Item -LiteralPath $work -Recurse -Force
}
