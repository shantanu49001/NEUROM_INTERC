param(
    [string]$Esbmc = "esbmc",
    [ValidateSet("ALL","PHEROMONE","VC","ROUTING","NEURON","BACKPRESSURE","NEGATIVE")]
    [string]$Only = "ALL"
)

$ErrorActionPreference = "Continue"
$Root = Split-Path -Parent $PSScriptRoot
$Model = Join-Path $Root "model"
$Include = Join-Path $Model "include"
$Harness = Join-Path $Root "harnesses"
$Results = Join-Path $Root "results"
New-Item -ItemType Directory -Force -Path $Results | Out-Null

$tests = @(
    @{ Name="PH-C-01_tau_deposit_bounds"; Group="PHEROMONE"; Unwind=8; Files=@(
        (Join-Path $Harness "tau_deposit_bounds.c"),
        (Join-Path $Model "src\tau_table.c")
    ); Expected="PASS" },
    @{ Name="PH-C-02_tau_refresh_bounds"; Group="PHEROMONE"; Unwind=8; Files=@(
        (Join-Path $Harness "tau_refresh_bounds.c"),
        (Join-Path $Model "src\tau_table.c")
    ); Expected="PASS" },
    @{ Name="VC-C-01_enqueue_pop"; Group="VC"; Unwind=32; Files=@(
        (Join-Path $Harness "vc_enqueue_pop.c"),
        (Join-Path $Model "src\input_vcs.c")
    ); Expected="PASS" },
    @{ Name="RT-C-01_west_first_progress"; Group="ROUTING"; Unwind=12; Files=@(
        (Join-Path $Harness "route_west_first_progress.c"),
        (Join-Path $Model "src\route_select.c"),
        (Join-Path $Model "src\tau_table.c")
    ); Expected="PASS" },
    @{ Name="NR-C-01_threshold_bounds"; Group="NEURON"; Unwind=8; Files=@(
        (Join-Path $Harness "neuron_threshold_bounds.c"),
        (Join-Path $Model "src\neuron_model.c")
    ); Expected="PASS" },
    @{ Name="BP-C-01_router_backpressure_retention"; Group="BACKPRESSURE"; Unwind=32; Files=@(
        (Join-Path $Harness "router_backpressure_retention.c"),
        (Join-Path $Model "src\router.c"),
        (Join-Path $Model "src\input_vcs.c"),
        (Join-Path $Model "src\arbiter.c"),
        (Join-Path $Model "src\route_select.c"),
        (Join-Path $Model "src\tau_table.c"),
        (Join-Path $Model "src\output_port.c")
    ); Expected="PASS" },
    @{ Name="NEG-C-01_vc_overflow_mutant"; Group="NEGATIVE"; Unwind=8; Files=@(
        (Join-Path $Harness "negative_vc_overflow.c"),
        (Join-Path $Root "negative_controls\input_vcs_no_credit_check.c")
    ); Expected="COUNTEREXAMPLE" }
)

if ($Only -ne "ALL") {
    $tests = @($tests | Where-Object { $_.Group -eq $Only })
}

$summary = @()
foreach ($test in $tests) {
    Write-Host ""
    Write-Host "=== $($test.Name) ===" -ForegroundColor Cyan

    $log = Join-Path $Results ($test.Name + ".log")
    $argsList = @("--floatbv", "--unwind", "$($test.Unwind)", "-I$Include") + $test.Files

    $output = & $Esbmc @argsList 2>&1
    $exitCode = $LASTEXITCODE
    $output | Tee-Object -FilePath $log

    $joined = ($output | Out-String)
    $actual = "UNKNOWN"

    if ($joined -match "VERIFICATION SUCCESSFUL") {
        $actual = "PASS"
    }
    elseif ($joined -match "VERIFICATION FAILED|Violated property|counterexample") {
        $actual = "COUNTEREXAMPLE"
    }
    elseif ($exitCode -ne 0) {
        $actual = "TOOL_ERROR"
    }

    $ok = ($actual -eq $test.Expected)
    $status = if ($ok) { "EXPECTED" } else { "CHECK" }
    Write-Host "Expected: $($test.Expected) | Observed: $actual | $status"
    $summary += [pscustomobject]@{
        Test = $test.Name
        Expected = $test.Expected
        Observed = $actual
        ExitCode = $exitCode
        Status = $status
        Log = $log
    }
}

$summaryPath = Join-Path $Results "summary.csv"
$summary | Export-Csv -NoTypeInformation -Encoding UTF8 -Path $summaryPath
Write-Host ""
Write-Host "=== SUMMARY ===" -ForegroundColor Cyan
$summary | Format-Table -AutoSize
Write-Host "Logs and summary saved in: $Results"

if (@($summary | Where-Object { $_.Status -ne "EXPECTED" }).Count -gt 0) {
    exit 1
}
exit 0
