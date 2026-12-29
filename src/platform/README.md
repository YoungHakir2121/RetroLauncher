# Platform module

`fs.c` is the portable file interface used by every module (UTF-8 paths,
atomic replace, directory listing, parent creation) with a Win32 branch and a
POSIX branch for host tests. `paths.c` joins paths safely. `log.c` is the
rotating UTF-8 log, `settings.c` the key/value settings file, `storage.c` the
portable/installed storage modes with their marker file and migration, and
`storage_win32.c` the Windows entry point that asks the user when a choice is
required.
