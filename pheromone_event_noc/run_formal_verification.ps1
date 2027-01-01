<#
Formal Verification Dashboard for pheromone_event_noc

Normal run:
  .\run_formal_verification.ps1

Run only harnesses deferred by a previous timeout:
  .\run_formal_verification.ps1 -OnlyDeferred -TimeoutSeconds 600

Each harness is launched as an independent ESBMC process. A timeout in one
process does not block or cancel any other harness.
#>

<## Script to run all formal checks in formal_c_verification-harness-all fomal check .c files reffering to c model code
$ESBMC = "C:\Tools\release\bin\esbmc.exe"                        
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
.\run_formal_verification.ps1                                    
#>
[CmdletBinding()]
param(
    [string]$Esbmc = "C:\Tools\release\bin\esbmc.exe",
    [string]$HarnessDir = ".\formal_c_verification\harnesses",
    [int]$TimeoutSeconds = 120,
    [switch]$OnlyDeferred
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $Esbmc -PathType Leaf)) {
    throw "ESBMC executable not found: $Esbmc"
}
if (-not (Test-Path -LiteralPath $HarnessDir -PathType Container)) {
    throw "Harness directory not found: $HarnessDir"
}
if ($TimeoutSeconds -le 0) {
    throw "TimeoutSeconds must be greater than zero."
}

$Esbmc = (Resolve-Path -LiteralPath $Esbmc).Path
$HarnessDir = (Resolve-Path -LiteralPath $HarnessDir).Path
$ProjectRoot = (Get-Location).Path
$ResultsDir = Join-Path $ProjectRoot 'formal_verification_results'
New-Item -ItemType Directory -Force -Path $ResultsDir | Out-Null

$DeferredFile = Join-Path $ResultsDir 'deferred_harnesses.txt'

$CheckMap = @{
    'ar_aging.c'                      = @{ Id = 'AR-1/AR-2'; Category = 'BMC'; Statement = 'Aging prevents starvation and lets aged BULK outrank fresh DEPOSIT.' }
    'fc_credit.c'                     = @{ Id = 'FC-1'; Category = 'Induction'; Statement = 'VC occupancy remains within 0..4 and credit-controlled operations preserve the bound.' }
    'negative_vc_overflow.c'          = @{ Id = 'FC-1n'; Category = 'BMC'; Statement = 'Negative control: enqueue into a full VC must be rejected; the mutant should expose a counterexample.'; Negative = $true }
    'neuron_threshold_bounds.c'       = @{ Id = 'NR-C-01'; Category = 'Validity'; Statement = 'Neuron threshold remains between configured minimum and maximum; spike update records its cycle.' }
    'ph_lazy_equiv.c'                 = @{ Id = 'PH-3'; Category = 'Induction'; Statement = 'Lazy evaporation agrees with per-cycle evaporation over the tested schedule.' }
    'ph_lazy_floor.c'                 = @{ Id = 'PH-3n'; Category = 'Validity'; Statement = 'Minimum pheromone floor prevents decay below tau_min.' }
    'ph_order.c'                      = @{ Id = 'PH-2'; Category = 'Validity'; Statement = 'Evaporation/deposit ordering produces the specified production result.' }
    'route_west_first_progress.c'     = @{ Id = 'RT-C-01'; Category = 'BMC'; Statement = 'West-first route selection produces a legal in-mesh neighbour and reduces Manhattan distance.' }
    'router_backpressure_retention.c' = @{ Id = 'FLOW-1'; Category = 'BMC'; Statement = 'A blocked downstream VC does not cause the source router to lose its queued event.' }
    'rt_deadlock.c'                   = @{ Id = 'RT-3'; Category = 'Deadlock'; Statement = 'West-first routing has no channel-dependency cycle in the checked mesh.' }
    'rt_deadlock_negative.c'          = @{ Id = 'RT-3n'; Category = 'Deadlock'; Statement = 'Negative control: unrestricted adaptive routing should expose a channel-dependency cycle.'; Negative = $true }
    'rt_probability.c'                = @{ Id = 'RT-2'; Category = 'Validity'; Statement = 'Routing probabilities are normalized, ordered by pheromone, and the selector chooses a legal minimal candidate.' }
    'tau_deposit_bounds.c'            = @{ Id = 'PH-1'; Category = 'Validity'; Statement = 'Pheromone deposit preserves tau bounds and updates the deposit counter correctly.' }
    'tau_refresh_bounds.c'            = @{ Id = 'PH-1/PH-3'; Category = 'Validity'; Statement = 'Pheromone refresh preserves bounds and records the latest refresh cycle.' }
    'vc_enqueue_pop.c'                = @{ Id = 'VC-C-01'; Category = 'BMC'; Statement = 'VC initialization, enqueue, peek, full rejection, and pop preserve queue occupancy and event identity.' }
}

