param(
    [switch]$SetupOnly
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $ProjectRoot

$HookUrl = "http://127.0.0.1:8765/hooks/claude-code"
$VenvDir = Join-Path $ProjectRoot ".venv"
$VenvPython = Join-Path $VenvDir "Scripts\python.exe"
$SettingsDir = Join-Path $ProjectRoot ".claude"
$SettingsPath = Join-Path $SettingsDir "settings.local.json"
$BridgeScript = Join-Path $ProjectRoot "tools\cardputer_bridge.py"
$RequirementsPath = Join-Path $ProjectRoot "requirements-host.txt"

function Write-Step {
    param([string]$Message)
    Write-Host "[superbuddy] $Message"
}

function Get-PythonCandidates {
    $seen = @{}
    $candidates = New-Object System.Collections.Generic.List[string]

    try {
        $whereOutput = & where.exe python 2>$null
        foreach ($line in $whereOutput) {
            if ($line -and (Test-Path -LiteralPath $line) -and -not $seen.ContainsKey($line)) {
                $seen[$line] = $true
                $candidates.Add($line) | Out-Null
            }
        }
    } catch {
        # Fall back to Get-Command below.
    }

    $python = Get-Command python -ErrorAction SilentlyContinue
    if ($python -and -not $seen.ContainsKey($python.Source)) {
        $seen[$python.Source] = $true
        $candidates.Add($python.Source) | Out-Null
    }

    $py = Get-Command py -ErrorAction SilentlyContinue
    if ($py -and -not $seen.ContainsKey($py.Source)) {
        $seen[$py.Source] = $true
        $candidates.Add($py.Source) | Out-Null
    }

    if ($candidates.Count -eq 0) {
        throw "Python was not found. Install Python 3 and make sure `python` or `py` is on PATH."
    }

    return @($candidates.ToArray())
}

function Invoke-BasePython {
    param(
        [string]$PythonCommand,
        [string[]]$Arguments
    )

    if ((Split-Path -Leaf $PythonCommand) -ieq "py.exe") {
        & $PythonCommand -3 @Arguments
    } else {
        & $PythonCommand @Arguments
    }
    if ($LASTEXITCODE -ne 0) {
        throw "Python command failed: $PythonCommand $($Arguments -join ' ')"
    }
}

function Test-VenvCandidate {
    param([string]$PythonCommand)

    $tempRoot = [System.IO.Path]::GetTempPath()
    $testDir = Join-Path $tempRoot ("cardputer-venv-test-" + [System.Guid]::NewGuid().ToString("N"))
    try {
        if ((Split-Path -Leaf $PythonCommand) -ieq "py.exe") {
            & $PythonCommand -3 -m venv --without-pip $testDir *> $null
        } else {
            & $PythonCommand -m venv --without-pip $testDir *> $null
        }
        if ($LASTEXITCODE -ne 0) {
            return $false
        }

        $testPython = Join-Path $testDir "Scripts\python.exe"
        if (-not (Test-Path -LiteralPath $testPython)) {
            return $false
        }

        & $testPython -c "import sys; print(sys.executable)" *> $null
        return ($LASTEXITCODE -eq 0)
    } catch {
        return $false
    } finally {
        Remove-Item -LiteralPath $testDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}

function Select-PythonForVenv {
    foreach ($candidate in (Get-PythonCandidates)) {
        Write-Step "Checking Python venv support: $candidate"
        if (Test-VenvCandidate -PythonCommand $candidate) {
            return $candidate
        }
        Write-Step "Skipping Python without working venv/pip: $candidate"
    }

    throw "No Python installation could create a working venv."
}

function Test-ProjectVenv {
    if (-not (Test-Path -LiteralPath $VenvPython)) {
        return $false
    }

    & $VenvPython -c "import sys; print(sys.executable)" *> $null
    return ($LASTEXITCODE -eq 0)
}

function Get-VenvSitePackages {
    $sitePackages = & $VenvPython -c "import sysconfig; print(sysconfig.get_paths()['purelib'])"
    if ($LASTEXITCODE -ne 0 -or -not $sitePackages) {
        throw "Could not determine .venv site-packages path."
    }
    return ($sitePackages | Select-Object -First 1).Trim()
}

function Install-HostDependencies {
    param([string]$PythonCommand)

    & $VenvPython -c "import bleak; print('bleak import OK')" *> $null
    if ($LASTEXITCODE -eq 0) {
        Write-Step "Host dependencies already available in project .venv"
        return
    }

    $sitePackages = Get-VenvSitePackages
    Write-Step "Installing host dependencies into $sitePackages"

    Invoke-BasePython -PythonCommand $PythonCommand -Arguments @(
        "-m",
        "pip",
        "install",
        "--upgrade",
        "--target",
        $sitePackages,
        "-r",
        $RequirementsPath
    )

    & $VenvPython -c "import bleak; print('bleak import OK')" *> $null
    if ($LASTEXITCODE -ne 0) {
        throw "Host dependency check failed: could not import bleak from project .venv."
    }
}

function To-Array {
    param($Value)
    if ($null -eq $Value) {
        return @()
    }
    if ($Value -is [System.Array]) {
        return @($Value)
    }
    return @($Value)
}

function Has-Property {
    param(
        [Parameter(Mandatory=$true)]$Object,
        [Parameter(Mandatory=$true)][string]$Name
    )

    $names = @($Object.PSObject.Properties | ForEach-Object { $_.Name })
    return ($names -contains $Name)
}

function Ensure-ObjectProperty {
    param(
        [Parameter(Mandatory=$true)]$Object,
        [Parameter(Mandatory=$true)][string]$Name,
        [Parameter(Mandatory=$true)]$Value
    )

    if (Has-Property -Object $Object -Name $Name) {
        $Object.PSObject.Properties[$Name].Value = $Value
    } else {
        $Object | Add-Member -MemberType NoteProperty -Name $Name -Value $Value
    }
}

function Has-HookUrl {
    param(
        $Groups,
        [string]$Url
    )

    foreach ($group in (To-Array $Groups)) {
        if ($null -eq $group -or -not (Has-Property -Object $group -Name "hooks")) {
            continue
        }
        foreach ($hook in (To-Array $group.hooks)) {
            if ($null -eq $hook) {
                continue
            }
            $typeMatches = (Has-Property -Object $hook -Name "type") -and ($hook.type -eq "http")
            $urlMatches = (Has-Property -Object $hook -Name "url") -and ($hook.url -eq $Url)
            if ($typeMatches -and $urlMatches) {
                return $true
            }
        }
    }
    return $false
}

function Sync-HookUrl {
    param(
        $Groups,
        [string]$Url,
        [int]$Timeout,
        [string]$StatusMessage = ""
    )

    foreach ($group in (To-Array $Groups)) {
        if ($null -eq $group -or -not (Has-Property -Object $group -Name "hooks")) {
            continue
        }
        foreach ($hook in (To-Array $group.hooks)) {
            if ($null -eq $hook) {
                continue
            }
            $typeMatches = (Has-Property -Object $hook -Name "type") -and ($hook.type -eq "http")
            $urlMatches = (Has-Property -Object $hook -Name "url") -and ($hook.url -eq $Url)
            if ($typeMatches -and $urlMatches) {
                Ensure-ObjectProperty -Object $hook -Name "timeout" -Value $Timeout
                if ($StatusMessage) {
                    Ensure-ObjectProperty -Object $hook -Name "statusMessage" -Value $StatusMessage
                }
            }
        }
    }
}

function New-HookGroup {
    param(
        [string]$EventName,
        [int]$Timeout,
        [string]$StatusMessage = ""
    )

    $hook = [ordered]@{
        type = "http"
        url = $HookUrl
        timeout = $Timeout
    }
    if ($StatusMessage) {
        $hook["statusMessage"] = $StatusMessage
    }

    $group = [ordered]@{
        hooks = @([pscustomobject]$hook)
    }
    if ($EventName -ne "Stop") {
        $group["matcher"] = "*"
    }

    return [pscustomobject]$group
}

function Add-CardputerHook {
    param(
        [Parameter(Mandatory=$true)]$HooksObject,
        [Parameter(Mandatory=$true)][string]$EventName,
        [Parameter(Mandatory=$true)][int]$Timeout,
        [string]$StatusMessage = ""
    )

    $existing = $null
    if (Has-Property -Object $HooksObject -Name $EventName) {
        $existing = $HooksObject.$EventName
    }

    if (Has-HookUrl -Groups $existing -Url $HookUrl) {
        Sync-HookUrl -Groups $existing -Url $HookUrl -Timeout $Timeout -StatusMessage $StatusMessage
        Write-Step "Claude Code hook already configured for $EventName"
        return
    }

    $groups = @(To-Array $existing)
    $groups += New-HookGroup -EventName $EventName -Timeout $Timeout -StatusMessage $StatusMessage
    Ensure-ObjectProperty -Object $HooksObject -Name $EventName -Value $groups
    Write-Step "Added Claude Code hook for $EventName"
}

if (-not (Test-Path -LiteralPath $BridgeScript)) {
    throw "Bridge script not found: $BridgeScript"
}
if (-not (Test-Path -LiteralPath $RequirementsPath)) {
    throw "Requirements file not found: $RequirementsPath"
}

Write-Step "Project root: $ProjectRoot"
$BasePython = Select-PythonForVenv
Write-Step "Using Python for venv: $BasePython"

if ((Test-Path -LiteralPath $VenvDir) -and -not (Test-ProjectVenv)) {
    $backup = Join-Path $ProjectRoot (".venv.broken-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
    Write-Step "Existing .venv is incomplete; moving it to $backup"
    Move-Item -LiteralPath $VenvDir -Destination $backup
}

if (-not (Test-ProjectVenv)) {
    Write-Step "Creating project virtual environment: $VenvDir"
    Invoke-BasePython -PythonCommand $BasePython -Arguments @("-m", "venv", "--without-pip", $VenvDir)
} else {
    Write-Step "Using existing project virtual environment: $VenvDir"
}

Install-HostDependencies -PythonCommand $BasePython

if (-not (Test-Path -LiteralPath $SettingsDir)) {
    New-Item -ItemType Directory -Path $SettingsDir | Out-Null
}

if ((Test-Path -LiteralPath $SettingsPath) -and ((Get-Item -LiteralPath $SettingsPath).Length -gt 0)) {
    Write-Step "Loading existing Claude Code local settings"
    $settings = Get-Content -LiteralPath $SettingsPath -Raw | ConvertFrom-Json
} else {
    Write-Step "Creating Claude Code local settings"
    $settings = [pscustomobject]@{}
}

if (-not (Has-Property -Object $settings -Name "hooks") -or $null -eq $settings.hooks) {
    Ensure-ObjectProperty -Object $settings -Name "hooks" -Value ([pscustomobject]@{})
}

Add-CardputerHook -HooksObject $settings.hooks -EventName "PermissionRequest" -Timeout 120 -StatusMessage "Waiting for SuperBuddy approval"
Add-CardputerHook -HooksObject $settings.hooks -EventName "Notification" -Timeout 3
Add-CardputerHook -HooksObject $settings.hooks -EventName "PostToolUse" -Timeout 3
Add-CardputerHook -HooksObject $settings.hooks -EventName "PostToolUseFailure" -Timeout 3
Add-CardputerHook -HooksObject $settings.hooks -EventName "Stop" -Timeout 3

$settingsJson = $settings | ConvertTo-Json -Depth 20
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText($SettingsPath, $settingsJson + [Environment]::NewLine, $utf8NoBom)
Write-Step "Claude Code local hooks written to $SettingsPath"

if ($SetupOnly) {
    Write-Step "Setup complete. Run .\Start-SuperBuddy.ps1 to start the bridge."
    exit 0
}

Write-Step "Starting bridge in foreground. Press Ctrl+C to stop."
& $VenvPython $BridgeScript --host "127.0.0.1" --port "8765" --name-prefix "Claude-"
if ($LASTEXITCODE -ne 0) {
    throw "Cardputer bridge exited with code $LASTEXITCODE"
}
