"""Exercise the real terminal, not the --and-keys playback path."""
import errno
import os
import pty
import select
import signal
import sys
import tempfile
import termios
import time


def exercise(binary, path, event):
    # Keep the slave open in the parent for an exact before/after comparison.
    master, slave = pty.openpty()
    before = termios.tcgetattr(slave)
    termios.tcsetwinsize(slave, (24, 80))
    pid = os.fork()
    if not pid:
        os.close(master)
        os.login_tty(slave)
        if event == 'select':
            os.execlp('bash', 'bash', '-c',
                      'source <("$1" init bash "$2"); try && printf "cwd=%s\\n" "$PWD"',
                      'hook-test', binary, path)
        args = [binary, 'exec', '--path', path]
        try:
            os.execv(binary, args)
        except OSError as exc:
            if exc.errno != errno.ENOEXEC or not binary.endswith('.com'):
                raise
            # Match the shell fallback on Unix without an APE binfmt handler.
            os.execv('/bin/sh', ['/bin/sh', *args])
    seen = bytearray()

    def until(marker):
        start = len(seen)
        deadline = time.monotonic() + 4
        while marker not in seen[start:]:
            remaining = deadline - time.monotonic()
            assert remaining > 0 and select.select([master], [], [], remaining)[0], (event, seen[-300:])
            seen.extend(os.read(master, 65536))

    try:
        until(b'Esc: Cancel')
        assert b'\x1b[?25l' in seen
        if event in ('select', 'direct'):
            termios.tcsetwinsize(slave, (13, 72))
            until(b'Esc: Cancel')
            # Pasted control keys must not trigger a destructive action.
            os.write(master, b'\x1b[200~\x04\rYES\r\x1b[201~')
            until(b'Esc: Cancel')
            assert b'Delete 1 directory?' not in seen
            os.write(master, b'\x15')  # clear pasted query
            until(b'Esc: Cancel')
            # Split CSI across two writes, then select the older workspace.
            os.write(master, b'\x1b[')
            time.sleep(.005)
            os.write(master, b'B\r')
            until(b'\x1b[?25h')
        else:
            if isinstance(event, bytes):
                os.write(master, event)
            else:
                os.kill(pid, event)
            until(b'\x1b[?25h')
        deadline = time.monotonic() + 3
        while True:
            child, status = os.waitpid(pid, os.WNOHANG)
            if child:
                pid = None
                break
            assert time.monotonic() < deadline, 'child did not exit'
            time.sleep(.01)
        while select.select([master], [], [], 0)[0]:
            seen.extend(os.read(master, 65536))
        assert termios.tcgetattr(slave) == before
        assert b'\x1b[?2004h' in seen and b'\x1b[?2004l' in seen
        assert not any(seq in seen for seq in (b'?1049', b'?1047', b'?47h', b'\x1b[H'))
        assert os.waitstatus_to_exitcode(status) == (0 if event in ('select', 'direct') else 1)
        if event == 'select':
            assert b"cwd=" + os.fsencode(path) + b"/older" in seen, seen[-250:]
        elif event == 'direct':
            assert b'# if you can read this' in seen and b'command touch' in seen
            assert os.fsencode(path) + b'/older' in seen, seen[-250:]
        else:
            assert b'Cancelled.' in seen
    finally:
        if pid:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
        os.close(master)
        os.close(slave)


with tempfile.TemporaryDirectory() as root:
    os.mkdir(root + '/older')
    os.utime(root + '/older', (10, 10))
    os.mkdir(root + '/newer')
    for case in ('select', 'direct', b'\x1b', b'\x03', signal.SIGTERM, signal.SIGINT, signal.SIGHUP, signal.SIGQUIT):
        os.utime(root + '/older', (10, 10))
        exercise(sys.argv[1], root, case)
    print('Inline PTY: resize, arrows, Esc, Ctrl-C, TERM, INT, HUP and QUIT OK')

# Snapshot replay may position a captured frame, but never a real tty.
with tempfile.TemporaryDirectory() as root:
    master, slave = pty.openpty()
    termios.tcsetwinsize(slave, (24, 80))
    pid = os.fork()
    if not pid:
        os.close(master)
        os.login_tty(slave)
        os.environ.pop('NO_COLOR', None)
        os.execlp('bash', 'bash', '-c', '"$1" exec --path "$2" --and-exit',
                  'snapshot', sys.argv[1], root)
    try:
        seen = bytearray()
        while b'Cancelled.' not in seen:
            assert select.select([master], [], [], 4)[0], seen[-300:]
            seen.extend(os.read(master, 65536))
        assert b'Try Directory Selection' in seen and b'\x1b[H' not in seen
        _, status = os.waitpid(pid, 0)
        pid = None
        assert os.waitstatus_to_exitcode(status) == 1
    finally:
        if pid:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
        os.close(master)
        os.close(slave)
