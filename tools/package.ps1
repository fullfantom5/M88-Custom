# Builds the release files in dist\:
#   M88-Custom-<version>.zip         the program, its documents and the licences
#   M88-Custom-<version>-source.zip  the source code of the current commit
#   M88-Custom-<version>.pdb         kept for reading crash dumps, not for publishing
#
#   .\tools\package.ps1 [-NoBuild]
#
# Only the files listed below go in, so BIOS files, settings, saves and other people's add-ons can't.
param([switch]$NoBuild, [string]$GameDb = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dist = Join-Path $root 'dist'
$utf8 = New-Object Text.UTF8Encoding($false)

$v = [regex]::Match([IO.File]::ReadAllText("$root\src\win32\version.h"), 'CUSTOM_VER_STRING\s+"([^"]+)"').Groups[1].Value
if (!$v) { throw 'no CUSTOM_VER_STRING in version.h' }
if (![IO.File]::ReadAllText("$root\CHANGELOG.md").Contains("## $v ")) { throw "CHANGELOG.md has no section for $v" }
if (!$GameDb) { throw 'give the game database with -GameDb <path of gamedb.json>' }
if (git -C $root status --porcelain) { throw 'uncommitted changes: the source zip would not match the program' }

if (!$NoBuild) {
	$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
	& $msbuild "$root\M88_2022.sln" -t:Rebuild -p:Configuration=Release -p:Platform=Win32 -m -nologo -v:quiet
	if ($LASTEXITCODE) { throw 'the build failed' }
}

# path in the zip -> file
$files = [ordered]@{
	'M88.exe'    = 'build\Release\M88.exe'
	'cdif.m88'   = 'build\Release\cdif.m88'
	'gamedb.json' = $GameDb
	'licenses\fmgen.txt'    = 'src\devices\readme.txt'
	'licenses\lzma-sdk.txt' = 'src\third_party\lzma\lzma-sdk.txt'
}
foreach ($f in 'README.md', 'README.ja.md', 'CHANGELOG.md', 'CHANGES-CUSTOM.md', 'README_M88gn.md', 'README_M88g.md',
	'README_RuRuRu.md', 'readme.txt', 'HISTORY.TXT', 'docs\requirements.md', 'docs\api.md', 'docs\api.yaml', 'docs\debugger.md') { $files[$f] = $f }
foreach ($f in Get-ChildItem "$root\docs\images" -File) { $files["docs\images\$($f.Name)"] = "docs\images\$($f.Name)" }

$name = "M88-Custom-$v"
$stage = Join-Path $dist 'M88-Custom'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
foreach ($k in $files.Keys) {
	$src = $files[$k]
	if (![IO.Path]::IsPathRooted($src)) { $src = Join-Path $root $src }
	$dst = Join-Path $stage $k
	[void](New-Item -ItemType Directory -Force (Split-Path $dst))
	if ($k -like '*.md') {
		# fmgen's terms are in licenses\ here; no notes to ourselves; CRLF for Notepad
		$t = [IO.File]::ReadAllText($src).Replace('src/devices/readme.txt', 'licenses/fmgen.txt')
		$t = [regex]::Replace($t, '(?s)<!--.*?-->\r?\n(\r?\n)?', '')
		[IO.File]::WriteAllText($dst, ($t -replace '\r?\n', "`r`n"), $utf8)
	}
	else { Copy-Item -LiteralPath $src $dst }
}

# librashader.h's notice (MIT)
$h = [IO.File]::ReadAllText("$root\src\third_party\librashader\librashader.h")
[IO.File]::WriteAllText("$stage\licenses\librashader-header.txt", ($h.Substring(0, $h.IndexOf('*/')).Replace('/*', '').Trim() -replace '\r?\n', "`r`n") + "`r`n", $utf8)

# every link between the documents has to lead to a file in the zip
foreach ($f in Get-ChildItem $stage -Recurse -Filter *.md) {
	foreach ($m in [regex]::Matches([IO.File]::ReadAllText($f.FullName), '\]\(([^)#]+)(#[^)]*)?\)')) {
		$l = $m.Groups[1].Value
		if ($l -notmatch '^https?:' -and !(Test-Path -LiteralPath (Join-Path $f.DirectoryName $l))) { throw "$($f.Name): no $l in the zip" }
	}
}

Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$zip = "$dist\$name.zip"
if (Test-Path $zip) { Remove-Item $zip }
$z = [IO.Compression.ZipFile]::Open($zip, 'Create')
foreach ($f in Get-ChildItem $stage -Recurse -File) {
	$e = 'M88-Custom/' + $f.FullName.Substring($stage.Length + 1).Replace('\', '/')		# (PowerShell 5.1 would write \)
	[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, $f.FullName, $e, 'Optimal')
}
$z.Dispose()
Remove-Item $stage -Recurse -Force

git -C $root archive --format=zip "--prefix=$name-source/" -o "$dist\$name-source.zip" HEAD
if ($LASTEXITCODE) { throw 'git archive failed' }
Copy-Item "$root\build\Release\M88.pdb" "$dist\$name.pdb"
Get-ChildItem $dist -Filter "$name*" | ForEach-Object { '{0,10:N0} KB  {1}  {2}' -f ($_.Length / 1KB), (Get-FileHash $_.FullName).Hash, $_.Name }
