param(
    [string]$src = "H:\viogpudo-lh4074\build\rvminiport\objfre_wlh_x86\i386\rv350.sys",
    [string]$dll = "H:\viogpudo-lh4074\build\vfb\objfre_wlh_x86\i386\vgpu_fb.dll",
    [string]$vhd = "H:\Longhorn 4074 QEMU\hdd.vhd"
)
$ErrorActionPreference = "Stop"
Write-Host "== deploy rv350.sys to VHD =="
Write-Host "src: $src"
Write-Host "vhd: $vhd"
if (-not (Test-Path -LiteralPath $src)) { throw "source not found: $src" }
if (-not (Test-Path -LiteralPath $vhd)) { throw "vhd not found: $vhd" }

$img = Mount-DiskImage -ImagePath $vhd -PassThru
try {
    $disk = $img | Get-Disk
    Set-Disk -Number $disk.Number -IsOffline $false -ErrorAction SilentlyContinue
    Set-Disk -Number $disk.Number -IsReadOnly $false -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 1

    $root = $null
    $parts = $disk | Get-Partition | Get-Volume | Where-Object { $_.DriveLetter }
    foreach ($v in $parts) {
        $probe = "$($v.DriveLetter):\Windows\System32\drivers"
        Write-Host "volume $($v.DriveLetter): -> $probe exists=$(Test-Path -LiteralPath $probe)"
        if (Test-Path -LiteralPath $probe) { $root = $v.DriveLetter; break }
    }
    if (-not $root) {
        $letters = ($parts | ForEach-Object { "$($_.DriveLetter):" }) -join ","
        throw "No Windows volume found on VHD (letters with drive: $letters)"
    }

    $dst = "$($root):\Windows\System32\drivers\rv350.sys"
    Write-Host "target: $dst"
    if (Test-Path -LiteralPath $dst) {
        attrib.exe -R $dst | Out-Null
        Copy-Item -LiteralPath $dst -Destination "$dst.bak" -Force
    }
    Copy-Item -LiteralPath $src -Destination $dst -Force
    $fi = Get-Item -LiteralPath $dst
    Write-Host ("DEPLOYED sys: {0} bytes  {1}" -f $fi.Length, $fi.LastWriteTime)

    if (Test-Path -LiteralPath $dll) {
        $dstDll = "$($root):\Windows\System32\vgpu_fb.dll"
        Write-Host "target dll: $dstDll"
        if (Test-Path -LiteralPath $dstDll) {
            attrib.exe -R $dstDll | Out-Null
            Copy-Item -LiteralPath $dstDll -Destination "$dstDll.bak" -Force
        }
        Copy-Item -LiteralPath $dll -Destination $dstDll -Force
        $fd = Get-Item -LiteralPath $dstDll
        Write-Host ("DEPLOYED dll: {0} bytes  {1}" -f $fd.Length, $fd.LastWriteTime)
    } else {
        Write-Host "WARN: dll not found, skipped: $dll"
    }

    # Clear the dirty bit so the guest doesn't bugcheck 0xD1 in ntfs.sys on boot.
    Write-Host "Running chkdsk /f on $($root): ..."
    & "$env:SystemRoot\System32\chkdsk.exe" "$($root):" /f
    Write-Host ("chkdsk exit code: {0}" -f $LASTEXITCODE)
    $dirty = & "$env:SystemRoot\System32\fsutil.exe" dirty query "$($root):"
    Write-Host ("dirty flag: {0}" -f $dirty)
}
finally {
    Dismount-DiskImage -ImagePath $vhd | Out-Null
    Write-Host "dismounted."
}
