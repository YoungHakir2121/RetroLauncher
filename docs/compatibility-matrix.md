# Compatibility Matrix

| Environment | Launcher status | Validation |
|---|---|---|
| Linux host | Host unit and auditor tests | Automated |
| Windows XP SP3 x86, Pentium III | Targeted, not compiled here | Physical test pending |
| Windows 10 x86 | Targeted | External test pending |
| Windows 10 x64 | Targeted PE32 launcher | External test pending |

The launcher binary must remain PE32/i386 and MSVCRT-based. A Linux executable
or Ubuntu MinGW smoke build is not evidence of XP or Pentium III compatibility.
