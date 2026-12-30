# Windows PowerShell 5.1. Only the confirmed launcher action requests these tools.
param([switch]$PythonTool, [switch]$CompilerTool)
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
            # A compatible compiler outside the validated version also returns 1.
            $report = & "$root\python\python.exe" "$PSScriptRoot\setup.py" --requirements
            $found = ($report -join "`n") | ConvertFrom-Json
            if ($LASTEXITCODE -notin 0,1 -or !$found.compiler -or !$found.compiler.PSObject.Properties['version']) {
                throw 'Could not determine compiler requirements'
            }
            if ($found.compiler.version -is [string] -and $found.compiler.version -match '^\d+(\.\d+)*$') {
                Write-Output 'Compatible compiler found'
                return
            }
            if ($null -ne $found.compiler.version) { throw 'Invalid compiler version' }
        }
    }
    if ($CompilerTool) {
        Install-PortableTool $root mingw64 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.1.0posix-14.0.0-ucrt-r4/winlibs-x86_64-posix-seh-gcc-16.1.0-mingw-w64ucrt-14.0.0-r4.zip' $compilerHash
    }
}

if ($MyInvocation.InvocationName -ne '.') { Install-PortableTools @PSBoundParameters }
