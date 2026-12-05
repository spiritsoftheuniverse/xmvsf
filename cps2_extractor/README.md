# MSHVSF extractor — proven TEST donor

This branch uses the exact existing FBNeo TEST runtime that successfully booted MSHVSF:
`F:\xmvsf\runtime\stable\XMVSF_Test_87_433.exe`, with
`F:\xmvsf\FBNeo` as the working directory. The former `F:\dev\FBNeo`
and partially built CPS1 import are not used. Main retains the merged CPS1 work.

Run locally from F:\xmvsf-recomp:

    .\cps2_extractor\BUILD.bat
    .\cps2_extractor\RUN.bat mshvsf

The preflight checks the original binary hash, its existing ordered linker
map, all map inputs and capture symbols. It generates three overlays of the
original donor's own source, compiles against the original donor's own
headers/flags, and links a separate runtime/mshvssf-proven.exe. It never rebuilds,
cleans, or replaces the donor or modifies the original checkout. Missing or
inconsistent donor cache stops the build. No GitHub Actions.

F9 toggles continuous compressed native RAM, video registers, object list,
sprite tiles and palette streams in captures/mshvsf/shot_NNNN. No PNG,
extra rendering passes, forced reset, or boot-cipher/reset-vector modifications.
The donor's normal hardware reset behavior stays intact. Native startup
telemetry is read-only and goes to captures/mshvsf/cps2_startup.log.
CPS2_STARTUP_TRACE=0 disables telemetry; CPS2_INFINITE_HEALTH and
CPS2_INFINITE_TIME can each be set to 0 to disable practice assists.

CPS2_DONOR, CPS2_PROVEN_EXE and CPS2_WORKDIR override the paths. Alternate
TEST binaries must match the selected donor's linked fbneo.exe and link map.
DIAG.bat mshvsf runs the original TEST executable without extraction,
without compiling anything. RUN.bat uses the verified existing ROM in the
working donor's ROM folder. Do not commit captures or ROMs.
