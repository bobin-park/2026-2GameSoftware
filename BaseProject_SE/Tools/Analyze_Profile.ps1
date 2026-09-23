param(
    [Parameter(Mandatory = $true)]
    [string[]]$Path,
    [switch]$IncludeWarmup,
    [switch]$IncludePaused
)

$ErrorActionPreference = 'Stop'
$records = [System.Collections.Generic.List[object]]::new()
$sessions = @{}
$invalidLines = 0
foreach ($file in $Path)
{
    $reader = [System.IO.File]::OpenText((Resolve-Path -LiteralPath $file).Path)
    try
    {
        while ($null -ne ($line = $reader.ReadLine()))
        {
            try { $record = $line | ConvertFrom-Json }
            catch { $invalidLines++; continue }
            if ($record.schema_version -ne 1) { throw 'Unsupported profiling schema.' }
            if ($record.event -eq 'session') { $sessions[$record.session_id] = $record }
            else { $records.Add($record) }
        }
    }
    finally { $reader.Dispose() }
}

if ($sessions.Count -ne 1) { throw 'Provide segments from exactly one profiling session.' }
$frames = @($records | Where-Object {
    $_.event -eq 'frame' -and
    ($IncludeWarmup -or -not $_.warmup) -and
    ($IncludePaused -or $_.counters.paused -eq 0)
} | Sort-Object frame_id -Unique)
if ($frames.Count -eq 0) { throw 'No matching frames. Check warmup/pause filters.' }

function Get-Statistics([double[]]$Values)
{
    if (-not $Values -or $Values.Count -eq 0) { return $null }
    $sorted = @($Values | Sort-Object)
    $measured = $Values | Measure-Object -Average -Maximum
    return [ordered]@{
        samples = $Values.Count
        mean = [Math]::Round($measured.Average, 4)
        p95 = [Math]::Round($sorted[[Math]::Max(0, [Math]::Ceiling($sorted.Count * .95) - 1)], 4)
        max = [Math]::Round($measured.Maximum, 4)
    }
}

$frameIds = @{}
foreach ($frame in $frames) { $frameIds[[string]$frame.frame_id] = $true }
$gpu = @($records | Where-Object {
    $_.event -eq 'gpu_pass' -and $frameIds.ContainsKey([string]$_.frame_id)
} | Sort-Object frame_id, pass -Unique)
$intervals = @($frames | Where-Object { $null -ne $_.frame_interval_ms } |
    ForEach-Object { [double]$_.frame_interval_ms })
$cpu = [ordered]@{}
foreach ($property in $frames[0].cpu_inclusive_ms.PSObject.Properties)
{
    $name = $property.Name
    $cpu[$name] = Get-Statistics @($frames | ForEach-Object { [double]$_.cpu_inclusive_ms.$name })
}
$counters = [ordered]@{}
foreach ($property in $frames[0].counters.PSObject.Properties)
{
    $name = $property.Name
    $counters[$name] = Get-Statistics @($frames | ForEach-Object { [double]$_.counters.$name })
}
$gpuPasses = [ordered]@{}
foreach ($pass in @('shadow', 'world', 'particles', 'bloom', 'composite', 'ui'))
{
    $samples = @($gpu | Where-Object { $_.pass -eq $pass } | ForEach-Object { [double]$_.gpu_ms })
    $gpuPasses[$pass] = [ordered]@{
        coverage = [Math]::Round($samples.Count / [double]$frames.Count, 4)
        milliseconds = Get-Statistics $samples
    }
}
$frameStats = Get-Statistics $intervals
$fps = if ($frameStats -and $frameStats.mean -gt 0) { [Math]::Round(1000 / $frameStats.mean, 2) } else { $null }
$dropped = ($records | Measure-Object -Property logger_dropped_records_total -Maximum).Maximum
[ordered]@{
    schema_version = 1
    event = 'analysis_summary'
    session = @($sessions.Values)[0]
    sampled_frames = $frames.Count
    first_frame_id = $frames[0].frame_id
    last_frame_id = $frames[-1].frame_id
    invalid_or_partial_lines = $invalidLines
    logger_dropped_records_total = $dropped
    average_fps_from_sampled_intervals = $fps
    frame_interval_ms = $frameStats
    cpu_inclusive_ms = $cpu
    gpu_passes = $gpuPasses
    counters = $counters
    interpretation = 'CPU scopes overlap; do not sum. Missing GPU samples are not zero. Compare matching Release scenes.'
} | ConvertTo-Json -Depth 10
