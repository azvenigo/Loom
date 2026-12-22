# Installs notify/agentrunner.py as a scheduled task on a Windows machine, so jotdispatch can run
# agents there. Run elevated, from the folder holding agentrunner.py and agentrun.py:
#   powershell -ExecutionPolicy Bypass -File install-agent-runner.ps1 -LoomHost 192.168.1.112
#
# The task runs at startup as the current user without storing a password (S4U), so the agents
# use that user's Claude Code login. S4U sessions have no network credentials: file shares are
# out of reach for the agents, HTTP is not. The firewall opens the port to the Loom host only.
# On a desktop its user stays signed in to, add -Interactive: the task starts at sign-in and runs in
# that session, so saved git logins and file shares work, but nothing runs while signed out.
# Before the first start, put a token of 32+ characters in agent-runner.token here, the same one
# jotdispatch's --runner-token-file holds. An interactive Claude login expires: run
# `claude setup-token` and put the token it prints in claude-oauth.token here (read per run).
param(
    [Parameter(Mandatory = $true)][string]$LoomHost,
    [int]$Port = 7712,
    [string]$Python = 'C:\Program Files\Python312\pythonw.exe',
    [string]$Claude = "$env:USERPROFILE\.local\bin\claude.exe",
    [string]$TaskName = 'Loom Agent Runner',
    [switch]$Interactive
)
$ErrorActionPreference = 'Stop'
$dir = $PSScriptRoot
$token = Join-Path $dir 'agent-runner.token'
if (-not (Test-Path $token) -or (Get-Content $token -Raw).Trim().Length -lt 32) { throw "Put a 32+ character token in $token first." }
foreach ($f in @($Python, $Claude, (Join-Path $dir 'agentrunner.py'), (Join-Path $dir 'agentrun.py'))) {
    if (-not (Test-Path $f)) { throw "Missing: $f" }
}

# The token gives control of an agent: only this user and SYSTEM may read it.
icacls $token /inheritance:r /grant:r "$($env:USERNAME):R" "SYSTEM:R" | Out-Null

$arguments = @(
    "`"$dir\agentrunner.py`"", '--host 0.0.0.0', "--port $Port",
    "--token-file `"$token`"", "--claude `"$Claude`"", "--loom-mcp http://${LoomHost}:7700/mcp",
    "--runs-dir `"$dir\runs`"", "--notes-file `"$dir\notes.txt`"", "--log-file `"$dir\runner.log`""
) -join ' '
$action = New-ScheduledTaskAction -Execute $Python -Argument $arguments -WorkingDirectory $dir
$user = "$env:USERDOMAIN\$env:USERNAME"
$trigger = if ($Interactive) { New-ScheduledTaskTrigger -AtLogOn -User $user } else { New-ScheduledTaskTrigger -AtStartup }
$trigger.Delay = 'PT30S'
$principal = New-ScheduledTaskPrincipal -UserId $user -LogonType $(if ($Interactive) { 'Interactive' } else { 'S4U' }) -RunLevel Limited
$settings = New-ScheduledTaskSettingsSet -StartWhenAvailable -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1) -ExecutionTimeLimit ([TimeSpan]::Zero) `
    -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
Register-ScheduledTask -TaskName $TaskName -Action $action -Trigger $trigger -Principal $principal -Settings $settings `
    -Description 'Runs Claude Code agents for Loom jotdispatch (one at a time).' -Force | Out-Null

$rule = 'Loom Agent Runner'
Get-NetFirewallRule -DisplayName $rule -ErrorAction SilentlyContinue | Remove-NetFirewallRule
New-NetFirewallRule -DisplayName $rule -Direction Inbound -Protocol TCP -LocalPort $Port -RemoteAddress $LoomHost -Action Allow | Out-Null

Start-ScheduledTask -TaskName $TaskName
Start-Sleep -Seconds 3
try { Invoke-RestMethod "http://127.0.0.1:$Port/health" } catch { Write-Warning "Not answering yet: $($_.Exception.Message). See $dir\runner.log" }
