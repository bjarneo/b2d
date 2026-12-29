# Make a program for other people, on Windows. It is the same package as that of windows.py: the program with its files in it, two DLL files
# and the licences, in one archive. Run it in the folder of the game:
#   tools\windows_zip.ps1 catch.main -Files art -Name Catch -Icon icon.ico -Version 1.2 -Out catch.zip
# -Work is the folder where blood builds, if that is another one. docs/windows.md tells what to install first.
param([Parameter(Mandatory)][string]$Entry, [string]$Files, [string]$Name, [string]$Icon, [string]$Version = '1.0', [string]$Out, [string[]]$Licences = @(), [string]$Opt = '2', [string]$Work = '.')
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
if (-not $Name) { $Name = $Entry.Split('.')[0] }
if (-not $Out) { $Out = "$Name.zip" }
$here = (Get-Location).Path
$Out = [IO.Path]::GetFullPath([IO.Path]::Combine($here, $Out))
$Work = (Resolve-Path $Work).Path
if ($Files -and ([IO.Path]::IsPathRooted($Files) -or $Files -match '\.\.|:' -or -not (Test-Path $Files -PathType Container))) { throw "-Files needs a folder in this folder, and $Files is none." }
$blood = "$PSScriptRoot\windows.ps1"
$cache = Join-Path $env:LOCALAPPDATA 'b2d'
$env:B2D_WINDOWS = $null
$include, $libs, $vc, $kitbin, $msys = & powershell -NoProfile -ExecutionPolicy Bypass -File $blood places
if ($LASTEXITCODE -or -not $msys) { throw 'windows.ps1 does not work.' }
$env:INCLUDE = $include
$clang = "$msys\bin\clang.exe"; $link = "$msys\bin\lld-link.exe"

# It names no parameters, because PowerShell would take -w of clang as one.
function Invoke-Tool { $what, $rest = $args; & $what @rest | Out-Host; if ($LASTEXITCODE) { throw "$(Split-Path -Leaf $what) failed" } }

# The libraries come from their makers, as in windows.py: the same files with the same sums.
$from = [IO.File]::ReadAllText("$PSScriptRoot\windows.py")
$sums = [regex]::Matches($from, "'((?:sdl|freetype|ogg|vorbis|mpg123)\.[a-z.]+)': \('([^']+)',\s*'([0-9a-f]{64})'\)")
if ($sums.Count -ne 5) { throw 'windows.py has no list of the libraries.' }
$edition = -join ($sums | ForEach-Object { $_.Groups[3].Value.Substring(0, 3) })
$home3 = "$cache\share-1-$edition"

