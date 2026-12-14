<#
.SYNOPSIS
Makes keycode.cfg, the key remapping table that M88-Custom uses with ChangeKey.

.DESCRIPTION
keycode.cfg is 256 bytes: byte n is the Windows key code that key code n becomes.
Keys not named stay as they are. Give the keys in pairs, the key you press and then the
key M88 should see, as with M88 kai's mkkey.exe:

    .\mkkey.ps1 VK_P VK_NUMPAD8 VK_L VK_NUMPAD4 VK_OEM_1 VK_NUMPAD6 VK_OEM_2 VK_NUMPAD2

A key can be a VK_ name (VK_NUMPAD8), the same without VK_ (NUMPAD8), one letter or digit
(P, 5), or a code in hex (0x68). On a Japanese keyboard VK_OEM_1 (0xBA) is the ":" key and
VK_OEM_2 (0xBF) is "/".

Put keycode.cfg next to M88.exe, start M88 and turn on Control -> Change key, or set
ChangeKey=1 in M88.ini.

.PARAMETER Pairs
The keys, in pairs: from, to, from, to, ...

.PARAMETER Out
The file to write. The default is keycode.cfg in the current folder.

.PARAMETER Base
Start from this keycode.cfg instead of an unchanged table, so pairs can be added to it.

.PARAMETER Show
Only list what this keycode.cfg changes.

.EXAMPLE
.\mkkey.ps1 P NUMPAD8 L NUMPAD4 -Out D:\Emu\M88\keycode.cfg

.EXAMPLE
.\mkkey.ps1 -Show D:\Emu\M88\keycode.cfg
#>
param(
    [Parameter(Position = 0, ValueFromRemainingArguments = $true)][string[]]$Pairs = @(),
    [string]$Out = 'keycode.cfg',
    [string]$Base = '',
    [string]$Show = ''
)
$ErrorActionPreference = 'Stop'
trap { [Console]::Error.WriteLine("mkkey: " + $_.Exception.Message); exit 1 }

# Windows virtual-key codes, names as in WinUser.h without the VK_
$vk = [ordered]@{
    LBUTTON = 0x01; RBUTTON = 0x02; CANCEL = 0x03; MBUTTON = 0x04; XBUTTON1 = 0x05; XBUTTON2 = 0x06
    BACK = 0x08; TAB = 0x09; CLEAR = 0x0C; RETURN = 0x0D
    SHIFT = 0x10; CONTROL = 0x11; MENU = 0x12; PAUSE = 0x13; CAPITAL = 0x14
    KANA = 0x15; JUNJA = 0x17; FINAL = 0x18; KANJI = 0x19
    ESCAPE = 0x1B; CONVERT = 0x1C; NONCONVERT = 0x1D; ACCEPT = 0x1E; MODECHANGE = 0x1F
    SPACE = 0x20; PRIOR = 0x21; NEXT = 0x22; END = 0x23; HOME = 0x24
    LEFT = 0x25; UP = 0x26; RIGHT = 0x27; DOWN = 0x28
    SELECT = 0x29; PRINT = 0x2A; EXECUTE = 0x2B; SNAPSHOT = 0x2C; INSERT = 0x2D; DELETE = 0x2E; HELP = 0x2F
    LWIN = 0x5B; RWIN = 0x5C; APPS = 0x5D; SLEEP = 0x5F
    MULTIPLY = 0x6A; ADD = 0x6B; SEPARATOR = 0x6C; SUBTRACT = 0x6D; DECIMAL = 0x6E; DIVIDE = 0x6F
    NUMLOCK = 0x90; SCROLL = 0x91; OEM_NEC_EQUAL = 0x92
    LSHIFT = 0xA0; RSHIFT = 0xA1; LCONTROL = 0xA2; RCONTROL = 0xA3; LMENU = 0xA4; RMENU = 0xA5
    OEM_1 = 0xBA; OEM_PLUS = 0xBB; OEM_COMMA = 0xBC; OEM_MINUS = 0xBD; OEM_PERIOD = 0xBE; OEM_2 = 0xBF; OEM_3 = 0xC0
    OEM_4 = 0xDB; OEM_5 = 0xDC; OEM_6 = 0xDD; OEM_7 = 0xDE; OEM_8 = 0xDF; OEM_102 = 0xE2
    OEM_ATTN = 0xF0; OEM_FINISH = 0xF1; OEM_COPY = 0xF2; OEM_AUTO = 0xF3; OEM_ENLW = 0xF4; OEM_BACKTAB = 0xF5
}
for ($i = 0; $i -le 9; $i++) { $vk["$i"] = 0x30 + $i; $vk["NUMPAD$i"] = 0x60 + $i }
for ($i = 0; $i -lt 26; $i++) { $vk[[string][char](65 + $i)] = 65 + $i }
for ($i = 1; $i -le 24; $i++) { $vk["F$i"] = 0x6F + $i }

$names = @{}
foreach ($k in $vk.Keys) { if (-not $names.ContainsKey($vk[$k])) { $names[$vk[$k]] = $k } }
function Get-Name([int]$code) {
    if ($names.ContainsKey($code)) {
        $n = $names[$code]
        if ($n.Length -eq 1) { return $n }
        return "VK_$n"
    }
    '0x{0:X2}' -f $code
}

function Get-Code([string]$s) {
    $t = $s.Trim().ToUpper()
    if ($t -match '^VK_(.+)$') { $t = $Matches[1] }
    if ($vk.Contains($t)) { return [int]$vk[$t] }
    if ($s -match '^0[xX]([0-9A-Fa-f]{1,2})$') { return [Convert]::ToInt32($Matches[1], 16) }
    throw "Unknown key '$s'. Use a VK_ name such as VK_NUMPAD8, a letter or digit, or a hex code such as 0x68."
}

function Read-Table([string]$path) {
    $b = [IO.File]::ReadAllBytes((Resolve-Path $path))
    if ($b.Length -ne 256) { throw "$path is $($b.Length) bytes; a keycode.cfg is 256 bytes." }
    $b
}

function Show-Table([byte[]]$t) {
    $n = 0
    for ($i = 0; $i -lt 256; $i++) {
        if ($t[$i] -ne $i) { '{0,-16} -> {1}' -f (Get-Name $i), (Get-Name $t[$i]); $n++ }
    }
    if (-not $n) { 'No keys are changed.' }
}

if ($Show) { Show-Table (Read-Table $Show); return }

if (-not $Pairs.Count) { Get-Help $MyInvocation.MyCommand.Path; return }
if ($Pairs.Count % 2) { throw "The keys go in pairs (from, to); '$($Pairs[-1])' has no partner." }

if ($Base) { $table = Read-Table $Base }
else { $table = [byte[]](0..255) }
for ($i = 0; $i -lt $Pairs.Count; $i += 2) {
    $table[(Get-Code $Pairs[$i])] = [byte](Get-Code $Pairs[$i + 1])
}

$path = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
[IO.File]::WriteAllBytes($path, $table)
"Wrote $path"
Show-Table $table
