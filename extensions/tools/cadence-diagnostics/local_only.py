# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Restrict the Linux GUI to local sockets and the media worker to pipes."""
import ctypes
import errno
import resource
import socket


class Argument(ctypes.Structure):
    _fields_ = [
        ("index", ctypes.c_uint), ("comparison", ctypes.c_int),
        ("value", ctypes.c_uint64), ("second_value", ctypes.c_uint64),
    ]


def restrict_sockets(*, allow_local):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    library = ctypes.CDLL("libseccomp.so.2")
    library.seccomp_init.argtypes = [ctypes.c_uint32]
    library.seccomp_init.restype = ctypes.c_void_p
    library.seccomp_syscall_resolve_name.argtypes = [ctypes.c_char_p]
    library.seccomp_rule_add_array.argtypes = [
        ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int, ctypes.c_uint, ctypes.POINTER(Argument),
    ]
    library.seccomp_load.argtypes = [ctypes.c_void_p]
    library.seccomp_release.argtypes = [ctypes.c_void_p]
    context = library.seccomp_init(0x7fff0000)  # SCMP_ACT_ALLOW
    if not context:
        raise OSError("Offline process isolation unavailable")
    deny = 0x00050000 | errno.EPERM  # SCMP_ACT_ERRNO
    non_local = Argument(0, 1, socket.AF_UNIX, 0)  # SCMP_CMP_NE
    try:
        for name in (b"socket", b"socketpair", b"io_uring_setup"):
            syscall = library.seccomp_syscall_resolve_name(name)
            arguments = (1, ctypes.byref(non_local)) if allow_local and name != b"io_uring_setup" else (0, None)
            if syscall < 0 or library.seccomp_rule_add_array(context, deny, syscall, *arguments) != 0:
                raise OSError("Offline process isolation unavailable")
        if library.seccomp_load(context) != 0:
            raise OSError("Offline process isolation unavailable")
    finally:
        library.seccomp_release(context)
