@echo off
setlocal EnableExtensions
if not defined CPS2_PROJECT set "CPS2_PROJECT=F:\xmvsf"
rem Build the original 87.433 native source with the direct diagnostic commit.
rem No donor overlay, alternate linker, ROM copy, cache clean, or stable overwrite.
git -C "%CPS2_PROJECT%" merge-base --is-ancestor de452c3af97905e09980aab836d5b65191f781bf HEAD
if errorlevel 1 (
    echo The native MSHVSF diagnostics branch must be checked out in "%CPS2_PROJECT%".
    echo git -C "%CPS2_PROJECT%" fetch origin
    echo git -C "%CPS2_PROJECT%" switch mshvssf-native-87-433
    exit /b 1
)
call "%CPS2_PROJECT%\BUILD_TEST.bat"
if errorlevel 1 exit /b 1
if not exist "%CPS2_PROJECT%\runtime\stable\XMVSF_Test_87_433_1.exe" exit /b 1
exit /b 0
