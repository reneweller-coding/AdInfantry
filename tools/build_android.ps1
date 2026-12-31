<#
.SYNOPSIS
    Builds Ad Infantry for Android (NDK, raylib's Android platform) and packs bin\android\AdInfantry.apk.

.DESCRIPTION
    .\tools\build_android.ps1 [-Debuggable] [-Abi arm64-v8a,x86_64] [-Install SERIAL] [-Fresh] [-Jobs n]

    -Abi        what goes into the one APK (default both: arm64-v8a for phones, x86_64 for the emulator)
    -Debuggable marks it as a test build
    -Install    adb install -r on the device with this serial number afterwards
    -Fresh      configure from scratch (cmake --fresh)
    -Jobs       parallel compile jobs (default 8)

    No Gradle: aapt2 links the manifest and the resources, the assets and the libraries are added to the zip, zipalign
    aligns it, apksigner signs it with a key of its own, made once by keytool into keys\adinfantry.keystore (git-ignored; an
    update installs over the old version only with the same key, so keep that file). A shop needs a key of the
    publisher's instead.
    Version: from CMakeLists.txt; 1.2.3 has the code 10203. The assets travel as assets/assets/... so that assetsDir()
    is the same path as on the desktop.

    Tools are looked for in C:\Android-Buildtools (ANDROID_HOME and JAVA_HOME override); Ninja comes with Visual Studio.
#>
param(
    [string[]]$Abi = @("arm64-v8a", "x86_64"),
    [switch]$Debuggable,
    [string]$Install = "",
    [switch]$Fresh,
    [int]$Jobs = 8
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

function Invoke-Tool {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "failed ($LASTEXITCODE): $Exe $($Arguments -join ' ')" }
}

if (-not $env:ANDROID_HOME) { $env:ANDROID_HOME = "C:\Android-Buildtools\sdk" }
if (-not $env:JAVA_HOME) { $env:JAVA_HOME = "C:\Android-Buildtools\jdk17" }
$sdk = $env:ANDROID_HOME
$ndk = Get-ChildItem (Join-Path $sdk "ndk") -Directory | Sort-Object Name | Select-Object -Last 1
if (-not $ndk) { throw "no NDK in $sdk\ndk" }
$env:ADINFANTRY_NDK = $ndk.FullName
$buildTools = Get-ChildItem (Join-Path $sdk "build-tools") -Directory | Sort-Object { [version]$_.Name } | Select-Object -Last 1
$androidJar = Join-Path $sdk "platforms\android-34\android.jar"
if (-not (Test-Path $androidJar)) { throw "missing $androidJar" }
if (-not $env:ADINFANTRY_NINJA) {
    $ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
    if (-not $ninja) {
        $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
        $ninja = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
    }
    $env:ADINFANTRY_NINJA = $ninja
}
if (-not (Test-Path $env:ADINFANTRY_NINJA)) { throw "no ninja ($env:ADINFANTRY_NINJA)" }
$found = Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\( AdInfantry VERSION (\d+)\.(\d+)\.(\d+)' | Select-Object -First 1
if (-not $found) { throw "no version in CMakeLists.txt" }
$v = $found.Matches[0].Groups
$versionName = "$($v[1].Value).$($v[2].Value).$($v[3].Value)"
$versionCode = [int]$v[1].Value * 10000 + [int]$v[2].Value * 100 + [int]$v[3].Value

Push-Location $root
try {
    # 1. The native library per ABI.
    $libs = @{}
    foreach ($a in $Abi) {
        $preset = switch ($a) { "arm64-v8a" { "android" } "x86_64" { "android-x64" } default { throw "unknown ABI $a" } }
        $configure = @("--preset", $preset)
        if ($Fresh) { $configure += "--fresh" }
        Invoke-Tool cmake $configure
        Invoke-Tool cmake @("--build", "--preset", $preset, "--parallel", [string]$Jobs)
        $lib = Join-Path $root "build\$preset\libmain.so"
        if (-not (Test-Path $lib)) { throw "no library: $lib" }
        $symbols = Join-Path $root "bin\android\symbols\$a"
        New-Item -ItemType Directory -Force $symbols | Out-Null
        $llvm = Join-Path $env:ADINFANTRY_NDK "toolchains\llvm\prebuilt\windows-x86_64\bin"
        Invoke-Tool (Join-Path $llvm "llvm-objcopy.exe") @("--only-keep-debug", $lib, (Join-Path $symbols "libmain.debug"))
        $small = Join-Path $root "build\$preset\libmain.stripped.so"
        Invoke-Tool (Join-Path $llvm "llvm-strip.exe") @("--strip-unneeded", "-o", $small, $lib)
        $libs[$a] = $small
    }

    # 2. Resources and manifest -> linked.apk
    $work = Join-Path $root "build\apk"
    New-Item -ItemType Directory -Force $work | Out-Null
    $resDir = Join-Path $root "android\res"   # tools/make_icon.py draws it
    $resZip = Join-Path $work "res.zip"
    $themeZip = Join-Path $work "theme.zip"
    $linked = Join-Path $work "linked.apk"
    $unaligned = Join-Path $work "unaligned.apk"
    $aligned = Join-Path $work "aligned.apk"
    Remove-Item $resZip, $themeZip, $linked, $unaligned, $aligned -ErrorAction SilentlyContinue
    $aapt2 = Join-Path $buildTools.FullName "aapt2.exe"
    Invoke-Tool $aapt2 @("compile", "--dir", $resDir, "-o", $resZip)
    Invoke-Tool $aapt2 @("compile", "--dir", (Join-Path $root "android\res_common"), "-o", $themeZip)
    $link = @("link", "-o", $linked, "--manifest", (Join-Path $root "android\AndroidManifest.xml"), "-I", $androidJar,
              "--min-sdk-version", "26", "--target-sdk-version", "34", "--version-code", "$versionCode", "--version-name", $versionName)
    if ($Debuggable) { $link += "--debug-mode" }
    Invoke-Tool $aapt2 ($link + @($resZip, $themeZip))

    # 2b. The one Java class: javac + d8 -> classes.dex
    $javaOut = Join-Path $work "java"
    Remove-Item $javaOut -Recurse -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $javaOut | Out-Null
    $javaSrc = Get-ChildItem (Join-Path $root "android\java") -Recurse -Filter *.java | ForEach-Object { $_.FullName }
    Invoke-Tool (Join-Path $env:JAVA_HOME "bin\javac.exe") (@("--release", "8", "-cp", $androidJar, "-d", $javaOut) + $javaSrc)
    $classFiles = Get-ChildItem $javaOut -Recurse -Filter *.class | ForEach-Object { $_.FullName }
    Invoke-Tool (Join-Path $buildTools.FullName "d8.bat") (@("--lib", $androidJar, "--min-api", "26", "--output", $javaOut) + $classFiles)
    $dex = Join-Path $javaOut "classes.dex"

    # 3. The libraries and the assets into the zip. The assets are added here, not by aapt2 -A: aapt2 on Windows writes the
    #    sub-folders' entries with backslashes (assets/assets\models\...), which the AssetManager cannot find.
    Copy-Item $linked $unaligned
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::Open($unaligned, [System.IO.Compression.ZipArchiveMode]::Update)
    try {
        $assetRoot = (Resolve-Path (Join-Path $root "assets")).Path
        foreach ($f in Get-ChildItem $assetRoot -Recurse -File) {
            $rel = $f.FullName.Substring($assetRoot.Length + 1).Replace("\", "/")
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, "assets/assets/$rel", [System.IO.Compression.CompressionLevel]::Optimal)
        }
        foreach ($t in @(@("LICENSE", "LICENSE.txt"), @("package\CREDITS.txt", "CREDITS.txt"))) {
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $root $t[0]), "assets/$($t[1])", [System.IO.Compression.CompressionLevel]::Optimal)
        }
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $dex, "classes.dex", [System.IO.Compression.CompressionLevel]::Optimal)
        foreach ($a in $libs.Keys) {
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $libs[$a], "lib/$a/libmain.so", [System.IO.Compression.CompressionLevel]::Optimal)
        }
    } finally { $zip.Dispose() }

    # 4. Align and sign.
    Invoke-Tool (Join-Path $buildTools.FullName "zipalign.exe") @("-f", "-p", "4", $unaligned, $aligned)
    $keystore = Join-Path $root "keys\adinfantry.keystore"
    if (-not (Test-Path $keystore)) {
        New-Item -ItemType Directory -Force (Split-Path $keystore) | Out-Null
        Invoke-Tool (Join-Path $env:JAVA_HOME "bin\keytool.exe") @("-genkeypair", "-keystore", $keystore, "-storepass", "android", "-keypass", "android",
            "-alias", "adinfantry", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Ad Infantry")
    }
    $out = Join-Path $root "bin\android\AdInfantry.apk"
    New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
    Invoke-Tool (Join-Path $buildTools.FullName "apksigner.bat") @("sign", "--ks", $keystore, "--ks-pass", "pass:android", "--ks-key-alias", "adinfantry", "--out", $out, $aligned)
    Remove-Item "$out.idsig" -ErrorAction SilentlyContinue
    Write-Host ("apk: {0} ({1:N1} MB), version {2} ({3})" -f $out, ((Get-Item $out).Length / 1MB), $versionName, $versionCode)
    if ($Install) { Invoke-Tool (Join-Path $sdk "platform-tools\adb.exe") @("-s", $Install, "install", "-r", $out) }
} finally {
    Pop-Location
}
