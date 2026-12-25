@echo off
rem Baut und packt den Windows-Client nach Dist\. Vorher: set UE_DIR=C:\Pfad\zur\Engine
if "%UE_DIR%"=="" (echo UE_DIR ist nicht gesetzt & exit /b 2)
call "%UE_DIR%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0..\OpenWorldGame.uproject" -client -platform=Win64 -clientconfig=Development -target=OpenWorldGameClient -build -cook -stage -pak -archive -archivedirectory="%~dp0..\Dist" -unattended -utf8output
