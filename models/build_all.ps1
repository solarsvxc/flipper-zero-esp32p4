$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$env:CADGEN_CACHE_DIR = Join-Path $repoRoot "tmp\cadgen-cache"
New-Item -ItemType Directory -Force -Path (Join-Path $repoRoot "flipper_zero\Module_Boards.3dshapes") | Out-Null
New-Item -ItemType Directory -Force -Path $env:CADGEN_CACHE_DIR | Out-Null

$models = @(
    "esp32_s3_devkitc_n16r8.py",
    "ebyte_e01_ml01dp5.py",
    "cc1101_433mhz_module.py",
    "cc1101_900mhz_module.py",
    "hc05_zs040.py",
    "esp32_3248s035c.py",
    "xl3608_boost_module.py"
)

Push-Location (Join-Path $PSScriptRoot "src")
try {
    foreach ($model in $models) {
        & python $model
        if ($LASTEXITCODE -ne 0) {
            throw "CAD build failed: $model"
        }
    }
}
finally {
    Pop-Location
}

