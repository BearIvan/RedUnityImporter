param(
    [Parameter(Mandatory = $true)]
    [string[]] $AssetPath,
    [string] $OutputDirectory
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\Docs\UdonDisassembly'
}

function Get-Utf16Bytes([string] $Text) {
    return [Text.Encoding]::Unicode.GetBytes($Text)
}

function Find-Bytes([byte[]] $Data, [byte[]] $Needle, [int] $Start = 0, [int] $End = -1) {
    if ($End -lt 0 -or $End -gt $Data.Length) { $End = $Data.Length }
    for ($Offset = [Math]::Max(0, $Start); $Offset -le $End - $Needle.Length; $Offset++) {
        $Matches = $true
        for ($Index = 0; $Index -lt $Needle.Length; $Index++) {
            if ($Data[$Offset + $Index] -ne $Needle[$Index]) { $Matches = $false; break }
        }
        if ($Matches) { return $Offset }
    }
    return -1
}

function Test-BytesAt([byte[]] $Data, [byte[]] $Needle, [int] $Offset) {
    if ($Offset -lt 0 -or $Offset + $Needle.Length -gt $Data.Length) { return $false }
    for ($Index = 0; $Index -lt $Needle.Length; $Index++) {
        if ($Data[$Offset + $Index] -ne $Needle[$Index]) { return $false }
    }
    return $true
}

function Read-U32LE([byte[]] $Data, [int] $Offset) {
    return [BitConverter]::ToUInt32($Data, $Offset)
}

function Read-I32LE([byte[]] $Data, [int] $Offset) {
    return [BitConverter]::ToInt32($Data, $Offset)
}

function Read-U32BE([byte[]] $Data, [int] $Offset) {
    return ([uint32]$Data[$Offset] -shl 24) -bor
        ([uint32]$Data[$Offset + 1] -shl 16) -bor
        ([uint32]$Data[$Offset + 2] -shl 8) -bor
        [uint32]$Data[$Offset + 3]
}

function Read-OdinString([byte[]] $Data, [int] $ValueDataOffset, [int] $RecordEnd) {
    if ($ValueDataOffset + 5 -gt $RecordEnd -or $Data[$ValueDataOffset] -ne 1) { return $null }
    $Length = Read-I32LE $Data ($ValueDataOffset + 1)
    $StringOffset = $ValueDataOffset + 5
    if ($Length -lt 0 -or $StringOffset + $Length * 2 -gt $RecordEnd) { return $null }
    return [Text.Encoding]::Unicode.GetString($Data, $StringOffset, $Length * 2)
}

function Decode-SymbolTable([byte[]] $Data, [int] $Start, [int] $End) {
    $Result = [ordered]@{}
    if ($Start -lt 0 -or $End -le $Start) { return $Result }
    $NameBytes = Get-Utf16Bytes 'Name'
    $AddressBytes = Get-Utf16Bytes 'Address'
    $Offset = $Start
    while (($Offset = Find-Bytes $Data $NameBytes $Offset $End) -ge 0) {
        $Header = $Offset + $NameBytes.Length
        if ($Header + 5 -le $End -and $Data[$Header] -eq 1) {
            $Length = Read-I32LE $Data ($Header + 1)
            $NameOffset = $Header + 5
            if ($Length -gt 0 -and $Length -le 1024 -and $NameOffset + $Length * 2 -le $End) {
                $Name = [Text.Encoding]::Unicode.GetString($Data, $NameOffset, $Length * 2)
                $RecordEnd = [Math]::Min($NameOffset + $Length * 2 + 2048, $End)
                $AddressOffset = Find-Bytes $Data $AddressBytes ($NameOffset + $Length * 2) $RecordEnd
                if ($AddressOffset -ge 0 -and $AddressOffset + $AddressBytes.Length + 4 -le $End) {
                    $Result[$Name] = [int](Read-U32LE $Data ($AddressOffset + $AddressBytes.Length))
                }
            }
        }
        $Offset++
    }
    return $Result
}

