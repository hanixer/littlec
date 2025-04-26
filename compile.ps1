$buildDir = "build"
if (!(Test-Path $buildDir)) {
	New-Item -ItemType Directory -Path $buildDir
}

Push-Location $buildDir

#clang -v  ../src/littlec.cpp -o littlec.exe  
clang -g "-I../tree-sitter/lib/include" "-I../tree-sitter/lib/src"  -DTREE_SITTER_HIDE_SYMBOLS -D_CRT_SECURE_NO_WARNINGS ../src/littlec.cpp ../tree-sitter/lib/src/lib.c ../tree-sitter-c/src/parser.c  -o littlec.exe
#clang -g "-I../tree-sitter/lib/include" "-I../tree-sitter/lib/src" -D_CRT_SECURE_NO_WARNINGS -c ../tree-sitter/lib/src/lib.c ../tree-sitter-c/src/parser.c -o lib.o
#llvm-lib /out:lib.lib lib.o

Pop-Location
