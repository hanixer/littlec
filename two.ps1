.\compile.ps1
.\build\littlec.exe
if (Test-Path .\build\out.exe) {
	.\build\out.exe
	Write-Output "Executed with"
	Write-Output $LASTEXITCODE
} else {
	Write-Output "Error, executable is not available"

}
