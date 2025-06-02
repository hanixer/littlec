Next constructs:
* VVV Return
* VVV While loop
* VVV Break
* VVV Continue
* VVV Do while loop
* VVV For loop
* VVV Ternary operator
* Function declaration and call
* Arrays
* Structs
* Call external functions
* Local variables with the same name in different scopes.


Temp vars for increment
We want to not produce unneded temp vars for increments in loops.
Perhaps, we can pass no resultVar to visitExpr for increments, when we don't need it.
Then we will realize we don't need to create a temp.
But how do we decide when to create a variable? For example, (i++) + a.
It does not make sense to create temp var for each binop subexpression.
We can pass usedAsExpr.


Temp vars
For some expressions, we are producing a lot of temporary variables.
A possible way to reduce the number of temporaries is to pass resulting
variable to visitExpr.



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


