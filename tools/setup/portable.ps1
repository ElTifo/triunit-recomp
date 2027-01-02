# Windows PowerShell 5.1. Only the confirmed launcher action requests these tools.
param([switch]$PythonTool, [switch]$CompilerTool, [switch]$Launcher)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem
$pythonHash = '52b9775fe08eb7344068fb2ea161482cd78fdccbbe921603271cd60aaaec5964'
$compilerHash = 'c406a22f8cac82559a3a1d96b62ff603f666499fb5ff4784e87b4eb6fa37dede'

function Save-PortableArchive([uri]$Uri, $Path, [long]$Limit) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    for ($hop = 0; $hop -lt 6 -and $Uri.Scheme -eq 'https'; $hop++) {
        $request = [Net.WebRequest]::Create($Uri)
        $request.AllowAutoRedirect = $false
        $request.UserAgent = 'TriUnit portable setup'
        $response = $request.GetResponse()
        try {
            if ([int]$response.StatusCode -in 301,302,303,307,308) {
                $Uri = [uri]::new($Uri, $response.Headers['Location'])
                continue
            }
            if ([int]$response.StatusCode -ne 200) { throw "HTTP $([int]$response.StatusCode)" }
            if ($response.ContentLength -gt $limit) { throw 'Download exceeds size limit' }
            $output = [IO.File]::Open($Path, 'CreateNew')
            try {
                $inputStream = $response.GetResponseStream()
                $buffer = [byte[]]::new(256KB)
                while (($count = $inputStream.Read($buffer, 0, $buffer.Length)) -gt 0) {
                    if ($output.Length + $count -gt $limit) { throw 'Download exceeds size limit' }
                    $output.Write($buffer, 0, $count)
                }
            } finally { $output.Dispose() }
            return
        } finally { $response.Dispose() }
    }
    throw 'Unsafe or excessive download redirects'
}

function Get-ArchiveDigest($Stream) {
    $sha = [Security.Cryptography.SHA256]::Create()
    try { [BitConverter]::ToString($sha.ComputeHash($Stream)).Replace('-', '') }
    finally { $sha.Dispose() }
}

