@echo off
rem Wahagotchi PC emulator, window 720x720 (frame 240x240 x3).
rem Keys: VOL- = Up/Left (arrows), VOL+ = Down/Right (arrows), BOOT = Space/Enter (hold 0.7+ s = back / sleep), Esc = quit.
rem A/D are NOT bound: the emulator reads only arrows and Space/Enter.
cd /d "%~dp0"
start "" "build\wahagotchi_emu.exe" %*
