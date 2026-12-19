"""Run a command and collect its output through files, never through pipes.

The first Wine client in a session starts wineserver and the session's own
programs (services.exe, explorer.exe and others), and they inherit that
client's standard output and error. Read through pipes, the output reaches
end of file only when the whole Wine session exits, about 90 seconds after
the last client, so every compile seemed to take that long. Through files,
the caller waits for the command itself and nothing else.
"""
import subprocess
import tempfile


def _text(f):
    f.seek(0)
    # As text=True would give: UTF-8 with replacements, universal newlines.
    return f.read().decode("utf-8", "replace").replace("\r\n", "\n").replace("\r", "\n")


def run(command, *, merge=False, **kwargs):
    """subprocess.run with the output captured as text; merge=True puts stderr in stdout."""
    with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
        result = subprocess.run(command, stdout=out, stderr=out if merge else err, **kwargs)
        result.stdout = _text(out)
        result.stderr = None if merge else _text(err)
    return result
