param(
    [string]$vhd = "H:\Longhorn 4074 QEMU\hdd.vhd",
    [string]$log = "F:\Temp\regpatch.log"
)
$ErrorActionPreference = "Stop"
Start-Transcript -Path $log -Force | Out-Null
$loaded = $false
try {
    $img = Mount-DiskImage -ImagePath $vhd -PassThru
    try {
        $disk = $img | Get-Disk
        Set-Disk -Number $disk.Number -IsOffline $false -ErrorAction SilentlyContinue
        Set-Disk -Number $disk.Number -IsReadOnly $false -ErrorAction SilentlyContinue
        Start-Sleep -Seconds 1
        $root = $null
        $parts = $disk | Get-Partition | Get-Volume | Where-Object { $_.DriveLetter }
        foreach ($v in $parts) {
            if (Test-Path "$($v.DriveLetter):\Windows\System32\config\SYSTEM") { $root = $v.DriveLetter; break }
        }
        if (-not $root) { throw "no Windows volume found on VHD" }
        Write-Host "volume $($root):"

        Write-Host "=== chkdsk pre ==="
        & "$env:SystemRoot\System32\chkdsk.exe" "$($root):" /f | Out-String -Stream | Write-Host

        $hive = "$($root):\Windows\System32\config\SYSTEM"
        reg load HKLM\LH_SYS $hive | Out-Null
        $loaded = $true
        $sys = "HKLM:\LH_SYS"
        $sel = Get-ItemProperty "$sys\Select" -ErrorAction SilentlyContinue
        $n = 1; if ($sel -and $sel.Current -ne $null) { $n = [int]$sel.Current }
        $cs = ("ControlSet{0:D3}" -f $n)
        Write-Host "Current control set = $cs (Select.Current=$n)"

        $bases = @(
            "$sys\$cs\Control\Video",
            "$sys\$cs\Control\VIDEO",
            "$sys\$cs\Control\Class\{4D36E968-E325-11CE-BFC1-08002BE10318}"
        )
        # Hardware profiles (both "Current" symlink and numbered profiles).
        foreach ($hp in @("$sys\$cs\Hardware Profiles", "$sys\Hardware Profiles")) {
            if (Test-Path $hp) {
                foreach ($prof in (Get-ChildItem $hp -ErrorAction SilentlyContinue)) {
                    foreach ($vf in @("Control\VIDEO", "Control\Video")) {
                        $vp = Join-Path $prof.PSPath "System\$cs\$vf"
                        if (Test-Path $vp) { $bases += $vp }
                    }
                }
            }
        }

        $targets = @()
        foreach ($base in $bases) {
            if (Test-Path $base) {
                Write-Host "scan $base"
                foreach ($g in (Get-ChildItem $base -ErrorAction SilentlyContinue)) {
                    if ($base -like "*Class*") {
                        $targets += $g.PSPath
                    } else {
                        foreach ($sub in (Get-ChildItem $g.PSPath -ErrorAction SilentlyContinue)) {
                            $targets += $sub.PSPath
                        }
                    }
                }
            }
        }
        $targets = $targets | Select-Object -Unique
        Write-Host "=== targets: $($targets.Count) ==="
        foreach ($p in $targets) {
            $props = Get-ItemProperty $p -ErrorAction SilentlyContinue
            $x = $props.'DefaultSettings.XResolution'
            $y = $props.'DefaultSettings.YResolution'
            $b = $props.'DefaultSettings.BitsPerPel'
            $f = $props.'DefaultSettings.VRefresh'
            if ($x -ne $null -or $y -ne $null -or $b -ne $null) {
                Write-Host ("{0}`n   old X={1} Y={2} Bpp={3} Hz={4}" -f $p, $x, $y, $b, $f)
            }
            New-ItemProperty -Path $p -Name 'DefaultSettings.XResolution' -Value 1024 -PropertyType DWord -Force | Out-Null
            New-ItemProperty -Path $p -Name 'DefaultSettings.YResolution' -Value 768  -PropertyType DWord -Force | Out-Null
            New-ItemProperty -Path $p -Name 'DefaultSettings.BitsPerPel'   -Value 32   -PropertyType DWord -Force | Out-Null
            New-ItemProperty -Path $p -Name 'DefaultSettings.VRefresh'     -Value 60   -PropertyType DWord -Force | Out-Null
        }
        Write-Host "patched $($targets.Count) keys."

        reg unload HKLM\LH_SYS | Out-Null
        $loaded = $false

        Write-Host "=== chkdsk post ==="
        & "$env:SystemRoot\System32\chkdsk.exe" "$($root):" /f | Out-String -Stream | Write-Host
    }
    finally {
        Dismount-DiskImage -ImagePath $vhd | Out-Null
        Write-Host "dismounted"
    }
}
finally {
    if ($loaded) { & reg.exe unload HKLM\LH_SYS | Out-Null }
    Stop-Transcript | Out-Null
}
