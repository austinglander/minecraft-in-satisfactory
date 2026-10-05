@echo off
rem Starts Satisfactory directly (Steam must already be running), which skips Steam's update check
rem so a game patch can't break SML mid-development. Windowed, so Minecraft can sit beside it.
rem Log: %LOCALAPPDATA%\FactoryGame\Saved\Logs\FactoryGame.log
start "" "C:\Program Files (x86)\Steam\steamapps\common\Satisfactory\FactoryGameSteam.exe" -windowed -ResX=1600 -ResY=900 -log