function Get-TypeName([byte[]] $Data, [int] $Start, [int] $End) {
    $KnownTypes = @(
        'System.Boolean[]', 'System.Int32[]', 'System.UInt32[]', 'System.Int64[]', 'System.UInt64[]',
        'System.Single[]', 'System.Double[]', 'System.String[]', 'UnityEngine.Vector3[]',
        'UnityEngine.Quaternion[]', 'UnityEngine.Color[]', 'System.Boolean', 'System.Int32',
        'System.UInt32', 'System.Int64', 'System.UInt64', 'System.Single', 'System.Double',
        'System.String', 'UnityEngine.Vector3', 'UnityEngine.Quaternion', 'UnityEngine.Color',
        'UnityEngine.GameObject', 'UnityEngine.Transform', 'UnityEngine.Object',
        'VRC.SDKBase.VRCUrl', 'VRC.Udon.UdonBehaviour'
    )
    foreach ($TypeName in $KnownTypes) {
        if ((Find-Bytes $Data (Get-Utf16Bytes $TypeName) $Start $End) -ge 0) { return $TypeName }
    }
    return 'System.Object'
}

function Decode-Heap([byte[]] $Data, $Symbols) {
    $Result = @{}
    $HeapStart = Find-Bytes $Data (Get-Utf16Bytes 'HeapDump')
    $HeapEnd = Find-Bytes $Data (Get-Utf16Bytes 'EntryPoints') $HeapStart
    if ($HeapStart -lt 0 -or $HeapEnd -lt 0) { return $Result }
    $ByAddress = @{}
    foreach ($Pair in $Symbols.GetEnumerator()) { $ByAddress[[int]$Pair.Value] = $Pair.Key }
    $Item1 = Get-Utf16Bytes 'Item1'
    $Item2 = Get-Utf16Bytes 'Item2'
    $Value = Get-Utf16Bytes 'Value'
    $Offset = $HeapStart
    while (($Offset = Find-Bytes $Data $Item1 $Offset $HeapEnd) -ge 0) {
        $AddressOffset = $Offset + $Item1.Length
        if ($AddressOffset + 4 -gt $HeapEnd) { break }
        $Address = [int](Read-U32LE $Data $AddressOffset)
        $Next = Find-Bytes $Data $Item1 ($AddressOffset + 4) $HeapEnd
        $RecordEnd = if ($Next -ge 0) { $Next } else { $HeapEnd }
        $Item2Offset = Find-Bytes $Data $Item2 ($AddressOffset + 4) $RecordEnd
        $ValueOffset = if ($Item2Offset -ge 0) { Find-Bytes $Data $Value $Item2Offset $RecordEnd } else { -1 }
        if ($ValueOffset -ge 0) {
            $ValueDataOffset = $ValueOffset + $Value.Length
            $ValueMarker = if ($ValueOffset -ge 6) { $Data[$ValueOffset - 6] } else { 0 }
            $TypeName = Get-TypeName $Data $Item2Offset $ValueOffset
            if ($TypeName -eq 'System.Object') {
                $TypeName = switch ($ValueMarker) {
                    0x27 { 'System.String' }
                    0x2B { 'System.Boolean' }
                    0x17 { 'System.Int32' }
                    0x19 { 'System.UInt32' }
                    0x1B { 'System.Int64' }
                    0x1D { 'System.UInt64' }
                    0x1F { 'System.Single' }
                    0x21 { 'System.Double' }
                    default { 'System.Object' }
                }
            }
            $ValueText = 'null'
            if ($TypeName -eq 'System.String') {
                $StringValue = Read-OdinString $Data $ValueDataOffset $RecordEnd
                if ($null -ne $StringValue) { $ValueText = '"' + $StringValue + '"' }
            }
            elseif ($TypeName -eq 'System.Boolean') {
                $ValueText = if ($Data[$ValueDataOffset] -ne 0) { 'true' } else { 'false' }
            }
            elseif ($TypeName -eq 'System.Int32') { $ValueText = [BitConverter]::ToInt32($Data, $ValueDataOffset).ToString() }
            elseif ($TypeName -eq 'System.UInt32') { $ValueText = ([BitConverter]::ToUInt32($Data, $ValueDataOffset)).ToString() }
            elseif ($TypeName -eq 'System.Int64') { $ValueText = [BitConverter]::ToInt64($Data, $ValueDataOffset).ToString() }
            elseif ($TypeName -eq 'System.UInt64') { $ValueText = ([BitConverter]::ToUInt64($Data, $ValueDataOffset)).ToString() }
            elseif ($TypeName -eq 'System.Single') { $ValueText = [BitConverter]::ToSingle($Data, $ValueDataOffset).ToString([Globalization.CultureInfo]::InvariantCulture) }
            elseif ($TypeName -eq 'System.Double') { $ValueText = [BitConverter]::ToDouble($Data, $ValueDataOffset).ToString([Globalization.CultureInfo]::InvariantCulture) }
            elseif ($TypeName -eq 'VRC.SDKBase.VRCUrl') {
                $Http = Find-Bytes $Data (Get-Utf16Bytes 'http') $ValueDataOffset $RecordEnd
                if ($Http -ge 0) {
                    $Chars = New-Object Text.StringBuilder
                    for ($Index = $Http; $Index + 1 -lt $RecordEnd; $Index += 2) {
                        if ($Data[$Index + 1] -ne 0 -or $Data[$Index] -lt 0x20 -or $Data[$Index] -gt 0x7e) { break }
                        [void]$Chars.Append([char]$Data[$Index])
                    }
                    $ValueText = '"' + $Chars.ToString() + '"'
                }
            }
            $Symbol = if ($ByAddress.ContainsKey($Address)) { $ByAddress[$Address] } else { 'Heap_{0:X8}' -f $Address }
            $Result[$Address] = [pscustomobject]@{ Address = $Address; Symbol = $Symbol; Type = $TypeName; Value = $ValueText }
        }
        $Offset = $RecordEnd
    }
    return $Result
}

