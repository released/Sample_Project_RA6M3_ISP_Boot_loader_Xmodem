param([Parameter(Mandatory=$true)][string]$Elf,
      [Parameter(Mandatory=$true)][string]$ToolRoot)
$ErrorActionPreference='Stop'
$objdump=Join-Path $ToolRoot 'llvm-objdump.exe'
if(!(Test-Path -LiteralPath $objdump -PathType Leaf)){throw 'LLVM objdump is required for the Boot startup audit.'}
$lines=@(& $objdump -d --no-show-raw-insn $Elf)
if($LASTEXITCODE){throw 'Unable to disassemble the linked Boot.'}
$assembly=$lines -join "`n"
function FunctionBody([string]$Name){
    $match=[regex]::Match($assembly,'(?ms)^([0-9a-f]+) <'+[regex]::Escape($Name)+'>:(.*?)(?=^[0-9a-f]+ <|\z)')
    if(!$match.Success){throw ('Missing Boot startup function: '+$Name)}
    $address=[Convert]::ToUInt32($match.Groups[1].Value,16)
    if($address -ge 0x10000){throw ('Pre-runtime code is outside Boot Flash: '+$Name)}
    return @{Address=$address;Body=$match.Groups[2].Value}
}
$reset=FunctionBody 'Reset_Handler'
$wrapper=FunctionBody '__wrap_SystemInit'
$copy=FunctionBody 'Ra6m3BootCopyWords'
$system=FunctionBody 'SystemInit'
if($reset.Body -notmatch ('\bbl\s+0x'+$wrapper.Address.ToString('x')+'\b')){throw 'Reset bypasses the Boot RAM bootstrap.'}
$calls=@([regex]::Matches($wrapper.Body,'\b(?:bl|b\.w)\s+0x([0-9a-f]+)')|ForEach-Object {[Convert]::ToUInt32($_.Groups[1].Value,16)})
if($calls.Count -ne 2 -or $calls[0] -ne $copy.Address -or $calls[1] -ne $system.Address){throw 'RAM initialization must precede FSP SystemInit.'}
if($copy.Body -match '\bbl(?:x)?\b'){throw 'Boot RAM bootstrap must not call an uninitialized library.'}
if($wrapper.Body -notmatch '\bdsb\b' -or $wrapper.Body -notmatch '\bisb\b'){throw 'Boot RAM executable barriers are missing.'}
Write-Output 'PASS Boot reset -> Flash-only RAM copy -> FSP SystemInit'
