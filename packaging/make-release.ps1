# Prepares the files of a release in the folder dist: both archives and SHA256SUMS.txt, and writes the
# version, addresses and checksums to the package manifests in packaging\scoop and packaging\winget.
# Nothing is sent anywhere. The program updates itself from these files, so do not rename them.
#
#   packaging\make-release.ps1 [-Build]     -Build rebuilds the program first
param([switch] $Build)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
Set-Location $root

function Get-Match([string] $file, [string] $pattern) {
	# Latin-1 keeps every byte, whatever the encoding of the file is
	$text = [IO.File]::ReadAllText((Join-Path $root $file), [Text.Encoding]::GetEncoding(28591))
	if ($text -notmatch $pattern) { throw "$file has no version in the expected place" }
	$Matches[1]
}

# The same version must be everywhere
$version = (Get-Match 'WinDjView.rc' 'FILEVERSION\s+(\d+,\s*\d+,\s*\d+)') -replace ',\s*', '.'
$others = [ordered] @{
	'WinDjView.rc (text)'  = Get-Match 'WinDjView.rc' 'IDS_CURRENT_VERSION\s+"([\d.]+)"'
	'WinDjViewRU.rc'       = (Get-Match 'Languages\Russian\WinDjViewRU.rc' 'FILEVERSION\s+(\d+,\s*\d+,\s*\d+)') -replace ',\s*', '.'
	'README.md'            = Get-Match 'README.md' 'WinDjView Extended (\d[\d.]*\d)'
	'changes.txt'          = Get-Match 'changes.txt' '-{10,}\s+[^\r\n]*? (\d[\d.]*\d) \('
}
foreach ($name in $others.Keys) {
	if ($others[$name] -ne $version) { throw "$name has the version $($others[$name]), but WinDjView.rc has $version" }
}

if ($Build) {
	foreach ($arch in 'x86', 'x64') {
		cmd /c ".\build.cmd $arch rebuild"
		if ($LASTEXITCODE) { throw "build.cmd $arch has failed" }
	}
}

$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
$hashes = @{}
$sums = foreach ($arch in 'x64', 'x86') {
	$exe = Join-Path $root ($arch -eq 'x64' ? 'Release_x64\WinDjView.exe' : 'Release\WinDjView.exe')
	$info = (Get-Item $exe).VersionInfo
	$found = '{0}.{1}.{2}' -f $info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart
	if ($found -ne $version) { throw "$exe has the version $found, not $version; build it again" }

	$bytes = [IO.File]::ReadAllBytes($exe)
	$machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 4)
	if ($machine -ne ($arch -eq 'x64' ? 0x8664 : 0x14C)) { throw "$exe is not a program for $arch" }

	$zip = Join-Path $dist "WinDjView-Extended-$version-$arch.zip"
	Remove-Item $zip -ErrorAction Ignore
	Compress-Archive -Path $exe, 'README.md', 'LICENSE', 'changes.txt' -DestinationPath $zip -CompressionLevel Optimal
	$hashes[$arch] = (Get-FileHash $zip -Algorithm SHA256).Hash
	'{0}  {1}' -f $hashes[$arch].ToLower(), (Split-Path $zip -Leaf)
}
[IO.File]::WriteAllText((Join-Path $dist 'SHA256SUMS.txt'), ($sums -join "`n") + "`n")

function Update-Manifest([string] $file, [scriptblock] $change) {
	$path = Join-Path $PSScriptRoot $file
	[IO.File]::WriteAllText($path, (& $change ([IO.File]::ReadAllText($path))))
}

# The checksum follows the address of the same archive
$hashOf = { param($m) $m.Groups[1].Value + $hashes[$m.Groups[2].Value] }
Update-Manifest 'scoop\windjview-extended.json' {
	param($text)
	$text = $text -replace '("version": ")[^"]+', "`${1}$version"
	$text = $text -replace '(?<=/download/v)\d[\d.]*(?=/WinDjView-Extended-)|(?<=WinDjView-Extended-)\d[\d.]*(?=-x)', $version
	[regex]::Replace($text, '(-(x64|x86)\.zip",\s+"hash": ")[0-9a-fA-F]*', { param($m) $m.Groups[1].Value + $hashes[$m.Groups[2].Value].ToLower() })
}
foreach ($file in Get-ChildItem (Join-Path $PSScriptRoot 'winget') -Filter *.yaml) {
	Update-Manifest "winget\$($file.Name)" {
		param($text)
		$text = $text -replace '(?m)^(PackageVersion: ).*$', "`${1}$version"
		$text = $text -replace '(?m)^(ReleaseDate: ).*$', "`${1}$(Get-Date -Format yyyy-MM-dd)"
		$text = $text -replace '(?<=/download/v)\d[\d.]*(?=/)|(?<=WinDjView-Extended-)\d[\d.]*(?=-x)|(?<=/releases/tag/v)\d[\d.]*', $version
		[regex]::Replace($text, '(-(x64|x86)\.zip\s+InstallerSha256: )[0-9a-fA-F]*', $hashOf)
	}
}

$sums
"Ready: $dist"
