$name = $args[0]

#write-output $name
$file = Get-Item $name
$dir = $file.Directory.FullName
$basename = $file.Basename
$exe = "$basename.c.exe"
$exe = "$dir\$exe"
Write-Output $exe

.\build\littlec.exe $file -o $exe
