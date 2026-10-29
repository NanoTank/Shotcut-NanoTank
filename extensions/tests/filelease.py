#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Kernel-verified exclusive access to owned files before temporary cleanup."""
import fcntl
import os
import resource
import signal
import stat


class FileLeases:
    def __init__(self, paths):
        self.paths=paths;self.fds={};self.broken=False;self.old_signal=None;self.old_limit=None

    def requested(self, *_):self.broken=True

    def __enter__(self):
        self.old_signal=signal.signal(signal.SIGIO,self.requested)
        self.old_limit=resource.getrlimit(resource.RLIMIT_NOFILE)
        try:
            required=len(self.paths)+len(os.listdir('/proc/self/fd'))+64
            if required>self.old_limit[0]:
                resource.setrlimit(resource.RLIMIT_NOFILE,(min(required,self.old_limit[1]),self.old_limit[1]))
            for path in self.paths:
                s=path.lstat()
                if not stat.S_ISREG(s.st_mode):continue
                key=(s.st_dev,s.st_ino)
                if key in self.fds:continue
                if s.st_uid!=os.getuid():raise RuntimeError(f'Foreign-owned file: {path}')
                fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_CLOEXEC|os.O_NONBLOCK)
                try:
                    actual=os.fstat(fd)
                    if (actual.st_dev,actual.st_ino)!=key:raise RuntimeError('File replaced during lease acquisition')
                    # Linux only grants a write lease if no other reader/writer
                    # or mapping uses this inode, even in protected processes.
                    fcntl.fcntl(fd,fcntl.F_SETLEASE,fcntl.F_WRLCK)
                except BaseException:
                    os.close(fd);raise
                self.fds[key]=fd
            self.verify();return self
        except BaseException:
            self.__exit__(None,None,None);raise

    def verify(self):
        if self.broken:raise RuntimeError('Another process requested a cleanup candidate')
        if any(fcntl.fcntl(fd,fcntl.F_GETLEASE)!=fcntl.F_WRLCK for fd in self.fds.values()):
            raise RuntimeError('Exclusive file lease was lost')

    def __exit__(self,*_):
        for fd in self.fds.values():
            try:fcntl.fcntl(fd,fcntl.F_SETLEASE,fcntl.F_UNLCK)
            finally:os.close(fd)
        self.fds.clear()
        if self.old_signal is not None:signal.signal(signal.SIGIO,self.old_signal)
        if self.old_limit is not None:resource.setrlimit(resource.RLIMIT_NOFILE,self.old_limit)
