"""One compile-only incremental attempt; no editor/game, settings or cleanup."""
from pathlib import Path
import json
import os
import queue
import subprocess
import threading
import time

PROJECT = Path(__file__).resolve().parents[1]
ENGINE = Path('C:/Program Files/Epic Games/UE_5.8')
PYTHON = ENGINE / 'Engine/Binaries/ThirdParty/Python3/Win64/python.exe'
BUILD = ENGINE / 'Engine/Build/BatchFiles/Build.bat'
DEST = PROJECT / 'Saved/FirstPersonHandSides20261203'
MODULE = PROJECT / 'Binaries/Win64/UnrealEditor-CultUlhu.dll'
TIMEOUT_SECONDS = 240


def main():
    assert PROJECT.name == 'unreal 5.8' and (PROJECT / 'CultUlhu.uproject').is_file()
    for check in (PROJECT / 'Tools/ValidateCultUlhu.py', PROJECT / 'Tests/test_first_person_hand_sides.py'):
        subprocess.run([str(PYTHON), str(check)], cwd=PROJECT.parent, check=True)
    DEST.mkdir(parents=True, exist_ok=True)
    temp, uba = DEST / 'CompileTemp', DEST / 'CompileUBA'
    temp.mkdir(exist_ok=True)
    uba.mkdir(exist_ok=True)
    env = dict(os.environ, TEMP=str(temp), TMP=str(temp), UBA_ROOT=str(uba))
    args = [str(BUILD), 'CultUlhuEditor', 'Win64', 'Development',
            '-Project=' + str(PROJECT / 'CultUlhu.uproject'), '-WaitMutex',
            '-NoHotReloadFromIDE', '-NoUBA', '-UBARootDir=' + str(uba)]
    before = MODULE.stat().st_mtime_ns if MODULE.exists() else None
    started = time.monotonic()
    lines = queue.Queue()
    # Windows .bat entry point requires cmd; all arguments are fixed local paths.
    process = subprocess.Popen(subprocess.list2cmdline(args), shell=True, cwd=PROJECT.parent,
                               env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               text=True, errors='replace', bufsize=1)

    def reader():
        for line in process.stdout:
            lines.put(line)
        lines.put(None)

    threading.Thread(target=reader, daemon=True).start()
    permissions = 0
    aborted = None
    with (DEST / 'compile_only.log').open('w', encoding='utf-8') as log:
        while True:
            if time.monotonic() - started > TIMEOUT_SECONDS:
                aborted = 'finite timeout'
                break
            try:
                line = lines.get(timeout=.25)
            except queue.Empty:
                continue
            if line is None:
                break
            log.write(line)
            log.flush()
            print(line, end='', flush=True)
            lower = line.lower()
            if 'access is denied' in lower or 'permission denied' in lower or 'unauthorizedaccessexception' in lower:
                permissions += 1
                if permissions >= 2:
                    aborted = 'repeated permission errors; no retry'
                    break
    if aborted:
        # Terminate only this invocation's process tree, never other build/editor work.
        subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'],
                       capture_output=True, timeout=15)
    exit_code = process.wait(timeout=20)
    after = MODULE.stat().st_mtime_ns if MODULE.exists() else None
    result = dict(build_exit=exit_code, aborted=aborted, elapsed_seconds=round(time.monotonic()-started, 2),
                  module=str(MODULE), module_mtime_before_ns=before, module_mtime_after_ns=after,
                  module_updated=after != before, temp=str(temp), uba_root=str(uba))
    (DEST / 'compile_only_result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(result, indent=2))
    return 1 if aborted else exit_code


if __name__ == '__main__':
    raise SystemExit(main())
