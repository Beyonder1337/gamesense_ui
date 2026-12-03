param(
    [Parameter(Mandatory)]
    [string]$Fixture
)

$ErrorActionPreference = 'Stop'
$compiler = (Get-Command cl.exe -ErrorAction Stop).Source
$fixture_path = (Resolve-Path -LiteralPath $Fixture).ProviderPath
$project = Split-Path -Parent $PSScriptRoot
$source = Join-Path $PSScriptRoot 'config_map_benchmark.cpp'
$config_source = Join-Path $project 'src\ui\config.cpp'
$config_header = Get-Content -Raw -LiteralPath (Join-Path $project 'include\ui\config.h')
if ($config_header -notmatch 'std::unordered_map<' -or $config_header -notmatch '#include <unordered_map>') {
    throw 'The benchmark expects the production std::unordered_map config header.'
}

$work = Join-Path ([IO.Path]::GetTempPath()) ('config_map_benchmark_' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
$hashes = @{}
try {
    foreach ($variant in 'map', 'unordered_map') {
        $variant_dir = Join-Path $work $variant
        $configs = Join-Path $variant_dir 'configs'
        New-Item -ItemType Directory -Path $configs | Out-Null
        Copy-Item -LiteralPath $fixture_path -Destination (Join-Path $configs 'input.json')

        $includes = @("/I$project\include", "/I$project\third_party")
        if ($variant -eq 'map') {
            $test_include = Join-Path $variant_dir 'include'
            $test_ui = New-Item -ItemType Directory -Path (Join-Path $test_include 'ui')
            $baseline_header = $config_header.Replace('#include <unordered_map>', '#include <map>').Replace('std::unordered_map<', 'std::map<')
            [IO.File]::WriteAllText((Join-Path $test_ui.FullName 'config.h'), $baseline_header)
            $includes = @("/I$test_include") + $includes
        }

        Push-Location -LiteralPath $variant_dir
        try {
            Write-Host "Building std::$variant"
            & $compiler /nologo /std:c++20 /permissive- /EHsc /O2 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /utf-8 @includes $source $config_source /Fe:benchmark.exe
            if ($LASTEXITCODE -ne 0) {
                throw "Compilation failed for std::$variant."
            }
        }
        finally {
            Pop-Location
        }
    }

    foreach ($variant in 'map', 'unordered_map', 'unordered_map', 'map') {
        Push-Location -LiteralPath (Join-Path $work $variant)
        try {
            Write-Host "Measuring std::$variant"
            & .\benchmark.exe
            if ($LASTEXITCODE -ne 0) {
                throw "Benchmark failed for std::$variant."
            }
            $hashes[$variant] = (Get-FileHash -LiteralPath 'configs\roundtrip.json').Hash
        }
        finally {
            Pop-Location
        }
    }

    if ($hashes['map'] -ne $hashes['unordered_map']) {
        throw 'The two variants did not produce identical JSON files.'
    }
    Write-Host 'Both variants loaded and re-saved the fixture and produced byte-identical JSON.'
}
finally {
    Remove-Item -LiteralPath $work -Recurse -Force
}
