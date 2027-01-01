# Run with Windows PowerShell 5.1. No network, user installations or real toolchains.
$ErrorActionPreference = 'Stop'
$work = Join-Path ([IO.Path]::GetTempPath()) ("TriUnit portable " + [guid]::NewGuid())
$scripts = Join-Path $work 'tools\setup'
$dest = Join-Path $work 'build\native\portable'

function Assert-Rejected([scriptblock]$Action, $Pattern) {
    try { $null = & $Action }
    catch {
        if ($_.Exception.Message -notmatch $Pattern) { throw }
        if ((Test-Path -LiteralPath $dest) -and (Get-ChildItem -LiteralPath $dest -Force)) {
            throw 'Partial installation or staging left behind'
        }
        return
    }
    throw "Expected rejection matching $Pattern"
}

function New-FixtureZip($Archive, $Entry, $Attributes = 0) {
    $zip = [IO.Compression.ZipFile]::Open($Archive, 'Create')
    try {
        $file = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, "$work\stub.exe", $Entry)
        $file.ExternalAttributes = $Attributes
    } finally { $zip.Dispose() }
    $stream = [IO.File]::OpenRead($Archive)
    try { Get-ArchiveDigest $stream } finally { $stream.Dispose() }
}

[void][IO.Directory]::CreateDirectory($scripts)
try {
    if (!(Test-Path -LiteralPath "$PSScriptRoot\portable.ps1")) { throw 'Missing portable installer' }
    Copy-Item -LiteralPath "$PSScriptRoot\portable.ps1" -Destination $scripts
    . "$scripts\portable.ps1"
    [void][IO.Compression.ZipArchive]
    if ((Get-ArchiveDigest ([IO.MemoryStream]::new())) -ne
        'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855') { throw 'SHA-256 mismatch' }
    Add-Type -OutputAssembly "$work\stub.exe" -OutputType ConsoleApplication -TypeDefinition @'
using System;
class Stub {
    static int Main(string[] args) {
        if (args[0] == "-I") args = new System.Collections.Generic.List<string>(args).GetRange(1,args.Length-1).ToArray();
        if (args.Length == 2 && args[0].EndsWith("tools\\setup\\setup.py") && args[1] == "--requirements") {
            Console.WriteLine(System.IO.File.ReadAllText(args[0]));
            return 1;
        }
        if (args[0] == "-c") {
            if (args[1].Contains("sys.executable")) Console.WriteLine(System.Reflection.Assembly.GetExecutingAssembly().Location);
            return 0;
        }
        Console.WriteLine(args[0] == "-dumpmachine" ? "x86_64-w64-mingw32" : "16.1.0");
        return 0;
    }
}
'@
    $requests = [Collections.Generic.List[string]]::new()
    Assert-Rejected { Install-PortableTools } 'Select'
    Assert-Rejected { Save-PortableArchive 'http://example.invalid/' "$work\ignored" } 'Unsafe'
    function Save-PortableArchive([uri]$Uri, $Path, $Limit) {
        if ($Uri.Scheme -ne 'https') { throw 'Unsecured download' }
        if ($Limit -ne $(if ($Uri.Host -eq 'www.python.org') { 64MB } else { 1GB })) { throw 'Missing size limit' }
        $requests.Add($Uri.Host)
        if (!$fixture) {
            Set-Content -LiteralPath $Path -Value 'partial'
            throw 'Connection lost'
        }
        Copy-Item -LiteralPath $fixture -Destination $Path
    }
    $fixture = $null
    Assert-Rejected { Install-PortableTools -CompilerTool } 'Connection lost'
    $fixture = "$work\python.zip"
    $valid = New-FixtureZip $fixture 'python.exe' 0x81a40000
    Assert-Rejected { Install-PortableTools -PythonTool } 'SHA-256'
    $fixture = "$work\escape.zip"
    $pythonHash = New-FixtureZip $fixture '..\..\escape.exe'
    Assert-Rejected { Install-PortableTools -PythonTool } 'unsafe'
    $fixture = "$work\link.zip"
    $pythonHash = New-FixtureZip $fixture 'python.exe' 0xa0000000
    Assert-Rejected { Install-PortableTools -PythonTool } 'unsafe'
    $fixture = "$work\wrong.zip"
    $compilerHash = New-FixtureZip $fixture 'other.exe'
    Assert-Rejected { Install-PortableTools -CompilerTool } 'g\+\+'
    $fixture = "$work\python.zip"
    $pythonHash = $valid
    $requests.Clear()
    Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":"15.2.0"}}'
    Install-PortableTools -PythonTool -CompilerTool
    if (($requests -join ',') -ne 'www.python.org' -or !(Test-Path -LiteralPath "$dest\python\python.exe")) {
        throw 'Failed to reuse compatible compiler'
    }
    $fixture = "$work\gcc.zip"
    $compilerHash = New-FixtureZip $fixture 'mingw64/bin/g++.exe'
    Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":15}}'
    try {
        Install-PortableTools -PythonTool -CompilerTool
        throw 'Accepted malformed report'
    } catch {
        if ($_.Exception.Message -notmatch 'Invalid compiler version') { throw }
    }
    Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":null}}'
    Install-PortableTools -PythonTool -CompilerTool
    Install-PortableTools -PythonTool
    Install-PortableTools -CompilerTool
    if (($requests -join ',') -ne 'www.python.org,github.com' -or
        !(Test-Path -LiteralPath "$dest\mingw64\bin\g++.exe") -or
        @(Get-ChildItem -LiteralPath $dest -Force).Count -ne 2) { throw 'Unexpected tools or downloads' }
    function Get-Command { return }
    function Get-RegisteredPythons { return "$dest\python\python.exe" }
    if ((Find-SetupPython) -ne "$dest\python\python.exe") { throw 'Python registered without PATH was missed' }
    function Get-RegisteredPythons { return }
    if ([IO.Path]::GetFullPath((Find-SetupPython)) -ne "$dest\python\python.exe") { throw 'Portable Python missed' }
    function Read-Host { return 'n' }
    try {
        Build-SetupLauncher
        throw 'Ignored decline'
    } catch { if ($_.Exception.Message -ne 'Installation cancelled') { throw } }
    Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":"16.1.0"}}'
    Build-SetupLauncher
    function Find-SetupPython { return $null }
    try {
        Build-SetupLauncher
        throw 'Ignored missing Python'
    } catch { if ($_.Exception.Message -ne 'Installation cancelled') { throw } }
    $approved = [Collections.Generic.List[string]]::new()
    function Read-Host { return 'y' }
    function Find-SetupPython {
        if ($approved.Contains('python')) { return "$dest\python\python.exe" }
    }
    function Install-PortableTools([switch]$PythonTool, [switch]$CompilerTool) {
        if ($PythonTool) { $approved.Add('python') }
        if ($CompilerTool) {
            $approved.Add('compiler')
            Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":"16.1.0"}}'
        }
    }
    Set-Content -LiteralPath "$scripts\setup.py" -Value '{"compiler":{"version":null}}'
    Build-SetupLauncher
    if (($approved -join ',') -ne 'python,compiler') { throw 'Missing or repeated installation' }
    if ($requests.Count -ne 2) { throw 'Unexpected download during bootstrap' }
    Write-Output 'Portable tools OK'
} finally {
    if ((Split-Path $work -Parent) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and
        (Split-Path $work -Leaf) -match '^TriUnit portable [0-9a-f-]{36}$' -and
        !((Get-Item -LiteralPath $work -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        [IO.Directory]::Delete($work, $true)
    }
}
