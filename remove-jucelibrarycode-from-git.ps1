[CmdletBinding(SupportsShouldProcess = $true)]
param()

$ErrorActionPreference = 'Stop'

$repoRoot = (& git -C $PSScriptRoot rev-parse --show-toplevel).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($repoRoot)) {
    throw "Could not find a Git repository at or above $PSScriptRoot"
}

$sourceRoot = Join-Path $repoRoot 'Source'
$gitIgnorePath = Join-Path $repoRoot '.gitignore'
$ignoreRule = '**/JuceLibraryCode/'

if (-not (Test-Path -LiteralPath $sourceRoot -PathType Container)) {
    throw "Source directory was not found: $sourceRoot"
}
if (-not (Test-Path -LiteralPath $gitIgnorePath -PathType Leaf)) {
    throw "Git ignore file was not found: $gitIgnorePath"
}

$trackedDirectories = [System.Collections.Generic.List[string]]::new()
$localDirectories = [System.Collections.Generic.List[string]]::new()
foreach ($project in Get-ChildItem -LiteralPath $sourceRoot -Directory) {
    $juceLibraryCode = Join-Path $project.FullName 'JuceLibraryCode'
    if (-not (Test-Path -LiteralPath $juceLibraryCode -PathType Container)) {
        continue
    }

    $localDirectories.Add($juceLibraryCode)
    $repoRelativePath = "Source/$($project.Name)/JuceLibraryCode"
    $trackedFiles = @(& git -C $repoRoot ls-files -- $repoRelativePath)
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to check tracked files under $repoRelativePath"
    }
    if ($trackedFiles.Count -gt 0) {
        $trackedDirectories.Add($repoRelativePath)
    }
}

$ignoreContents = [System.IO.File]::ReadAllText($gitIgnorePath)
$hasIgnoreRule = @($ignoreContents -split "\r?\n") -contains $ignoreRule
$description = 'Untrack Projucer-generated JuceLibraryCode folders and ignore them'

if ($PSCmdlet.ShouldProcess($repoRoot, $description)) {
    if ($trackedDirectories.Count -gt 0) {
        & git -C $repoRoot rm -r --cached -- $trackedDirectories.ToArray()
        if ($LASTEXITCODE -ne 0) {
            throw 'Git failed to remove JuceLibraryCode files from the index.'
        }
    }
    else {
        Write-Host 'No tracked JuceLibraryCode files were found.'
    }

    if (-not $hasIgnoreRule) {
        $separator = if ($ignoreContents.Length -gt 0 -and
            -not $ignoreContents.EndsWith("`n") -and
            -not $ignoreContents.EndsWith("`r")) {
            [Environment]::NewLine
        }
        else {
            ''
        }

        [System.IO.File]::AppendAllText(
            $gitIgnorePath,
            $separator + $ignoreRule + [Environment]::NewLine,
            [System.Text.UTF8Encoding]::new($false))
    }
    else {
        Write-Host "The .gitignore rule already exists: $ignoreRule"
    }

    & git -C $repoRoot add -- .gitignore
    if ($LASTEXITCODE -ne 0) {
        throw 'Git failed to stage .gitignore.'
    }

    foreach ($juceLibraryCode in $localDirectories) {
        if (-not (Test-Path -LiteralPath $juceLibraryCode -PathType Container)) {
            throw "A local JuceLibraryCode folder is missing: $juceLibraryCode"
        }
    }

    Write-Host 'JuceLibraryCode files are staged for removal from Git; local folders remain.'
    Write-Host 'The .gitignore rule is staged. Review the changes with: git status --short'
}
