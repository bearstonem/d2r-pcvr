@echo off
rem Brings this checkout's tools and your game folder up to what Setup would leave (steamvr\dev_sync.py).
rem Sync-Dev.cmd checks only; Sync-Dev.cmd --apply fixes; Sync-Dev.cmd --mark-current records a folder updated by hand.
"%~dp0deps\python\python.exe" "%~dp0steamvr\dev_sync.py" %*
if /i not "%~1"=="--yes" pause
