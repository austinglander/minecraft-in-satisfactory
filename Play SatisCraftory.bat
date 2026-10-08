@echo off
rem Starts Satisfactory and Minecraft together (see tools\satiscraftory.py). Q in this window quits both.
title SatisCraftory
py -3.13 "%~dp0tools\satiscraftory.py" play
if errorlevel 1 pause
