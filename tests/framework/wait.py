"""Waiting for something that happens in the server or the client."""
import time


def until(predicate, timeout=10, message="condition", interval=0.2):
    """Calls predicate until it returns something truthy, and returns that."""
    end = time.monotonic() + timeout
    while True:
        value = predicate()
        if value:
            return value
        if time.monotonic() >= end:
            raise AssertionError(f"not reached within {timeout} s: {message}")
        time.sleep(interval)
