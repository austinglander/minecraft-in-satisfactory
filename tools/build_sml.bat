@echo off
rem Builds the SatisCraftory Satisfactory mod: editor build (compile check), then the shipping package.
rem Output: C:\SatisDev\SML\Saved\ArchivedPlugins\SatisCraftory\SatisCraftory-Windows.zip
rem Install (Satisfactory closed): extract it into
rem   C:\Program Files (x86)\Steam\steamapps\common\Satisfactory\FactoryGame\Mods\SatisCraftory
rem Logs: C:\SatisDev\build-editor.log, C:\SatisDev\package-satiscraftory.log
call "C:\Program Files\Unreal Engine - CSS\Engine\Build\BatchFiles\Build.bat" FactoryEditor Win64 Development -project=C:\SatisDev\SML\FactoryGame.uproject -WaitMutex -NoHotReloadFromIDE > C:\SatisDev\build-editor.log 2>&1
if errorlevel 1 (
  echo EDITOR BUILD FAILED, see C:\SatisDev\build-editor.log
  exit /b 1
)
echo EDITOR BUILD OK
call "C:\Program Files\Unreal Engine - CSS\Engine\Build\BatchFiles\RunUAT.bat" -ScriptsForProject=C:\SatisDev\SML\FactoryGame.uproject PackagePlugin -Project=C:\SatisDev\SML\FactoryGame.uproject -dlcname=SatisCraftory -merge -build -clientconfig=Shipping -platform=Win64 -nocompileeditor -installed > C:\SatisDev\package-satiscraftory.log 2>&1
if errorlevel 1 (
  echo PACKAGE FAILED, see C:\SatisDev\package-satiscraftory.log
  exit /b 1
)
echo PACKAGE OK: C:\SatisDev\SML\Saved\ArchivedPlugins\SatisCraftory\SatisCraftory-Windows.zip
