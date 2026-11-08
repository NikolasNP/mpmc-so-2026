"""Testa somente o ciclo de vida IPC conectado ao principal real."""

import ctypes
import errno
import os
from pathlib import Path
import select
import signal
import subprocess
import time
import unittest


LIBC = ctypes.CDLL(None, use_errno=True)
LIBC.msgctl.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_void_p]
LIBC.msgctl.restype = ctypes.c_int
IPC_RMID, IPC_STAT = 0, 2
BINARY = Path(os.environ.get("MPMC_TEST_BINARY", "build/msg-tests/mpmc-test")).resolve()


class LifecycleTests(unittest.TestCase):
    def setUp(self):
        self.processes = []
        self.ledgers = []
        self.queues = []

    def start(self, paradigm=2, **faults):
        ledger_read, ledger_write = os.pipe()
        environment = os.environ.copy()
        environment.update({name: str(value) for name, value in faults.items()})
        environment["MPMC_TEST_LEDGER_FD"] = str(ledger_write)
        try:
            process = subprocess.Popen(
                [str(BINARY), "2", str(paradigm)],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                env=environment, pass_fds=(ledger_write,), start_new_session=True,
            )
        except BaseException:
            os.close(ledger_read)
            raise
        finally:
            os.close(ledger_write)
        self.processes.append(process)
        self.ledgers.append(ledger_read)
        return process, ledger_read

    def read_ledger(self, descriptor):
        with os.fdopen(descriptor) as stream:
            queues = [int(line) for line in stream]
        self.ledgers.remove(descriptor)
        self.queues.extend(queues)
        return queues

    def assert_removed(self, queues):
        for queue in queues:
            info = ctypes.create_string_buffer(512)
            result = LIBC.msgctl(queue, IPC_STAT, info)
            self.assertEqual(result, -1, f"fila {queue} ficou no sistema")
            self.assertIn(ctypes.get_errno(), (errno.EINVAL, errno.EIDRM))

    def wait_prompt(self, process):
        deadline = time.monotonic() + 5
        output = b""
        while b">> " not in output:
            remaining = deadline - time.monotonic()
            self.assertGreater(remaining, 0, "prompt nao apareceu")
            ready, _, _ = select.select([process.stdout], [], [], remaining)
            self.assertTrue(ready, "timeout aguardando prompt")
            chunk = os.read(process.stdout.fileno(), 4096)
            self.assertTrue(chunk, "principal terminou antes do prompt")
            output += chunk

    def finish(self, process, ledger, command=b"shutdown\n", expected=0, count=2):
        output, errors = process.communicate(command, timeout=5)
        queues = self.read_ledger(ledger)
        self.assertEqual(process.returncode, expected, errors.decode())
        self.assertEqual(len(queues), count)
        self.assert_removed(queues)
        return output, errors

    def tearDown(self):
        for process in self.processes:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGKILL)
            process.communicate(timeout=5)
        for descriptor in list(self.ledgers):
            self.read_ledger(descriptor)
        for queue in self.queues:
            result = LIBC.msgctl(queue, IPC_RMID, None)
            self.assertTrue(result == 0 or ctypes.get_errno() in (errno.EINVAL, errno.EIDRM))

    def test_shutdown(self):
        self.finish(*self.start())

    def test_eof(self):
        self.finish(*self.start(), command=b"")

    def test_sigint(self):
        process, ledger = self.start()
        self.wait_prompt(process)
        process.send_signal(signal.SIGINT)
        self.finish(process, ledger, command=None)

    def test_initialization_failure(self):
        output, errors = self.finish(
            *self.start(MPMC_TEST_FAIL_CREATE=2), expected=1, count=1
        )
        self.assertNotIn(b">> ", output)
        self.assertIn(b"msg_init", errors)

    def test_cleanup_failure_is_reported_and_retried(self):
        _, errors = self.finish(*self.start(MPMC_TEST_FAIL_REMOVE=1), expected=1)
        self.assertIn(b"msg_destroy", errors)

    def test_initialization_retries_failed_rollback(self):
        self.finish(
            *self.start(MPMC_TEST_FAIL_CREATE=2, MPMC_TEST_FAIL_REMOVE=1),
            expected=1, count=1,
        )

    def test_shared_memory_does_not_create_message_queues(self):
        self.finish(*self.start(paradigm=1), count=0)

    def test_independent_instances(self):
        first, first_ledger = self.start()
        second, second_ledger = self.start()
        self.wait_prompt(first)
        self.wait_prompt(second)
        self.finish(first, first_ledger)
        self.assertIsNone(second.poll())
        self.finish(second, second_ledger)
        self.assertEqual(len(set(self.queues)), 4)


if __name__ == "__main__":
    unittest.main(verbosity=2)