if ($OnlyDeferred) {
    if (-not (Test-Path -LiteralPath $DeferredFile)) {
        Write-Host "No deferred harness list found. Nothing to rerun." -ForegroundColor Yellow
        exit 0
    }
    $deferredNames = @(Get-Content -LiteralPath $DeferredFile | Where-Object { $_.Trim() -ne '' })
    $Harnesses = @(
        foreach ($name in $deferredNames) {
            $candidate = Join-Path $HarnessDir $name
            if (Test-Path -LiteralPath $candidate -PathType Leaf) {
                Get-Item -LiteralPath $candidate
            }
            else {
                Write-Warning "Deferred harness no longer exists: $name"
            }
        }
    )
}
else {
    $Harnesses = @(Get-ChildItem -LiteralPath $HarnessDir -Filter '*.c' -File | Sort-Object Name)
}

if ($Harnesses.Count -eq 0) {
    Write-Host "No harnesses selected." -ForegroundColor Yellow
    exit 0
}

Write-Host "`nFORMAL VERIFICATION DASHBOARD" -ForegroundColor Cyan
Write-Host ("Selected harnesses: {0} | Independent timeout: {1}s | Mode: {2}" -f `
        $Harnesses.Count, $TimeoutSeconds, $(if ($OnlyDeferred) { 'DEFERRED RETRY' } else { 'FULL PARALLEL RUN' }))
Write-Host "Launching every selected harness without waiting for another harness to finish.`n"

$Running = New-Object System.Collections.ArrayList
$Records = New-Object System.Collections.ArrayList

# Launch all selected harnesses first. No check is queued behind a slow check.
foreach ($h in $Harnesses) {
    $meta = $CheckMap[$h.Name]
    if ($null -eq $meta) {
        $meta = @{ Id = [IO.Path]::GetFileNameWithoutExtension($h.Name); Category = 'Validity'; Statement = 'Run harness assertions and memory-safety checks.' }
    }

    $stem = [IO.Path]::GetFileNameWithoutExtension($h.Name)
    $outFile = Join-Path $ResultsDir ($stem + '.stdout.txt')
    $errFile = Join-Path $ResultsDir ($stem + '.stderr.txt')

    # Do not use $args: it is a reserved automatic PowerShell variable.
    $esbmcArgs = '--floatbv -Iinclude -Iformal_c_verification/model "{0}"' -f $h.FullName

    try {
        $p = Start-Process -FilePath $Esbmc -ArgumentList $esbmcArgs -PassThru `
            -WindowStyle Hidden -RedirectStandardOutput $outFile -RedirectStandardError $errFile

        [void]$Running.Add([pscustomobject]@{
                Harness   = $h.Name
                Id        = $meta.Id
                Category  = $meta.Category
                Statement = $meta.Statement
                Negative  = [bool]$meta.ContainsKey('Negative')
                Process   = $p
                Started   = (Get-Date)
                OutFile   = $outFile
                ErrFile   = $errFile
            })
        Write-Host ("STARTED  {0,-12} {1}" -f $meta.Id, $h.Name) -ForegroundColor Cyan
        Write-Host ("         FORMAL VERIFICATION: {0}" -f $meta.Statement) -ForegroundColor Gray
        }
    catch {
        [void]$Records.Add([pscustomobject]@{
                CheckID = $meta.Id; Category = $meta.Category; Harness = $h.Name
                Status = 'LAUNCH ERROR'; Passed = 0; Failed = 0; NotChecked = 0
                ExitCode = $null; Statement = $meta.Statement
                MissingFunctionBodies = $false; Log = $outFile
                Detail = $_.Exception.Message
            })
        Write-Host ("LAUNCH ERROR  {0} : {1}" -f $h.Name, $_.Exception.Message) -ForegroundColor Red
    }
}

# Poll all independent processes. Expiring one process never blocks the others.
while ($Running.Count -gt 0) {
    for ($i = $Running.Count - 1; $i -ge 0; $i--) {
        $r = $Running[$i]
        $elapsed = ((Get-Date) - $r.Started).TotalSeconds
        $status = $null
        $exitCode = $null

        if ($r.Process.HasExited) {
            $exitCode = $r.Process.ExitCode
            $stdout = if (Test-Path -LiteralPath $r.OutFile) { Get-Content -Raw -LiteralPath $r.OutFile } else { '' }
            $stderr = if (Test-Path -LiteralPath $r.ErrFile) { Get-Content -Raw -LiteralPath $r.ErrFile } else { '' }
            $allText = $stdout + "`n" + $stderr

            $failed = $allText -match '(?m)^\s*FAILED\s+\[' -or $allText -match 'VERIFICATION FAILED'
            $passedCountNow = ([regex]::Matches($allText, '(?m)^\s*PASSED\s+\[')).Count
            $failedCountNow = ([regex]::Matches($allText, '(?m)^\s*FAILED\s+\[')).Count
            $uncheckedNow = ([regex]::Matches($allText, '(?m)^\s*NOT CHECKED\s+\[')).Count
            $missingBody = $allText -match 'no body for function'
            $successText = $allText -match 'VERIFICATION SUCCESSFUL'

            if ($missingBody) {
                $status = 'INCOMPLETE'
            }
            elseif ($r.Negative -and $failed) {
                $status = 'EXPECTED COUNTEREXAMPLE'
            }
            elseif ($failed) {
                $status = 'FAIL'
            }
            elseif ($successText -and $uncheckedNow -eq 0) {
                $status = 'PASS'
            }
            elseif ($passedCountNow -gt 0 -and $uncheckedNow -eq 0 -and $exitCode -eq 0) {
                $status = 'PASS'
            }
            elseif ($uncheckedNow -gt 0) {
                $status = 'INCOMPLETE'
            }
            else {
                $status = 'UNKNOWN'
            }
        }
        elseif ($elapsed -ge $TimeoutSeconds) {
            try {
                & taskkill.exe /PID $r.Process.Id /T /F *> $null
            }
            catch {}
            $status = 'TIMEOUT/DEFERRED'
            $exitCode = $null
            $stdout = if (Test-Path -LiteralPath $r.OutFile) { Get-Content -Raw -LiteralPath $r.OutFile } else { '' }
            $stderr = if (Test-Path -LiteralPath $r.ErrFile) { Get-Content -Raw -LiteralPath $r.ErrFile } else { '' }
            $allText = $stdout + "`n" + $stderr
        }

        if ($null -ne $status) {
            $passedCount = ([regex]::Matches($allText, '(?m)^\s*PASSED\s+\[')).Count
            $failedCount = ([regex]::Matches($allText, '(?m)^\s*FAILED\s+\[')).Count
            $uncheckedCount = ([regex]::Matches($allText, '(?m)^\s*NOT CHECKED\s+\[')).Count

            [void]$Records.Add([pscustomobject]@{
                    CheckID               = $r.Id
                    Category              = $r.Category
                    Harness               = $r.Harness
                    Status                = $status
                    Passed                = $passedCount
                    Failed                = $failedCount
                    NotChecked            = $uncheckedCount
                    ExitCode              = $exitCode
                    Statement             = $r.Statement
                    MissingFunctionBodies = ([bool]($allText -match 'no body for function'))
                    Log                   = $r.OutFile
                    Detail                = ''
                })

            $colour = switch -Regex ($status) {
                '^PASS$' { 'Green'; break }
                '^EXPECTED' { 'Yellow'; break }
                '^FAIL$' { 'Red'; break }
                'TIMEOUT|DEFERRED' { 'Magenta'; break }
                'LAUNCH ERROR' { 'Red'; break }
                default { 'DarkYellow' }
            }
            Write-Host ("FINISHED {0,-12} {1,-23} P:{2} F:{3} NC:{4}" -f `
                    $r.Id, $status, $passedCount, $failedCount, $uncheckedCount) -ForegroundColor $colour

            $Running.RemoveAt($i)
        }
    }
    if ($Running.Count -gt 0) {
        Start-Sleep -Milliseconds 250
    }
}

# Save timed-out harnesses for a later, longer retry.
$deferredNames = @($Records | Where-Object Status -eq 'TIMEOUT/DEFERRED' | ForEach-Object Harness)
if ($deferredNames.Count -gt 0) {
    $deferredNames | Set-Content -LiteralPath $DeferredFile -Encoding UTF8
    Write-Host "`nDeferred harnesses saved to: $DeferredFile" -ForegroundColor Magenta
    Write-Host "Retry only these later with: .\run_formal_verification.ps1 -OnlyDeferred -TimeoutSeconds 600" -ForegroundColor Magenta
}
elseif (-not $OnlyDeferred) {
    if (Test-Path -LiteralPath $DeferredFile) {
        Remove-Item -LiteralPath $DeferredFile -Force
    }
}
else {
    Remove-Item -LiteralPath $DeferredFile -Force -ErrorAction SilentlyContinue
}

$categoryOrder = @('Validity', 'Induction', 'BMC', 'Deadlock')
$statusOrder = @('PASS', 'EXPECTED COUNTEREXAMPLE', 'FAIL', 'INCOMPLETE', 'TIMEOUT/DEFERRED', 'UNKNOWN', 'LAUNCH ERROR')
$sorted = @(
    foreach ($cat in $categoryOrder) {
        foreach ($st in $statusOrder) {
            $Records | Where-Object { $_.Category -eq $cat -and $_.Status -eq $st }
        }
    }
)

Write-Host "`n================ CONSOLIDATED CHECK REGISTER ================" -ForegroundColor Cyan
foreach ($cat in $categoryOrder) {
    Write-Host "`n[$cat]" -ForegroundColor Cyan
    $items = @($sorted | Where-Object Category -eq $cat)
    if ($items.Count -eq 0) {
        Write-Host 'No checks assigned.'
        continue
    }
    foreach ($x in $items) {
        Write-Host ("{0,-12} {1,-23} {2}" -f $x.CheckID, $x.Status, $x.Harness)
        Write-Host ("             Check: {0}" -f $x.Statement) -ForegroundColor Gray
        Write-Host ("             Properties: PASS={0}, FAIL={1}, NOT CHECKED={2}; missing function bodies={3}" -f `
                $x.Passed, $x.Failed, $x.NotChecked, $x.MissingFunctionBodies) -ForegroundColor Gray
    }
}

$csvPath = Join-Path $ResultsDir 'formal_check_register.csv'
$jsonPath = Join-Path $ResultsDir 'formal_check_register.json'
$sorted | Export-Csv -NoTypeInformation -Encoding UTF8 -LiteralPath $csvPath
$sorted | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 -LiteralPath $jsonPath

$summary = [pscustomobject]@{
    Total                  = $Records.Count
    Pass                   = (@($Records | Where-Object Status -eq 'PASS')).Count
    ExpectedCounterexample = (@($Records | Where-Object Status -eq 'EXPECTED COUNTEREXAMPLE')).Count
    Fail                   = (@($Records | Where-Object Status -eq 'FAIL')).Count
    Incomplete             = (@($Records | Where-Object Status -eq 'INCOMPLETE')).Count
    TimeoutOrDeferred      = (@($Records | Where-Object Status -eq 'TIMEOUT/DEFERRED')).Count
    Unknown                = (@($Records | Where-Object Status -eq 'UNKNOWN')).Count
    LaunchError            = (@($Records | Where-Object Status -eq 'LAUNCH ERROR')).Count
}

Write-Host "`nSUMMARY: Total=$($summary.Total) PASS=$($summary.Pass) EXPECTED-COUNTEREXAMPLE=$($summary.ExpectedCounterexample) FAIL=$($summary.Fail) INCOMPLETE=$($summary.Incomplete) TIMEOUT/DEFERRED=$($summary.TimeoutOrDeferred) UNKNOWN=$($summary.Unknown) LAUNCH-ERROR=$($summary.LaunchError)" -ForegroundColor Cyan
Write-Host "CSV : $csvPath"
Write-Host "JSON: $jsonPath"
Write-Host "Individual stdout/stderr logs: $ResultsDir"
