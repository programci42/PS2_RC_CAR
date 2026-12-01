# Builds eye_job.elf (native job for Wifi.elf 0.4.37 ONLY). 14.11.2026 #3805
$ErrorActionPreference='Stop'
$env:PS2DEV='C:/ps2dev'; $env:PS2SDK='C:/ps2dev/ps2sdk'
$env:Path='C:\msys64\usr\bin;C:\msys64\mingw32\bin;C:\ps2dev\bin;C:\ps2dev\ee\bin;C:\ps2dev\iop\bin;C:\ps2dev\ps2sdk\bin;'+$env:Path
Push-Location $PSScriptRoot
try {
  & make -C ../../iop/ps3eye | Out-Null
  & mips64r5900el-ps2-elf-gcc -D_EE -G0 -Os -fno-pic -mno-abicalls -ffreestanding -fno-builtin -nostdlib -Wall `
      -I C:/ps2dev/ps2sdk/ee/include -I C:/ps2dev/ps2sdk/common/include `
      -ffunction-sections '-Wl,-n' -T eye_job.ld -o eye_job.elf eye_job.c eye_irx.S
  if ($LASTEXITCODE) { throw "build failed" }
} finally { Pop-Location }
