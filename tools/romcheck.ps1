<#
  romcheck.ps1: check PC-8801 ROM files against the dumps MAME lists (CRC32 and SHA-1).

  Usage:
    .\tools\romcheck.ps1 -Path <folder> [-Recurse]

  Every *.rom file is checked whole, and also in the pieces M88 reads from it:
    PC88.ROM  -> N88 (0000), N80 last 8 KB (8000), N88_0-3 (C000), DISK (14000), N80 first 24 KB (16000)
    DISK.ROM  -> first 2 KB too (the chip is 2 KB; many dumps are 8 KB)
    FONT.ROM  -> first 2 KB (M88 reads 2 KB)
    KANJI1    -> the text font at 1000h (2 KB)
    FONT80SR  -> font80sr (0000, 4 KB), fonthira (1000), fontkata (1800)
  A piece matches when its CRC32 and SHA-1 both match a MAME entry.

  The reference list is MAME's src/mame/nec/pc8801.cpp and src/devices/bus/nec_fdd/pc80s31k.cpp
  (BSD-3-Clause), read 2026-12-07, and src/mame/nec/pc8001.cpp (PC-8001, mkII, mkII SR), read
  2026-12-08. MAME has no dumps for the FH, FE, FE2 or mkII TR.
  Note: MAME's mkII set is a partial dump; its kanji ROM is borrowed from other models.
#>
param(
    [Parameter(Mandatory)] [string]$Path,
    [switch]$Recurse
)

$ErrorActionPreference = 'Stop'

