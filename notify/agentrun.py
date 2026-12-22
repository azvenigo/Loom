"""agentrun - start one Claude Code agent on a prompt, in its own folder, and wait for it.

Shared by jotdispatch.py (runs agents on this machine) and agentrunner.py (runs them on another
machine for jotdispatch). Standard library only, so agentrunner.py needs nothing but Python.

The agent gets the file and shell tools, and Loom over MCP (only Loom: --strict-mcp-config).
Permission mode "auto" lets a classifier block risky actions instead of asking, since nobody is
there to ask. DENIED holds whatever a reply says; PUSH is denied too, unless the caller found that
the user approved a push for this run (jotdispatch.push_approval).
"""

import json
import os
import signal
import subprocess
import sys
import time

ALLOWED = ["Bash", "Read", "Write", "Edit", "Glob", "Grep", "WebFetch", "mcp__loom"]
DENIED = ["Bash(sudo:*)", "Bash(systemctl:*)", "mcp__loom__loom_delete"]
PUSH = ["Bash(git push:*)", "Bash(git -C * push)", "Bash(git -C * push *)",
        "PowerShell(git push:*)", "PowerShell(git -C * push)", "PowerShell(git -C * push *)"]
TAIL_CHARS = 1500


def command(claude, loom_mcp_url, model=None, push=False):
    """The command line; the prompt goes in on stdin."""
    mcp = json.dumps({"mcpServers": {"loom": {"type": "http", "url": loom_mcp_url}}})
    # Allowed by exact prefix only: allowing "git -C *" would also wave through git's -c and --exec-path.
    allowed, denied = (ALLOWED + [r for r in PUSH if "*" not in r[:-2]], DENIED) if push else (ALLOWED, DENIED + PUSH)
    cmd = [claude, "-p", "--output-format", "text", "--permission-mode", "auto",
           "--mcp-config", mcp, "--strict-mcp-config",
           "--allowedTools", ",".join(allowed), "--disallowedTools", ",".join(denied)]
    if model:
        cmd += ["--model", model]
    return cmd


def start(cmd, prompt, run_dir, env=None):
    """Start the agent in run_dir; prompt.txt and agent.log are kept there."""
    os.makedirs(run_dir, exist_ok=True)
    prompt_path = os.path.join(run_dir, "prompt.txt")
    with open(prompt_path, "w", encoding="utf-8") as f:
        f.write(prompt)
    extra = {"creationflags": subprocess.CREATE_NO_WINDOW} if sys.platform == "win32" else {"start_new_session": True}
    with open(prompt_path, "rb") as stdin, open(os.path.join(run_dir, "agent.log"), "wb") as out:
        return subprocess.Popen(cmd, stdin=stdin, stdout=out, stderr=subprocess.STDOUT, cwd=run_dir, env=env, **extra)


def stop(proc):
    """Kill the agent and everything it started."""
    if proc.poll() is not None:
        return
    if sys.platform == "win32":
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(proc.pid)], capture_output=True)
    else:
        os.killpg(proc.pid, signal.SIGKILL)
    proc.wait()


def wait(proc, timeout):
    """The agent's exit code, or None if it ran past timeout seconds and was killed."""
    try:
        return proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        stop(proc)
        return None


def tail(run_dir, n=TAIL_CHARS):
    try:
        with open(os.path.join(run_dir, "agent.log"), "rb") as f:
            f.seek(0, os.SEEK_END)
            f.seek(max(0, f.tell() - n))
            return f.read().decode("utf-8", "replace")
    except OSError:
        return ""


def run_name(jot_id):
    return f"{jot_id}-{time.strftime('%Y%m%d-%H%M%S')}"
