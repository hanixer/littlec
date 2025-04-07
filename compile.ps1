$buildDir = "build"
if (!(Test-Path $buildDir)) {
	New-Item -ItemType Directory -Path $buildDir
}

#$llvmRoot = "E:\projects\side\llvm-project\build"
$llvmRoot = "$env:LLVM_HOME"
$includeDir = "$llvmRoot\\include"
$libsDir = "$llvmRoot\\lib"
$libclang = "libclang"

Push-Location $buildDir

#clang -v  ../src/littlec.cpp -o littlec.exe  
clang -g "-I$includeDir" -D_CRT_SECURE_NO_WARNINGS ../src/littlec.cpp -o littlec.exe "-L$libsDir" "-l$libclang"

Pop-Location