function New-Libraries {
    $tmp = "$cache\share-new-$PID"
    New-Item -ItemType Directory -Force "$tmp\new", "$cache\from" | Out-Null
    $at = @{}
    foreach ($m in $sums) {
        $file, $url, $sum = $m.Groups[1].Value, $m.Groups[2].Value, $m.Groups[3].Value
        $to = "$cache\from\$($sum.Substring(0, 12))-$file"
        if (-not (Test-Path $to)) {
            "fetching $url" | Out-Host
            Invoke-WebRequest $url -OutFile "$to.part" -UseBasicParsing -UserAgent 'b2d'
            if ((Get-FileHash "$to.part" -Algorithm SHA256).Hash -ne $sum) { Remove-Item "$to.part"; throw "$url is not the file that it should be." }
            Move-Item "$to.part" $to
        }
        $key = $file.Split('.')[0]
        New-Item -ItemType Directory -Force "$tmp\$key" | Out-Null
        Invoke-Tool "$env:SystemRoot\System32\tar.exe" -xf $to -C "$tmp\$key"
        $at[$key] = (Get-ChildItem "$tmp\$key" -Directory | Select-Object -First 1).FullName
    }
    $new = "$tmp\new"
    foreach ($d in 'include', 'lib', 'bin', 'licences') { New-Item -ItemType Directory -Force "$new\$d" | Out-Null }
    function Add-Library($library, $sources, $flags) {
        $n = 0; $objects = @()
        foreach ($c in $sources) {
            $o = "$tmp\$library-$n.obj"; $n++; $objects += $o
            Invoke-Tool $clang --target=x86_64-pc-windows-msvc -fms-runtime-lib=dll -O2 -w -D_CRT_SECURE_NO_WARNINGS -D_USE_MATH_DEFINES @flags -c $c -o $o
        }
        Invoke-Tool $link /lib "/out:$new\lib\$library.lib" @objects
    }
    $s, $f, $o, $v, $m = $at.sdl, $at.freetype, $at.ogg, $at.vorbis, $at.mpg123
    Copy-Item "$s\include\SDL3" "$new\include" -Recurse
    Copy-Item "$s\lib\x64\SDL3.lib" "$new\lib"; Copy-Item "$s\lib\x64\SDL3.dll" "$new\bin"; Copy-Item "$s\LICENSE.txt" "$new\licences\SDL.txt"

    New-Item -ItemType Directory "$new\include\freetype2" | Out-Null
    Copy-Item "$f\include\*" "$new\include\freetype2" -Recurse
    $c = @('base', 'bbox', 'bitmap', 'debug', 'glyph', 'init', 'mm', 'stroke', 'synth', 'system' | ForEach-Object { "$f\src\base\ft$_.c" })
    $c += 'autofit/autofit bdf/bdf cff/cff cid/type1cid gzip/ftgzip lzw/ftlzw pcf/pcf pfr/pfr psaux/psaux pshinter/pshinter psnames/psnames raster/raster sdf/sdf sfnt/sfnt smooth/smooth svg/svg truetype/truetype type1/type1 type42/type42 winfonts/winfnt'.Split(' ') | ForEach-Object { "$f\src\$_.c" }
    Add-Library freetype $c @('-DFT2_BUILD_LIBRARY', "-I$f\include")
    Copy-Item "$f\docs\FTL.TXT" "$new\licences\FreeType.txt"

    Copy-Item "$o\include\ogg" "$new\include" -Recurse; Copy-Item "$v\include\vorbis" "$new\include" -Recurse
    $c = @("$o\src\framing.c", "$o\src\bitwise.c")
    $c += 'mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile'.Split(' ') | ForEach-Object { "$v\lib\$_.c" }
    Add-Library vorbisfile $c @("-I$new\include", "-I$v\lib")
    Copy-Item "$v\COPYING" "$new\licences\Ogg and Vorbis.txt"

    # The licence of mpg123, the LGPL, wants a library that people can change, so it stays a file of its own.
    Copy-Item "$m\mpg123.h", "$m\fmt123.h" "$new\include"
    Copy-Item "$m\libmpg123-0.dll" "$new\bin"; Copy-Item "$m\COPYING.txt" "$new\licences\mpg123.txt"
    [IO.File]::WriteAllText("$tmp\mpg123.def", "LIBRARY libmpg123-0.dll\n".Replace('\n', "$([char]10)") + [IO.File]::ReadAllText("$m\libmpg123-0.def"))
    Invoke-Tool $link /lib "/def:$tmp\mpg123.def" /machine:x64 "/out:$new\lib\mpg123.lib"

    # Two names that only Linux needs: here they are empty.
    [IO.File]::WriteAllText("$tmp\empty.c", 'typedef int empty;')
    foreach ($l in 'm', 'OpenGL') { Add-Library $l @("$tmp\empty.c") @() }
    # The part of the C library that is not in Windows itself goes into the program, so a player needs no other download.
    # These come first in LIB, under the names that blood asks for.
    Copy-Item "$vc\lib\x64\libcmt.lib" "$new\lib\msvcrt.lib"
    Copy-Item "$vc\lib\x64\libvcruntime.lib" "$new\lib\vcruntime.lib"
    Copy-Item "$vc\lib\x64\libvcruntime.lib" "$new\lib\libvcruntime.lib"
    $ucrt = $libs.Split(';') | Where-Object { $_ -and (Test-Path "$_\ucrt.lib") } | Select-Object -First 1
    Copy-Item "$ucrt\ucrt.lib" "$new\lib\libucrt.lib"
    [IO.File]::WriteAllText("$new\ready", $msys)
    Move-Item $new $home3
    Remove-Item $tmp -Recurse -Force
}
if (-not (Test-Path "$home3\ready")) { 'building the libraries, only this time'; New-Libraries }

