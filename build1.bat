@echo off
mkdir build
pushd build
clang -g -v "-I%LLVM_HOME%\include" ..\src\littlec.cpp -o littlec.exe "-L%LLVM_HOME%\lib" "-llibclang"
popd
