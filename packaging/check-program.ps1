# Starts WinDjView.exe with a document and checks that its window appears and that it closes by itself.
# Used by the workflows in .github/workflows. The settings stay in a temporary folder.
param(
	[Parameter(Mandatory)] [string] $Program,
	[Parameter(Mandatory)] [string] $Document,
	[string] $Version  # Expected version, any if it is empty
)
$ErrorActionPreference = 'Stop'

$folder = Join-Path ([IO.Path]::GetTempPath()) ('windjview-' + [guid]::NewGuid())
New-Item -ItemType Directory $folder | Out-Null
$process = $null
try {
	$exe = Join-Path $folder 'WinDjView.exe'
	Copy-Item $Program $exe
	Copy-Item $Document (Join-Path $folder 'document.djvu')
	$info = (Get-Item $exe).VersionInfo
	$found = '{0}.{1}.{2}' -f $info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart
	if ($Version -and $found -ne $Version) { throw "the version of the program is $found instead of $Version" }

	# Without the version the program shows its "About" window at the first start
	Set-Content (Join-Path $folder 'WinDjView.ini') "[Settings]`r`nversion=$found`r`ncheck-updates=0`r`n" -NoNewline

	$process = Start-Process $exe -ArgumentList "`"$folder\document.djvu`"" -PassThru
	for ($i = 0; $i -lt 150 -and $process.MainWindowTitle -notlike 'document*'; ++$i) {
		if ($process.HasExited) { throw "the program has exited with the code $($process.ExitCode)" }
		Start-Sleep -Milliseconds 200
		$process.Refresh()
	}
	if ($process.MainWindowTitle -notlike 'document*') { throw "no window with the document, the title is '$($process.MainWindowTitle)'" }

	[void] $process.CloseMainWindow()
	if (!$process.WaitForExit(15000)) { throw 'the program does not close' }
	if ($process.ExitCode -ne 0) { throw "the program has exited with the code $($process.ExitCode)" }
	"OK: $Program $found"
}
finally {
	if ($process -and !$process.HasExited) { $process.Kill(); $process.WaitForExit() }
	Remove-Item $folder -Recurse -Force
}
