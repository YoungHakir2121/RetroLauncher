# Application module

`main.c` owns Win32 startup, storage mode selection, module orchestration, and
the main native window. Blocking work must be moved behind worker boundaries.