function Assert-PlainPath($Path) {
    if ((Get-Item -LiteralPath $Path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Unsafe link at $Path"
    }
}

function Expand-PortableArchive($Path, $Digest, $Target) {
    $stream = [IO.File]::OpenRead($Path)
    try {
        if ((Get-ArchiveDigest $stream) -ne $Digest) {
            throw 'SHA-256 mismatch. Check the connection and retry.'
        }
        $stream.Position = 0
        $zip = [IO.Compression.ZipArchive]::new($stream)
        try {
            foreach ($entry in $zip.Entries) {
                $attr = $entry.ExternalAttributes
                if (($attr -band 0xf0000000) -notin 0,0x40000000,0x80000000 -or
                    ($attr -band 0x400) -or $entry.FullName -match '(^[\\/]|:|(^|[\\/])\.\.[ ]*([\\/]|$))') {
                    throw "Unsafe ZIP entry $($entry.FullName)"
                }
            }
            [IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip, $Target)
        } finally { $zip.Dispose() }
    } finally { $stream.Dispose() }
}

function Assert-PortableTool($Folder, $Name) {
    $relative = if ($Name -eq 'python') { 'python.exe' } else { 'bin\g++.exe' }
    $exe = Join-Path $Folder $relative
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing $exe" }
    Assert-PlainPath $Folder
    if ($Name -eq 'mingw64') { Assert-PlainPath "$Folder\bin" }
    Assert-PlainPath $exe
    if ($Name -eq 'python') {
        & $exe -c 'import sys; sys.exit(sys.version_info[:3] != (3,14,11) or sys.maxsize < 2**32)'
        if ($LASTEXITCODE -ne 0) { throw "Expected Python 3.14.11 x64 in $Folder" }
    } else {
        if ((& $exe -dumpmachine) -ne 'x86_64-w64-mingw32' -or $LASTEXITCODE -ne 0 -or
            (& $exe -dumpfullversion) -ne '16.1.0' -or $LASTEXITCODE -ne 0) {
            throw "Expected MinGW-w64 g++ 16.1.0 x64 in $Folder"
        }
    }
}

function Install-PortableTool($Root, $Name, $Url, $Digest) {
    $dest = Join-Path $Root $Name
    if (Test-Path -LiteralPath $dest) {
        Assert-PortableTool $dest $Name
        return
    }
    $stage = Join-Path $Root ([IO.Path]::GetRandomFileName())
    $archive = Join-Path $stage 'package.zip'
    $payload = Join-Path $stage $Name
    [void](New-Item -ItemType Directory -Path $stage)
    try {
        Write-Output "Downloading $Name"
        $limit = if ($Name -eq 'python') { 64MB } else { 1GB }
        Save-PortableArchive $Url $archive $limit
        Write-Output "Verifying and extracting $Name"
        # WinLibs includes the mingw64 directory. Embeddable Python has a flat ZIP.
        $target = if ($Name -eq 'python') { $payload } else { $stage }
        Expand-PortableArchive $archive $Digest $target
        Assert-PortableTool $payload $Name
        [IO.Directory]::Move($payload, $dest)
        Write-Output "Installed $Name"
    } finally {
        Assert-PlainPath $Root
        Assert-PlainPath $stage
        if ([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($stage)) -eq $Root) {
            [IO.Directory]::Delete($stage, $true)
        }
    }
}

function Install-PortableTools([switch]$PythonTool, [switch]$CompilerTool) {
    if (!$PythonTool -and !$CompilerTool) { throw 'Select -PythonTool or -CompilerTool' }
    $root = [IO.Path]::GetFullPath("$PSScriptRoot\..\..")
    foreach ($part in 'build','native','portable') {
        $root = Join-Path $root $part
        [void][IO.Directory]::CreateDirectory($root)
        Assert-PlainPath $root
    }
    if ($PythonTool) {
        Install-PortableTool $root python 'https://www.python.org/ftp/python/3.14.11/python-3.14.11-embed-amd64.zip' $pythonHash
        if ($CompilerTool) {
            if (Test-SetupCompiler "$root\python\python.exe") { return }
        }
    }
    if ($CompilerTool) {
        Install-PortableTool $root mingw64 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.1.0posix-14.0.0-ucrt-r4/winlibs-x86_64-posix-seh-gcc-16.1.0-mingw-w64ucrt-14.0.0-r4.zip' $compilerHash
    }
}

function Test-SetupCompiler($Python) {
    # A compatible compiler outside the reference version also returns 1.
    $report = & $Python -I "$PSScriptRoot\setup.py" --requirements
    $found = ($report -join [Environment]::NewLine) | ConvertFrom-Json
    if ($LASTEXITCODE -notin 0,1 -or !$found.compiler -or !$found.compiler.PSObject.Properties['version']) {
        throw 'Could not determine compiler requirements'
    }
    if ($null -eq $found.compiler.version) { return $false }
    if ($found.compiler.version -isnot [string] -or $found.compiler.version -notmatch '^\d+(\.\d+)*$') {
        throw 'Invalid compiler version'
    }
    return $true
}

function Get-RegisteredPythons {
    # PEP 514. The python.org installer can leave both python and py off PATH.
    foreach ($base in 'HKCU:\Software','HKLM:\Software','HKLM:\Software\WOW6432Node') {
        foreach ($key in Get-ChildItem -LiteralPath "$base\Python\PythonCore" -ErrorAction SilentlyContinue) {
            $install = Get-Item -LiteralPath "$($key.PSPath)\InstallPath" -ErrorAction SilentlyContinue
            if (!$install) { continue }
            $exe = $install.GetValue('ExecutablePath')
            if (!$exe -and $install.GetValue('')) { $exe = Join-Path $install.GetValue('') 'python.exe' }
            if ($exe -match '^[A-Za-z]:\\.*\\python\.exe$' -and (Test-Path -LiteralPath $exe -PathType Leaf)) {
                $exe
            }
        }
    }
}

function Find-SetupPython {
    $paths = foreach ($name in 'python.exe','py.exe') {
        foreach ($app in @(Get-Command $name -CommandType Application -All -ErrorAction SilentlyContinue)) {
            if ($app.Source -notlike '*\WindowsApps\*') { $app.Source }
        }
    }
    foreach ($exe in (@($paths) + @(Get-RegisteredPythons))) {
        if (!$exe) { continue }
        $options = @()
        if ([IO.Path]::GetFileName($exe) -eq 'py.exe') { $options = @('-3') }
        $path = & $exe @options -I -c 'import sys; print(sys.executable if sys.version_info >= (3,12) and sys.maxsize > 2**32 else str())'
        if ($LASTEXITCODE -eq 0 -and $path) { return $path }
    }
    $dir = "$PSScriptRoot\..\.."
    foreach ($part in 'build','native','portable','python') {
        $dir = Join-Path $dir $part
        if (!(Test-Path -LiteralPath $dir)) { return }
        Assert-PlainPath $dir
    }
    Assert-PortableTool $dir python
    return "$dir\python.exe"
}

function Request-PortableTool($Name) {
    $answer = Read-Host "$Name missing. Download, verify SHA-256 and install locally in build/native/portable (allow 2 GB free)? [y/N]"
    if ($answer -notin 'y','yes','s','sim') { throw 'Installation cancelled' }
}

function Build-SetupLauncher {
    if ($env:RECOMPLAUNCHER -eq '1') { throw 'Managed installation' }
    $python = Find-SetupPython
    if (!$python) {
        Request-PortableTool 'Python 3.14.11 x64 from python.org'
        Install-PortableTools -PythonTool
        $python = Find-SetupPython
        if (!$python) { throw 'Python unavailable after installation' }
    }
    if (!(Test-SetupCompiler $python)) {
        Request-PortableTool 'MinGW-w64 GCC 16.1.0 from WinLibs on GitHub'
        Install-PortableTools -CompilerTool
        if (!(Test-SetupCompiler $python)) { throw 'Compiler unavailable. Check TRIUNIT_CXX and README.md.' }
    }
    & $python -I "$PSScriptRoot\..\launcher\build.py" --if-stale
    if ($LASTEXITCODE -ne 0) { throw 'Launcher build failed' }
}

if ($MyInvocation.InvocationName -ne '.') {
    if ($Launcher) { Build-SetupLauncher } else { Install-PortableTools @PSBoundParameters }
}
