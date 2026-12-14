# Makes the public repository in dist\public: one commit with the files of the current commit, and
# nothing of this repository's history. What .gitattributes marks export-ignore stays out.
# It has no remote, so nothing is published.
#
#   .\tools\public-repo.ps1 [-Name <author>] [-Email <address>]
#
# It stops if this repository's own git name or email is found anywhere in the new one.
param([string]$Name = 'M88-Custom', [string]$Email = 'noreply@example.invalid')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$pub = Join-Path $root 'dist\public'

$v = [regex]::Match([IO.File]::ReadAllText("$root\src\win32\version.h"), 'CUSTOM_VER_STRING\s+"([^"]+)"').Groups[1].Value
if (!$v) { throw 'no CUSTOM_VER_STRING in version.h' }
if (git -C $root status --porcelain) { throw 'uncommitted changes' }
$own = @((git -C $root config user.name), (git -C $root config user.email)) | Where-Object { $_ }
if ($own -contains $Name -or $own -contains $Email) { throw 'the public name and email have to be other ones' }

if (Test-Path $pub) { Remove-Item $pub -Recurse -Force }
[void](New-Item -ItemType Directory $pub)
# the files byte for byte as they are stored, without line ending changes
git -C $root -c core.autocrlf=false archive --format=tar -o "$pub.tar" HEAD
if ($LASTEXITCODE) { throw 'git archive failed' }
& "$env:SystemRoot\System32\tar.exe" -xf "$pub.tar" -C $pub
if ($LASTEXITCODE) { throw 'tar failed' }
Remove-Item "$pub.tar"

git -C $pub init -q -b main
git -C $pub config core.autocrlf false
git -C $pub config user.name $Name
git -C $pub config user.email $Email
git -C $pub add -A -f
$now = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss') + '+0000'		# (UTC: no time zone in the commit)
$env:GIT_AUTHOR_DATE = $now; $env:GIT_COMMITTER_DATE = $now
git -C $pub commit -q -m "M88-Custom $v"
$failed = $LASTEXITCODE
Remove-Item Env:GIT_AUTHOR_DATE, Env:GIT_COMMITTER_DATE
if ($failed) { throw 'git commit failed' }

# every blob has to be the stored one, and only the files left out may be missing
$here = git -C $root ls-tree -r HEAD
$there = git -C $pub ls-tree -r HEAD
$diff = Compare-Object $here $there
if ($diff | Where-Object SideIndicator -eq '=>') { throw 'a file differs from this repository' }
'left out:'; $diff | ForEach-Object { '  ' + ($_.InputObject -split "`t")[1] }

foreach ($s in $own) {
	if (git -C $pub log --all --format='%an%ae%cn%ce%B' | Select-String -SimpleMatch $s) { throw 'own name or email in the commit' }
	if (git -C $pub grep -a -i -l -F -e $s HEAD) { throw 'own name or email in a file' }
	if (Get-ChildItem "$pub\.git" -Recurse -File -Force | Select-String -SimpleMatch $s -List) { throw 'own name or email in .git' }
}
"$pub"
git -C $pub log --format='%h  %an <%ae>  %ad  %s'
"$(@($there).Count) files, $(git -C $pub rev-list --all --count) commit, remotes: $(@(git -C $pub remote).Count)"
