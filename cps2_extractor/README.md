# MSHVSF extractor: original 87.433 native TEST source

The actual working TEST was XMVSF_Test_87_433.exe in F:\xmvsf, from source
commit aca593a0604ea1753aaeec7b55cc1bca2f3df416. The companion branch
mshvssf-native-87-433 is directly based on that commit, with only native
MSHVSF F9 capture, optional combat practice, and a separate TEST output tag.
It uses the original BUILD_TEST.bat and dev/dhc/BUILD_TEST.sh, not a donor
relink or the incomplete CPS1 build tree. Do not clean the native cache or
overwrite the original working 87.433 executable. No GitHub Actions.

From PowerShell:

    Set-Location F:\xmvsf-recomp
    git switch mshvssf-extractor
    git pull --ff-only
    git -C F:\xmvsf fetch origin
    git -C F:\xmvsf switch mshvssf-native-87-433
    .\cps2_extractor\BUILD.bat
    .\cps2_extractor\RUN.bat mshvsf

The first native checkout automatically tracks the remote branch when no
local branch exists. Git refuses a switch that would overwrite local edits.
The original Windows build publishes XMVSF_Test_87_433_2.exe, leaving
XMVSF_Test_87_433.exe intact. RUN launches from the original F:\xmvsf\FBNeo
working directory using mshvsf -joy, with no blanket environment overrides.
DIAG.bat launches the original 87.433 without recompiling or capture.

F9 toggles native RAM, CPS video registers, object lists, decoded sprite
tiles, palettes and input data in captures/mshvsf/shot_NNNN. No PNGs, no
extra draw passes, no forced reset, no boot/ROM/decryption changes. Health
and clock assists only apply to MSHVSF during the combat state; set
CPS2_INFINITE_HEALTH=0 and CPS2_INFINITE_TIME=0 to disable them.
The native Windows build and runtime still require local verification.

## Native practice cheats (87.433.2)

RUN.bat enables both teams' health refill, three Hyper Combo stocks and infinite time by default. Native work RAM offsets were checked against the MSHVSF replay and game definitions. Refills occur before each real combat frame, preserving native damage and hit reactions for FX correlation; defeated slots are not resurrected and a lethal hit within one frame is not suppressed. Gauge copies in both point and partner records are kept full. The console prints `MSHVSF PRACTICE ACTIVE` on the first combat frame with cheats enabled. Environment variables CPS2_INFINITE_HEALTH, CPS2_INFINITE_GAUGE and CPS2_INFINITE_TIME accept 0 to disable individually. Update both branches before rebuilding; old TEST executables and original Stable remain untouched. No new capture format or startup changes.