# model(s) | part | size | crc32 | sha1      (parts with the same data are listed once, with every model)
$known = @'
8801|N80 1.2|8000|5cb8b584|063609dd518c124a4fc9ba35d1bae35771666a34
8801|N88 1.0 (V1)|8000|ffd68be0|3518193b8207bdebf22c1380c2db8c554baff329
8801|N88_0|2000|61984bab|d1ae642aed4f0584eeb81ff50180db694e5101d4
8801|FONT|800|56653188|84b90f69671d4b72e8f219e1fe7cd667e976cf7f
mkII|N80 1.4|8000|91d84b1a|d8a1abb0df75936b3fc9d226ccdb664a9070ffb1
mkII|N88 1.3 (V1)|8000|f35169eb|ef1f067f819781d9fb2713836d195866f0f81501
mkII|N88_0|2000|5eb7a8d0|95a70af83b0637a5a0f05e31fb0452bb2cb68055
SR, FR|N80 1.5|8000|27e1857d|5b922ed9de07d2a729bdf1da7b57c50ddf08809a
SR|N88 2.0 V2 / 1.4 V1|8000|a0fc0473|3b31fc68fa7f47b21c1a1cb027b86b9e87afbfff
SR, FR, MR|N88_0|2000|710a63ec|d239c26ad7ac5efac6e947b0e9549b1534aa970d
SR|N88_1|2000|c0bd2aa6|8528eef7946edf6501a6ccb1f416b60c64efac7c
SR|N88_2|2000|af2b6efa|b7c8bcea219b77d9cc3ee0efafe343cc307425d1
SR|N88_3|2000|7713c519|efce0b51cab9f0da6cf68507757f1245a2867a72
FR|N88 2.1 V2 / 1.5 V1|8000|b9daf1aa|696a480232bcf8c827c7aeea8329db5c44420d2a
FR, MR|N88_1|2000|e3e78a37|85ecd287fe72b56e54c8b01ea7492ca4a69a7470
FR|N88_2|2000|98c3a7b2|fc4980762d3caa56964d0ae583424756f511d186
FR, MR|N88_3|2000|0ca08abd|a5a42d0b7caa84c3bc6e337c9f37874d82f9c14b
MR|N80 1.8|8000|f074b515|ebe9cf4cf57f1602c887f609a728267f8d953dce
MR|N88 2.2 V2 / 1.7 V1|8000|69caa38e|3c64090237152ee77c76e04d6f36bad7297bea93
MR|N88_2|2000|11176e0b|f13f14f3d62df61498a23f7eb624e1a646caea45
MH, FA, MA, MA2, MC|N80 1.8|8000|8a2a1e17|06dae1db384aa29d81c5b6ed587877e7128fcb35
MH|N88 2.3 V2 / 1.8 V1|8000|64c5d162|3e0aac76fb5d7edc99df26fa9f365fd991742a5d
MH|N88_0|2000|deb384fb|5f38cafa8aab16338038c82267800446fd082e79
MH, FA, MA, MA2, MC|N88_1|2000|7ad5d943|4ae4d37409ff99411a623da9f6a44192170a854e
MH|N88_2|2000|6aa6b6d8|2a077ab444a4fd1470cafb06fd3a0f45420c39cc
MH, FA, MA, MA2, MC|N88_3|2000|692cbcd8|af452aed79b072c4d17985830b7c5dca64d4b412
FA, MA|N88 2.3 V2 / 1.9 V1|8000|73573432|9b1346d44044eeea921c4cce69b5dc49dbc0b7e9
FA, MA, MA2, MC|N88_0|2000|a72697d7|5aedbc5916d67ef28767a2b942864765eea81bb8
FA, MA|N88_2|2000|6aee9a4e|e94278682ef9e9bbb82201f72c50382748dcea2a
MA2|N88 2.3 V2 / 1.91 V1|8000|ae1a6ebc|e53d628638f663099234e07837ffb1b0f86d480d
MA2, MC|N88_2|2000|1d6277b6|dd9c3e50169b75bb707ef648f20d352e6a8bcfe4
MC|N88 2.3 V2 / 1.93 V1|8000|356d5719|5d9ba80d593a5119f52aae1ccd61a1457b4a89a1
all|KANJI1|20000|6178bd43|82e11a177af6a5091dd67f50a2f4bafda84d6556
SR (not stock)|KANJI2|20000|154803cc|7e6591cd465cbb35d6d3446c5a83b46d30fafe95
MR, MH, FA, MA, MA2, MC|KANJI2|20000|376eb677|bcf96584e2ba362218b813be51ea21573d1a2a78
MA|JISYO|80000|a6108f4d|3665db538598abb45d9dfe636423e6728a812b12
MA2|JISYO|80000|856459af|06241085fc1d62d4b2968ad9cdbdadc1e7d7990a
MC|JISYO|80000|bd6eb062|deef0cc2a9734ba891a6d6c022aa70ffc66f783e
MC|CDBIOS|10000|5c230221|6394a8a23f44ea35fcfc3e974cf940bc8f84d62a
PC-80S31 (8801-FR era)|DISK (2 KB)|800|2158d307|bb7103a0818850a039c67ff666a31ce49a8d516f
FR (PC-80S31)|DISK (2 KB)|800|2163b304|80da2dee49d4307f00895a129a5cfeff00cf5321
MA, MH (PC-80S31K)|DISK (8 KB)|2000|a222ecf0|79e9c0786a14142f7a83690bf41fb4f60c5c1004
MR (PC-80S31K)|DISK (8 KB)|2000|2447516b|1492116f15c426f9796dc2bb6fcccf2656c0ca75
PC-8001 (MAME: bad dump)|N-BASIC 1.01|6000|a2cc9f22|6d2d838de7fea20ddf6601660d0525d5b17bf8a3
PC-8001 (MAME: bad dump)|N-BASIC 1.02|6000|ed01ca3f|b34a98941499d5baf79e7c0e5578b81dbede4a58
PC-8001 (MAME: bad dump)|N-BASIC 1.10|6000|1e02d93f|4603cdb7a3833e7feb257b29d8052c872369e713
PC-8001mkII|N80_2: N-BASIC 1.3 / N80-BASIC 1.0|8000|03cce7b6|c12d34e42021110930fed45a8af98db52136f1fb
PC-8001mkII SR|N80_2: N-BASIC 1.6 / N80-BASIC 1.2|8000|dcb71282|e8db5dc5eae11da14e48656d324874e59f2e3844
PC-8001mkII SR (MAME: bad dump)|N80_3: N80SR-BASIC 1.0|a000|d99ef247|9bfa5009d703cd31caa734d932d2a847d74cbfa6
PC-8001mkII SR|FONT80SR (katakana + hiragana)|1000|784c0b17|565dc8e5e46b1633cb434d12b4d8b3a662546b33
PC-8001mkII SR|hiragana font|800|fe7059d5|10c5f85adcce540cbd0a11352e2c38a84c989a26
'@ -split "`r?`n" | Where-Object { $_ } | ForEach-Object {
    $f = $_ -split '\|'
    [pscustomobject]@{ Models = $f[0]; Part = $f[1]; Size = [Convert]::ToInt32($f[2], 16); Crc = $f[3]; Sha1 = $f[4] }
}

