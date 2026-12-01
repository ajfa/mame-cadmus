@echo off
title PCS Cadmus - MUNIX V.3 (keep this window open)
cd /d "%~dp0"
"%~dp0mame\cadmus.exe" cadmus -rompath roms -inipath ini -cfg_directory cfg -nvram_directory nvram ^
 -hard1 disk\munix.chd ^
 -window -nomaximize -skip_gameinfo -sound none ^
 %*
if errorlevel 1 (
  echo.
  echo MAME ended with an error. The lines above say why.
  pause
)