function Get-DecompressedProgram([string] $Path) {
    $Yaml = Get-Content -LiteralPath $Path -Raw
    $Hex = [regex]::Match($Yaml, 'serializedProgramCompressedBytes:[ \t]*([0-9a-fA-F]+)').Groups[1].Value
    if (-not $Hex) { throw "No serializedProgramCompressedBytes in $Path" }
    [byte[]] $Compressed = for ($Index = 0; $Index -lt $Hex.Length; $Index += 2) {
        [Convert]::ToByte($Hex.Substring($Index, 2), 16)
    }
    $InputStream = New-Object IO.MemoryStream(,$Compressed)
    $GzipStream = New-Object IO.Compression.GZipStream($InputStream, [IO.Compression.CompressionMode]::Decompress)
    $OutputStream = New-Object IO.MemoryStream
    $GzipStream.CopyTo($OutputStream)
    $GzipStream.Dispose()
    return $OutputStream.ToArray()
}

function Get-ByteCode([byte[]] $Data) {
    $Field = Find-Bytes $Data (Get-Utf16Bytes 'ByteCode')
    if ($Field -lt 0) { throw 'ByteCode field not found' }
    $End = [Math]::Min($Field + 512, $Data.Length - 9)
    for ($Offset = $Field + 16; $Offset -le $End; $Offset++) {
        if ($Data[$Offset] -ne 8) { continue }
        $Count = Read-I32LE $Data ($Offset + 1)
        $PrimitiveType = Read-U32LE $Data ($Offset + 5)
        if ($PrimitiveType -eq 1 -and $Count -gt 0 -and $Offset + 9 + $Count -le $Data.Length) {
            $Candidate = New-Object byte[] $Count
            [Array]::Copy($Data, $Offset + 9, $Candidate, 0, $Count)
            return $Candidate
        }
    }
    throw 'ByteCode payload not found'
}