if (-not ('RomCrc' -as [type])) {
    Add-Type @'
public static class RomCrc {
    static uint[] table;
    public static uint Crc32(byte[] b, int off, int len) {
        if (table == null) {
            table = new uint[256];
            for (uint i = 0; i < 256; i++) {
                uint c = i;
                for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                table[i] = c;
            }
        }
        uint crc = 0xFFFFFFFFu;
        for (int i = off; i < off + len; i++) crc = table[(crc ^ b[i]) & 0xFF] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFFu;
    }
}
'@
}
$sha = [Security.Cryptography.SHA1]::Create()

function Check-Piece([byte[]]$data, [int]$off, [int]$len, [string]$label) {
    if ($off + $len -gt $data.Length) { return }
    $crc = '{0:x8}' -f [RomCrc]::Crc32($data, $off, $len)
    $h = ($sha.ComputeHash($data, $off, $len) | ForEach-Object { $_.ToString('x2') }) -join ''
    $hit = $known | Where-Object { $_.Crc -eq $crc -and $_.Sha1 -eq $h }
    $crcOnly = $known | Where-Object { $_.Crc -eq $crc -and $_.Sha1 -ne $h }
    if ($hit) { $res = ($hit | ForEach-Object { "$($_.Part) [$($_.Models)]" }) -join '; ' }
    elseif ($crcOnly) { $res = 'CRC matches ' + ($crcOnly[0].Part) + ' but SHA-1 does not' }
    elseif (($data[$off..($off + $len - 1)] | Where-Object { $_ -ne 0xFF } | Select-Object -First 1) -eq $null) { $res = '(all FF)' }
    else { $res = 'no match in MAME' }
    [pscustomobject]@{ Piece = $label; CRC32 = $crc; Result = $res }
}

$files = Get-ChildItem -LiteralPath $Path -Filter *.rom -File -Recurse:$Recurse | Sort-Object DirectoryName, Name
foreach ($fi in $files) {
    $d = [IO.File]::ReadAllBytes($fi.FullName)
    $rows = @()
    $rows += Check-Piece $d 0 $d.Length 'whole file'
    $n = $fi.Name.ToUpper()
    if ($n -eq 'PC88.ROM') {
        $rows += Check-Piece $d 0x0000 0x8000 '  N88 (0000)'
        $rows += Check-Piece $d 0xC000 0x2000 '  N88_0 (C000)'
        $rows += Check-Piece $d 0xE000 0x2000 '  N88_1 (E000)'
        $rows += Check-Piece $d 0x10000 0x2000 '  N88_2 (10000)'
        $rows += Check-Piece $d 0x12000 0x2000 '  N88_3 (12000)'
        $rows += Check-Piece $d 0x14000 0x2000 '  DISK 8 KB (14000)'
        $rows += Check-Piece $d 0x14000 0x800 '  DISK 2 KB (14000)'
        # N80 is split in PC88.ROM: the first 24 KB at 16000, the last 8 KB at 8000
        if ($d.Length -ge 0x1C000) {
            $n80 = New-Object byte[] 0x8000
            [Array]::Copy($d, 0x16000, $n80, 0, 0x6000)
            [Array]::Copy($d, 0x8000, $n80, 0x6000, 0x2000)
            $rows += Check-Piece $n80 0 0x8000 '  N80 (16000 + 8000)'
        }
    }
    elseif ($n -like '*DISK*.ROM' -and $d.Length -gt 0x800) { $rows += Check-Piece $d 0 0x800 '  first 2 KB' }
    elseif ($n -eq 'FONT80SR.ROM' -and $d.Length -ge 0x2000) {
        # M88's FONT80SR.ROM (J80's layout): MAME's font80sr (4 KB), fonthira, fontkata (= FONT)
        $rows += Check-Piece $d 0x0000 0x1000 '  font80sr (0000)'
        $rows += Check-Piece $d 0x1000 0x800 '  fonthira (1000)'
        $rows += Check-Piece $d 0x1800 0x800 '  fontkata (1800)'
    }
    elseif ($n -like '*FONT*.ROM' -and $d.Length -gt 0x800) { $rows += Check-Piece $d 0 0x800 '  first 2 KB' }
    elseif ($n -like '*KANJI1*.ROM' -and $d.Length -ge 0x1800) { $rows += Check-Piece $d 0x1000 0x800 '  font at 1000h' }
    "{0}  ({1:N0} bytes)" -f $fi.FullName, $d.Length
    $rows | Format-Table -AutoSize -HideTableHeaders | Out-String -Width 220 | ForEach-Object { $_.TrimEnd() }
    ''
}
if (-not $files) { "no .rom files in $Path" }
