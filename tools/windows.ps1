# Run the compiler on Windows with the libraries of b2d. The arguments are those of `blood`:
#   tools\windows.ps1 run swarm.main --release
#   tools\windows.ps1 build swarm.main --release -o out\swarm.exe
# After a build, the DLL files that the game needs are next to it. docs/windows.md tells what to install first.
$ErrorActionPreference = 'Stop'
$home2 = if ($env:B2D_WINDOWS) { $env:B2D_WINDOWS } else { Join-Path $env:LOCALAPPDATA 'b2d\windows' }

# The libraries come from MSYS2. Its other headers must stay away from those of Microsoft, so only ours are copied.
function Copy-Libraries {
    $places = @($env:B2D_MSYS2, 'C:\msys64', "$env:USERPROFILE\msys64", "$env:USERPROFILE\tools\msys64", "$env:USERPROFILE\scoop\apps\msys2\current") | Where-Object { $_ }
    $root = $places | Where-Object { Test-Path "$_\ucrt64\lib\libSDL3.dll.a" } | Select-Object -First 1
    if (-not $root) { throw "SDL3 is not in MSYS2 ($($places -join ', ')). See docs/windows.md, or set B2D_MSYS2 to the folder of MSYS2." }
    $from = "$root\ucrt64"
    foreach ($d in 'include', 'lib', 'bin') { New-Item -ItemType Directory -Force "$home2\$d" | Out-Null }
    foreach ($d in 'SDL3', 'freetype2', 'vorbis', 'ogg') { Copy-Item "$from\include\$d" "$home2\include" -Recurse -Force }
    Copy-Item "$from\include\mpg123.h", "$from\include\fmt123.h" "$home2\include" -Force
    foreach ($l in 'SDL3', 'freetype', 'vorbisfile', 'mpg123') { Copy-Item "$from\lib\lib$l.dll.a" "$home2\lib\$l.lib" -Force }
    # Two names that only Linux needs: here they are empty.
    Set-Content "$home2\empty.c" 'typedef int empty;' -Encoding ascii
    & "$from\bin\clang.exe" --target=x86_64-pc-windows-msvc -c "$home2\empty.c" -o "$home2\empty.obj"
    if ($LASTEXITCODE) { throw 'clang does not work. See docs/windows.md.' }
    foreach ($l in 'm', 'OpenGL') { & "$from\bin\lld-link.exe" /lib "/out:$home2\lib\$l.lib" "$home2\empty.obj"; if ($LASTEXITCODE) { throw "$l.lib was not made" } }
    # Each DLL has the names of the others that it needs in it.
    $latin = [Text.Encoding]::GetEncoding(28591)
    $todo = New-Object System.Collections.Queue
    foreach ($n in 'SDL3.dll', 'libfreetype-6.dll', 'libvorbisfile-3.dll', 'libmpg123-0.dll') { $todo.Enqueue($n) }
    $seen = @{}
    while ($todo.Count) {
        $n = $todo.Dequeue()
        if ($seen[$n] -or -not (Test-Path "$from\bin\$n")) { continue }
        $seen[$n] = $true
        Copy-Item "$from\bin\$n" "$home2\bin" -Force
        foreach ($m in [regex]::Matches($latin.GetString([IO.File]::ReadAllBytes("$from\bin\$n")), '[A-Za-z0-9_+.-]+\.dll')) { $todo.Enqueue($m.Value) }
    }
    Set-Content "$home2\ready" $from
}
if ($args[0] -eq 'libraries') { Copy-Libraries; exit 0 }
if (-not (Test-Path "$home2\ready")) { Copy-Libraries }

# The headers and libraries of Microsoft, as in the prompt of Visual Studio, and then ours.
function Find-Newest($folder, $need) {
    Get-ChildItem $folder -Directory -ErrorAction SilentlyContinue | Where-Object { Test-Path (Join-Path $_.FullName $need) } | Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } | Select-Object -Last 1
}
$where = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$studio = if (Test-Path $where) { & $where -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath }
$vc = if ($studio) { Find-Newest "$studio\VC\Tools\MSVC" 'lib\x64\msvcrt.lib' }
$kit = "${env:ProgramFiles(x86)}\Windows Kits\10"
$sdk = Find-Newest "$kit\Lib" 'um\x64\kernel32.lib'
if (-not $vc -or -not $sdk) { throw 'The C++ Build Tools of Visual Studio or the Windows SDK are not here. See docs/windows.md.' }
$env:INCLUDE = "$home2\include;$home2\include\freetype2;$($vc.FullName)\include;$kit\Include\$($sdk.Name)\ucrt;$kit\Include\$($sdk.Name)\um;$kit\Include\$($sdk.Name)\shared"
$env:LIB = "$home2\lib;$($vc.FullName)\lib\x64;$($sdk.FullName)\ucrt\x64;$($sdk.FullName)\um\x64"
$env:Path = "$home2\bin;$env:LOCALAPPDATA\Programs\Blood\bin;$(Get-Content "$home2\ready")\bin;$env:Path"
if (-not (Get-Command blood -ErrorAction SilentlyContinue)) { throw 'blood is not here. See docs/windows.md.' }
# For windows_zip.ps1: only tell where the things are.
if ($args[0] -eq 'places') { $env:INCLUDE; $env:LIB; $vc.FullName; "$kit\bin\$($sdk.Name)\x64"; Get-Content "$home2\ready"; exit 0 }
# Blood starts its tests in a new folder and with a bare PATH, so the DLL files have to come to them.
$helper = if ($args[0] -eq 'test') {
    Start-Job -ArgumentList "$home2\bin" {
        param($from)
        while ($true) {
            Get-ChildItem ([IO.Path]::GetTempPath()) -Directory -Force -Filter '.k2-cohort.*' -ErrorAction SilentlyContinue | Where-Object { -not (Test-Path "$($_.FullName)\zlib1.dll") } |
                ForEach-Object { Copy-Item "$from\*.dll" $_.FullName -ErrorAction SilentlyContinue }
            Start-Sleep -Milliseconds 100
        }
    }
}
try { & blood @args; $code = $LASTEXITCODE } finally { if ($helper) { Remove-Job $helper -Force } }
$at = [array]::IndexOf($args, '-o')
if ($code -eq 0 -and $args[0] -eq 'build' -and $at -ge 0) {
    $folder = Split-Path -Parent ([IO.Path]::GetFullPath([IO.Path]::Combine((Get-Location).Path, $args[$at + 1])))
    # A game that runs holds its files, so only new ones are copied.
    foreach ($f in Get-ChildItem "$home2\bin\*.dll") {
        $old = Get-Item (Join-Path $folder $f.Name) -ErrorAction SilentlyContinue
        if (-not $old -or $old.Length -ne $f.Length -or $old.LastWriteTime -ne $f.LastWriteTime) { Copy-Item $f.FullName $folder -Force }
    }
}
exit $code