$tmp = Join-Path $cache "zip-$PID"
$folder = "$tmp\$Name"; $exe = "$folder\$Name.exe"
New-Item -ItemType Directory -Force $folder | Out-Null
try {
    # The program goes first without its files. windows.ps1 puts the two DLL files beside it.
    $env:B2D_WINDOWS = $home3
    Push-Location $Work
    try { & powershell -NoProfile -ExecutionPolicy Bypass -File $blood build $Entry --opt $Opt -o $exe } finally { Pop-Location; $env:B2D_WINDOWS = $null }
    if ($LASTEXITCODE -or -not (Test-Path $exe)) { throw 'The game did not build.' }
    Get-ChildItem $folder -File | Where-Object { $_.Name -ne "$Name.exe" -and $_.Extension -ne '.dll' } | Remove-Item

    # The icon, and what Windows shows about the program.
    $n = @([regex]::Matches($Version, '\d+') | ForEach-Object { $_.Value }) + 0, 0, 0, 0
    $four = $n[0..3] -join ','
    $rc = @('#pragma code_page(65001)')
    if ($Icon) { Copy-Item $Icon "$tmp\icon.ico"; $rc += '1 ICON "icon.ico"' }
    $rc += '1 VERSIONINFO', "FILEVERSION $four", "PRODUCTVERSION $four", 'FILEOS 0x40004', 'FILETYPE 1', 'BEGIN', 'BLOCK "StringFileInfo"', 'BEGIN', 'BLOCK "040904b0"', 'BEGIN'
    foreach ($p in ('ProductName', $Name), ('FileDescription', $Name), ('ProductVersion', $Version), ('FileVersion', $Version), ('OriginalFilename', "$Name.exe")) { $rc += "VALUE ""$($p[0])"", ""$($p[1])""" }
    $rc += 'END', 'END', 'BLOCK "VarFileInfo"', 'BEGIN', 'VALUE "Translation", 0x409, 1200', 'END', 'END'
    [IO.File]::WriteAllLines("$tmp\game.rc", $rc)
    Push-Location $tmp
    try { Invoke-Tool "$kitbin\rc.exe" /nologo /fo "$tmp\game.res" "$tmp\game.rc" } finally { Pop-Location }
    Add-Type -Namespace B2d -Name Res -MemberDefinition @'
[DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] public static extern IntPtr BeginUpdateResourceW(string file, bool clear);
[DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] public static extern bool UpdateResourceW(IntPtr h, IntPtr type, IntPtr name, ushort lang, byte[] data, uint size);
[DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] public static extern bool EndUpdateResourceW(IntPtr h, bool discard);
'@
    $b = [IO.File]::ReadAllBytes("$tmp\game.res")
    # Blood puts its own version in the program. The one of the game takes its place, and it has nothing else there.
    $h = [B2d.Res]::BeginUpdateResourceW($exe, $true)
    if ($h -eq [IntPtr]::Zero) { throw 'The program does not take an icon.' }
    $i = 0
    while ($i + 32 -le $b.Length) {
        $size, $head = [BitConverter]::ToUInt32($b, $i), [BitConverter]::ToUInt32($b, $i + 4)
        if ($size) {
            # Every type and name here is a number: FFFF and the number.
            $data = New-Object byte[] $size
            [Array]::Copy($b, $i + $head, $data, 0, $size)
            if (-not [B2d.Res]::UpdateResourceW($h, [IntPtr][int][BitConverter]::ToUInt16($b, $i + 10), [IntPtr][int][BitConverter]::ToUInt16($b, $i + 14), [BitConverter]::ToUInt16($b, $i + 22), $data, $size)) { throw 'The program does not take an icon.' }
        }
        $i = ($i + $head + $size + 3) -band -bnot 3
    }
    if (-not [B2d.Res]::EndUpdateResourceW($h, $false)) { throw 'The program does not take an icon.' }

    # A program with a window, and none for text.
    $io = [IO.File]::Open($exe, 'Open', 'ReadWrite')
    try {
        $r = New-Object IO.BinaryReader $io
        $io.Position = 0x3C; $pe = $r.ReadInt32()
        $io.Position = $pe; if ($r.ReadUInt32() -ne 0x4550) { throw 'This is no program.' }
        $io.Position = $pe + 24 + 68; if ($r.ReadUInt16() -ne 3) { throw 'The program is of another kind than expected.' }
        $io.Position = $pe + 24 + 68; $io.Write([byte[]](2, 0), 0, 2)
    } finally { $io.Close() }

    # The files of the game, as B2D_PACK does it.
    if ($Files) {
        $env:B2D_PACK = "$($Files.Replace('\', '/')):$tmp\packed.exe"
        try { $p = Start-Process $exe -WorkingDirectory $here -PassThru; $null = $p.Handle; $p.WaitForExit() } finally { $env:B2D_PACK = $null }
        if ($p.ExitCode -or -not (Test-Path "$tmp\packed.exe")) { throw 'The files did not go into the program.' }
        Move-Item "$tmp\packed.exe" $exe -Force
    }
    Copy-Item "$home3\licences" $folder -Recurse
    # The licence of b2d, and those of the parts from other people in it.
    Copy-Item "$PSScriptRoot\..\LICENSE" "$folder\licences\b2d.txt"; Copy-Item "$PSScriptRoot\..\NOTICE" "$folder\licences\b2d, parts from others.txt"
    foreach ($l in $Licences) { if (Test-Path $l -PathType Container) { Copy-Item "$l\*" "$folder\licences" -Recurse -Force } else { Copy-Item $l "$folder\licences" -Force } }
    New-Item -ItemType Directory -Force (Split-Path -Parent $Out) | Out-Null
    # The archiver of .NET writes the names with \ here, so tar makes it.
    Invoke-Tool "$env:SystemRoot\System32\tar.exe" -a -cf "$tmp\out.zip" -C $tmp $Name
    Move-Item "$tmp\out.zip" $Out -Force
    "$Out" + ': {0:N1} MB' -f ((Get-Item $Out).Length / 1e6)
} finally { Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue }
