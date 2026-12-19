# Produce a clean zip directly from an allowlist. Never package the simulation host.
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    & .\build.cmd test
    if ($LASTEXITCODE -ne 0) { throw 'Build or simulation checks failed' }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $dest = New-Item -ItemType Directory -Force -Path 'dist'
    $zip = Join-Path $dest.FullName 'Daypack-v0.1.1.zip'
    $files = [ordered]@{
        'mods/Daypack.asi' = 'build/Daypack.asi'
        'docs/Daypack.ini' = 'Daypack.ini'
        'README.md' = 'README.md'
        'licenses/DeepPockets-LICENSE.txt' = 'notices/DeepPockets-LICENSE.txt'
        'licenses/Kerosene-LICENSE.txt' = 'notices/Kerosene-LICENSE.txt'
        'licenses/ViceHook-LICENSE.txt' = 'notices/ViceHook-LICENSE.txt'
        'licenses/ViceHook-NOTICE.md' = 'notices/ViceHook-NOTICE.md'
    }
    $temp = [System.IO.Path]::ChangeExtension($zip, 'tmp-' + [guid]::NewGuid().ToString('N'))
    $archive = [System.IO.Compression.ZipFile]::Open($temp, 'Create')
    try {
        foreach ($entry in $files.GetEnumerator()) {
            $source = Join-Path $PSScriptRoot $entry.Value
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $source, $entry.Key) | Out-Null
        }
    } finally { $archive.Dispose() }
    $check = [System.IO.Compression.ZipFile]::OpenRead($temp)
    try {
        if ($check.Entries.Count -ne $files.Count) { throw 'Unexpected zip contents' }
        foreach ($entry in $check.Entries) {
            if (!$files.Contains($entry.FullName)) { throw "Unexpected file $($entry.FullName)" }
            $stream = $entry.Open()
            try { $actual = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
            finally { $stream.Dispose() }
            $expected = (Get-FileHash -LiteralPath $files[$entry.FullName] -Algorithm SHA256).Hash
            if ($actual -ne $expected) { throw "Hash mismatch for $($entry.FullName)" }
        }
    } finally { $check.Dispose() }
    Move-Item -LiteralPath $temp -Destination $zip -Force
    $digest = Get-FileHash -LiteralPath $zip -Algorithm SHA256
    $line = $digest.Hash.ToLowerInvariant() + '  ' + [System.IO.Path]::GetFileName($zip)
    Set-Content -LiteralPath "$zip.sha256" -Value $line -Encoding ascii
    $digest | Format-List Path, Hash
} finally {
    Pop-Location
}
