$name = $args[0]

#write-output $name
$file = Get-Item $name
$dir = $file.Directory.FullName
$basename = $file.Basename
$exe = "$basename.c.exe"
$exe = "$dir\$exe"
Write-Output "Target file: $exe"

if (Test-Path $exe) {
	Write-Output "Remove existing file"
	Remove-Item $exe
}

Write-Output "Compiling..."
.\build\littlec.exe $file -o $exe

if (Test-Path $exe) {
	Write-Output "Executable created, try to run it..."
	& $exe
	Write-Output "Result: $LASTEXITCODE"
} else {
	Write-Output "Error: Executable was not created"
}


