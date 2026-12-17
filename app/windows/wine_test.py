"""Keep Wine's helper processes from holding CTest's output pipe open."""
import shutil
import subprocess
import sys
import tempfile

if __name__ == "__main__":
    # Wine's explorer can inherit stderr until the last concurrent Windows program exits.
    # Collect the test output in a seekable file and preserve the game's own exit status.
    with tempfile.TemporaryFile() as log:
        result = subprocess.run(sys.argv[1:], stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT)
        log.seek(0)
        shutil.copyfileobj(log, sys.stdout.buffer)
    sys.exit(result.returncode)
