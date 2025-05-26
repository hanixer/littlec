Next constructs:
* Return
	* Add end function label.
	* When return stmt is encountered, move expression to eax and jump to the end label.
* Ternary operator
* While loop
* Do while loop
* For loop
* Break
* Continue
* Function declaration and call
* Arrays
* Structs
* Call external functions





Unimplemented binary operations (and their single correspondent operations):
* `%=`
* `<<=`
* `>>=`
* `&=`
* `|=`
* `^=`

Testing
There will be a test directory. It will contain a single-file programs. The test suite will run each file in the directory. Before running tests, build the compiler. Then, for each file, compile the program with our compiler, run the program, save the output, run the main compiler, run the program, compare the output.

For test suite, we can use powershell, python, or C.

* Build our compiler.
* For each file:
	* Compile it with our compiler.
	* Run the program.
	* Save the output.
	* Compile it with the main compiler.
	* Compare the output.

For now, we cannnnot specify source file, assembly output, and executable output paths in our compiler. We should add this in order to run tests.