$OpcodeNames = @{ 0 = 'NOP'; 1 = 'PUSH'; 2 = 'POP'; 4 = 'JUMPIFFALSE'; 5 = 'JUMP'; 6 = 'EXTERN'; 7 = 'ANNOTATION'; 8 = 'JUMPINDIRECT'; 9 = 'COPY' }
$OperandOpcodes = @(1, 4, 5, 6, 7, 8)
[IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null

foreach ($Path in $AssetPath) {
    $Data = Get-DecompressedProgram $Path
    $EntryStart = Find-Bytes $Data (Get-Utf16Bytes 'EntryPoints')
    $EntryEnd = Find-Bytes $Data (Get-Utf16Bytes 'ExportedSymbols') $EntryStart
    $Entries = Decode-SymbolTable $Data $EntryStart $EntryEnd
    $SymbolStart = Find-Bytes $Data (Get-Utf16Bytes 'SymbolTable') ($EntryEnd + 2)
    $SymbolEnd = Find-Bytes $Data (Get-Utf16Bytes 'ExportedSymbols') $SymbolStart
    $Symbols = Decode-SymbolTable $Data $SymbolStart $SymbolEnd
    $Heap = Decode-Heap $Data $Symbols
    $ByteCode = Get-ByteCode $Data
    $EntriesByAddress = @{}
    foreach ($Pair in $Entries.GetEnumerator()) { $EntriesByAddress[[int]$Pair.Value] = @($EntriesByAddress[[int]$Pair.Value]) + $Pair.Key }

    $Lines = New-Object 'System.Collections.Generic.List[string]'
    $Lines.Add("# $([IO.Path]::GetFileNameWithoutExtension($Path))")
    $Lines.Add('')
    $Lines.Add('## Entry points')
    $Lines.Add('')
    foreach ($Pair in ($Entries.GetEnumerator() | Sort-Object Value, Key)) { $Lines.Add(('- `0x{0:X8}` `{1}`' -f [int]$Pair.Value, $Pair.Key)) }
    $Lines.Add('')
    $Lines.Add('## Disassembly')
    $Lines.Add('')
    $Lines.Add('```text')
    for ($Address = 0; $Address -lt $ByteCode.Length;) {
        if ($EntriesByAddress.ContainsKey($Address)) { $Lines.Add(('ENTRY {0}' -f (($EntriesByAddress[$Address] | Sort-Object) -join ', '))) }
        $Opcode = [int](Read-U32BE $ByteCode $Address)
        $InstructionAddress = $Address
        $Address += 4
        $Operand = $null
        if ($OperandOpcodes -contains $Opcode) { $Operand = Read-U32BE $ByteCode $Address; $Address += 4 }
        $Name = if ($OpcodeNames.ContainsKey($Opcode)) { $OpcodeNames[$Opcode] } else { "OP_$Opcode" }
        $Comment = ''
        if ($null -ne $Operand -and ($Opcode -eq 1 -or $Opcode -eq 6 -or $Opcode -eq 7 -or $Opcode -eq 8) -and $Heap.ContainsKey([int]$Operand)) {
            $Variable = $Heap[[int]$Operand]
            $Comment = ' ; {0}: {1} = {2}' -f $Variable.Symbol, $Variable.Type, $Variable.Value
        }
        if ($null -eq $Operand) { $Lines.Add(('{0:X8}  {1}' -f $InstructionAddress, $Name)) }
        else { $Lines.Add(('{0:X8}  {1,-13} 0x{2:X8}{3}' -f $InstructionAddress, $Name, [uint32]$Operand, $Comment)) }
    }
    $Lines.Add('```')
    $OutputPath = Join-Path $OutputDirectory (([IO.Path]::GetFileNameWithoutExtension($Path)) + '.md')
    [IO.File]::WriteAllLines($OutputPath, $Lines, (New-Object Text.UTF8Encoding($false)))
    Write-Output $OutputPath
}
