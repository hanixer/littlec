param (
	[switch]$clean = $false
)

$startTime = Get-Date



$buildDir = "build"
if (!(Test-Path $buildDir)) {
	New-Item -ItemType Directory -Path $buildDir
}

Push-Location $buildDir

$treeSitterLib = "tree-sitter.lib"

if ($clean) {
    Remove-Item -Force $treeSitterLib
}

#$commonCompilerArgs = @("-g", "-O2", "-Wno-writable-strings")
$commonCompilerArgs = @("-g", "-Wno-writable-strings")
#$commonCompilerArgs = @("-Og", "-g")

# Check if tree-sitter static library exists
if (!(Test-Path $treeSitterLib)) {
    Write-Host "Building tree-sitter static library..."
    # Compile tree-sitter sources into object files
    clang $commonCompilerArgs "-I../tree-sitter/lib/include" "-I../tree-sitter/lib/src" -DTREE_SITTER_HIDE_SYMBOLS -D_CRT_SECURE_NO_WARNINGS -c ../tree-sitter/lib/src/lib.c ../tree-sitter-c/src/parser.c
    
    # Create static library using llvm-lib
    llvm-lib /out:$treeSitterLib lib.o parser.o
    
    # Clean up object files
    Remove-Item -Force lib.o, parser.o
    Write-Host "Tree-sitter static library built successfully."
}

# Compile main program linking against the static library
Write-Host "Compiling littlec..."
clang $commonCompilerArgs "-I../tree-sitter/lib/include" "-I../tree-sitter/lib/src" -DTREE_SITTER_HIDE_SYMBOLS -D_CRT_SECURE_NO_WARNINGS ../src/littlec.cpp $treeSitterLib -o littlec.exe

Pop-Location

$endTime = Get-Date
$timeTaken = $endTime - $startTime
$roundedTime = [math]::Round($timeTaken.TotalSeconds, 2)

Write-Host "Time taken: $roundedTime seconds"
